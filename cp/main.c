#include <stdio.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <string.h>
#include <errno.h>
#include <libgen.h>
#include <dirent.h>

#define BUFFER_SIZE 8192

int recursive = 0;

void usage(const char *progname) {
    fprintf(stderr, "Usage: %s [-r] SOURCE DEST\n", progname);
    fprintf(stderr, "  or:  %s [-r] SOURCE... DIRECTORY\n", progname);
}

int copy_file_content(const char *src_path, const char *dest_path, mode_t mode) {
    int src_fd, dest_fd;
    ssize_t n_read;
    char buffer[BUFFER_SIZE];

    src_fd = open(src_path, O_RDONLY);
    if (src_fd < 0) {
        fprintf(stderr, "cp: cannot open '%s' for reading: %s\n", src_path, strerror(errno));
        return -1;
    }

    dest_fd = open(dest_path, O_WRONLY | O_CREAT | O_TRUNC, mode);
    if (dest_fd < 0) {
        fprintf(stderr, "cp: cannot create regular file '%s': %s\n", dest_path, strerror(errno));
        close(src_fd);
        return -1;
    }

    while ((n_read = read(src_fd, buffer, BUFFER_SIZE)) > 0) {
        if (write(dest_fd, buffer, n_read) != n_read) {
            fprintf(stderr, "cp: error writing to '%s': %s\n", dest_path, strerror(errno));
            close(src_fd);
            close(dest_fd);
            return -1;
        }
    }

    if (n_read < 0) {
        fprintf(stderr, "cp: error reading from '%s': %s\n", src_path, strerror(errno));
    }

    close(src_fd);
    close(dest_fd);
    return (n_read < 0) ? -1 : 0;
}

int copy_recursive(const char *src_path, const char *dest_path) {
    struct stat st;
    if (stat(src_path, &st) != 0) {
        fprintf(stderr, "cp: cannot stat '%s': %s\n", src_path, strerror(errno));
        return -1;
    }

    if (S_ISDIR(st.st_mode)) {
        if (!recursive) {
            fprintf(stderr, "cp: -r not specified; omitting directory '%s'\n", src_path);
            return -1;
        }

        if (mkdir(dest_path, st.st_mode) != 0 && errno != EEXIST) {
            fprintf(stderr, "cp: cannot create directory '%s': %s\n", dest_path, strerror(errno));
            return -1;
        }

        DIR *dir = opendir(src_path);
        if (!dir) {
            fprintf(stderr, "cp: cannot open directory '%s': %s\n", src_path, strerror(errno));
            return -1;
        }

        struct dirent *entry;
        int success = 0;
        while ((entry = readdir(dir)) != NULL) {
            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }

            char sub_src[4096];
            char sub_dest[4096];
            snprintf(sub_src, sizeof(sub_src), "%s/%s", src_path, entry->d_name);
            snprintf(sub_dest, sizeof(sub_dest), "%s/%s", dest_path, entry->d_name);

            if (copy_recursive(sub_src, sub_dest) != 0) {
                success = -1;
            }
        }
        closedir(dir);
        return success;
    } else if (S_ISREG(st.st_mode)) {
        return copy_file_content(src_path, dest_path, st.st_mode);
    } else {
        fprintf(stderr, "cp: skipping special file '%s'\n", src_path);
        return 0;
    }
}

int main(int argc, char **argv) {
    int opt;
    while ((opt = getopt(argc, argv, "rR")) != -1) {
        switch (opt) {
            case 'r':
            case 'R':
                recursive = 1;
                break;
            default:
                usage(argv[0]);
                return EXIT_FAILURE;
        }
    }

    if (argc - optind < 2) {
        usage(argv[0]);
        return EXIT_FAILURE;
    }

    const char *dest_path = argv[argc - 1];
    struct stat dest_st;
    int dest_is_dir = 0;

    if (stat(dest_path, &dest_st) == 0) {
        if (S_ISDIR(dest_st.st_mode)) {
            dest_is_dir = 1;
        }
    }

    if (argc - optind > 2 && !dest_is_dir) {
        fprintf(stderr, "cp: target '%s' is not a directory\n", dest_path);
        return EXIT_FAILURE;
    }

    int success = 0;
    for (int i = optind; i < argc - 1; i++) {
        char final_dest[4096];
        if (dest_is_dir) {
            char *src_copy = strdup(argv[i]);
            char *base = basename(src_copy);
            snprintf(final_dest, sizeof(final_dest), "%s/%s", dest_path, base);
            free(src_copy);
        } else {
            strncpy(final_dest, dest_path, sizeof(final_dest));
        }

        if (copy_recursive(argv[i], final_dest) != 0) {
            success = -1;
        }
    }

    return (success == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
