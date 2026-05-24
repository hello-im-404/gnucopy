#include <stdio.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/ip.h>
#include <netinet/ip_icmp.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <netdb.h>
#include <signal.h>
#include <math.h>
#include <errno.h>

#define PACKET_SIZE 64
#define PING_SLEEP_RATE 1000000

struct packet {
    struct icmphdr hdr;
    struct timeval tv;
    char msg[PACKET_SIZE - sizeof(struct icmphdr) - sizeof(struct timeval)];
};

struct ping_stats {
    char target_name[256];
    char target_ip[INET_ADDRSTRLEN];
    int transmitted;
    int received;
    double rtt_min;
    double rtt_max;
    double rtt_sum;
    double rtt_sum_sq;
    struct timeval start_time;
};

struct ping_stats stats = {0};
volatile sig_atomic_t keep_running = 1;

void handle_sigint(int sig) {
    keep_running = 0;
}

void print_res() {
    struct timeval end_time;
    gettimeofday(&end_time, NULL);
    double total_time = (double)(end_time.tv_sec - stats.start_time.tv_sec) * 1000.0 +
                        (double)(end_time.tv_usec - stats.start_time.tv_usec) / 1000.0;

    printf("\n--- %s ping statistics ---\n", stats.target_name);
    printf("%d packets transmitted, %d received, %d%% packet loss, time %.0fms\n",
           stats.transmitted, stats.received,
           stats.transmitted ? (int)((stats.transmitted - stats.received) * 100.0 / stats.transmitted) : 0,
           total_time);

    if (stats.received > 0) {
        double avg = stats.rtt_sum / stats.received;
        double mdev = sqrt(stats.rtt_sum_sq / stats.received - avg * avg);
        printf("rtt min/avg/max/mdev = %.3f/%.3f/%.3f/%.3f ms\n",
               stats.rtt_min, avg, stats.rtt_max, mdev);
    }
}

unsigned short checksum(void *b, int len) {
    unsigned short *buf = b;
    unsigned int sum = 0;
    unsigned short result;

    for (sum = 0; len > 1; len -= 2)
        sum += *buf++;
    if (len == 1)
        sum += *(unsigned char *)buf;
    sum = (sum >> 16) + (sum & 0xFFFF);
    sum += (sum >> 16);
    result = ~sum;
    return result;
}

int hostname_to_ip(char *hostname, char *ip_str, size_t ip_str_len) {
    struct addrinfo hints, *res;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;

    int status = getaddrinfo(hostname, NULL, &hints, &res);
    if (status != 0) {
        fprintf(stderr, "DNS error: %s\n", gai_strerror(status));
        return -1;
    }

    struct sockaddr_in *ipv4 = (struct sockaddr_in *)res->ai_addr;
    inet_ntop(AF_INET, &(ipv4->sin_addr), ip_str, ip_str_len);

    freeaddrinfo(res);
    return 0;
}

void send_ping(int sockfd, struct sockaddr_in *dest, int seq) {
    struct packet pckt;
    memset(&pckt, 0, sizeof(pckt));
    pckt.hdr.type = ICMP_ECHO;
    pckt.hdr.code = 0;
    pckt.hdr.un.echo.id = getpid();
    pckt.hdr.un.echo.sequence = seq;
    gettimeofday(&pckt.tv, NULL);
    pckt.hdr.checksum = checksum(&pckt, sizeof(pckt));

    if (sendto(sockfd, &pckt, sizeof(pckt), 0, (struct sockaddr *)dest, sizeof(*dest)) <= 0) {
        perror("sendto");
    } else {
        stats.transmitted++;
    }
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <hostname or IP>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    strncpy(stats.target_name, argv[1], sizeof(stats.target_name) - 1);
    
    struct sockaddr_in dest;
    memset(&dest, 0, sizeof(dest));
    dest.sin_family = AF_INET;

    if (inet_pton(AF_INET, argv[1], &dest.sin_addr) == 1) {
        strncpy(stats.target_ip, argv[1], INET_ADDRSTRLEN);
    } else {
        if (hostname_to_ip(argv[1], stats.target_ip, sizeof(stats.target_ip)) < 0) {
            exit(EXIT_FAILURE);
        }
        inet_pton(AF_INET, stats.target_ip, &dest.sin_addr);
    }

    int sockfd = socket(AF_INET, SOCK_RAW, IPPROTO_ICMP);
    if (sockfd < 0) {
        sockfd = socket(AF_INET, SOCK_DGRAM, IPPROTO_ICMP);
        if (sockfd < 0) {
            perror("socket");
            fprintf(stderr, "Could not create socket. Try running with sudo or as root.\n");
            exit(EXIT_FAILURE);
        }
    }

    int val = 1;
    if (setsockopt(sockfd, IPPROTO_IP, IP_RECVTTL, &val, sizeof(val)) < 0) {
        
    }

    struct timeval tv_out;
    tv_out.tv_sec = 1;
    tv_out.tv_usec = 0;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, (const char*)&tv_out, sizeof(tv_out));

    struct sigaction sa;
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGINT, &sa, NULL);

    printf("PING %s (%s): %d data bytes\n", stats.target_name, stats.target_ip, PACKET_SIZE);
    gettimeofday(&stats.start_time, NULL);

    int seq = 1;
    while (keep_running) {
        send_ping(sockfd, &dest, seq);

        struct sockaddr_in from;
        socklen_t fromlen = sizeof(from);
        char buf[128];
        char control[64];
        struct iovec iov = {.iov_base = buf, .iov_len = sizeof(buf)};
        struct msghdr msg = {
            .msg_name = &from,
            .msg_namelen = fromlen,
            .msg_iov = &iov,
            .msg_iovlen = 1,
            .msg_control = control,
            .msg_controllen = sizeof(control)
        };
        
        ssize_t n = recvmsg(sockfd, &msg, 0);
        if (n <= 0) {
            if (errno == EINTR) break;
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                if (keep_running) printf("Request timeout for icmp_seq %d\n", seq);
            } else {
                perror("recvmsg");
            }
        } else {
            struct icmphdr *icmp = NULL;
            int ttl = -1;
            
            for (struct cmsghdr *cmsg = CMSG_FIRSTHDR(&msg); cmsg != NULL; cmsg = CMSG_NXTHDR(&msg, cmsg)) {
                if (cmsg->cmsg_level == IPPROTO_IP && cmsg->cmsg_type == IP_TTL) {
                    ttl = *(int *)CMSG_DATA(cmsg);
                }
            }

            if ((buf[0] & 0xF0) == 0x40) {
                struct iphdr *ip = (struct iphdr *)buf;
                icmp = (struct icmphdr *)(buf + (ip->ihl * 4));
                if (ttl == -1) ttl = ip->ttl;
            } else {
                icmp = (struct icmphdr *)buf;
            }

            if (icmp->type == ICMP_ECHOREPLY) {
                struct timeval end;
                gettimeofday(&end, NULL);
                
                struct packet *rec_pckt = (struct packet *)icmp;
                struct timeval start = rec_pckt->tv;
                
                double rtt = (double)(end.tv_sec - start.tv_sec) * 1000.0 +
                             (double)(end.tv_usec - start.tv_usec) / 1000.0;
                
                stats.received++;
                if (stats.received == 1 || rtt < stats.rtt_min) stats.rtt_min = rtt;
                if (rtt > stats.rtt_max) stats.rtt_max = rtt;
                stats.rtt_sum += rtt;
                stats.rtt_sum_sq += rtt * rtt;

                char from_ip[INET_ADDRSTRLEN];
                inet_ntop(AF_INET, &(from.sin_addr), from_ip, INET_ADDRSTRLEN);

                printf("%d bytes from %s: icmp_seq=%d ttl=%d time=%.2f ms\n",
                       (int)n, from_ip, icmp->un.echo.sequence, ttl, rtt);
            }
        }
        seq++;
        if (keep_running) usleep(PING_SLEEP_RATE);
    }

    print_res();

    close(sockfd);
    return 0;
}
