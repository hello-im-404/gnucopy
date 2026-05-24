#include <stdio.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

#define VERSION   "1.0.0"
#define PROG_NAME "mkdir"
#define ARRAY_SIZE(arr) (sizeof(arr) / sizeof((arr)[0]))

static int    flag_parents = 0;
static int    flag_verbose = 0;
static mode_t flag_mode    = 0755;

static void wout_args(void)
{
    fprintf(stderr, "%s: missing operand\n", PROG_NAME);
    fprintf(stderr, "Try '%s --help' for more information\n", PROG_NAME);
}

static void invalid_flag(const char *flag)
{
    fprintf(stderr, "%s: invalid option -- '%s'\n", PROG_NAME, flag);
    fprintf(stderr, "Try '%s --help' for more information\n", PROG_NAME);
}

static void version_flag(void)
{
    printf("%s (r31v14n coreutils) %s\n", PROG_NAME, VERSION);
    printf("Copyright (C) 2026 r31v14n not Inc.\n");
    printf("This is free software: you are free to change and redistribute it.\n");
    printf("There is NO WARRANTY, to the extent permitted by law.\n\n");
    printf("Written by r31v14n.\n");
}

static void help_menu(void)
{
    printf("Usage: %s [OPTION]... DIRECTORY...\n", PROG_NAME);
    printf("Create the DIRECTORY(ies), if they do not already exist.\n\n");
    printf("Mandatory arguments to long options are mandatory for short options too.\n");
    printf("  -m, --mode=MODE\n"
           "\t\tset file mode (as in chmod), not a=rwx - umask\n");
    printf("  -p, --parents\n"
           "\t\tno error if existing, make parent directories as needed,\n"
           "\t\twith their file modes\n");
    printf("  -v, --verbose\n"
           "\t\tprint a message for each created directory\n");
    printf("  -h, --help\n"
           "\t\tdisplay this help and exit\n");
    printf("      --version\n"
           "\t\toutput version information and exit\n");
}

static mode_t parse_mode(const char *modestr)
{
    if (!modestr || *modestr == '\0') {
        fprintf(stderr, "%s: invalid mode '%s'\n", PROG_NAME, modestr ? modestr : "");
        exit(EXIT_FAILURE);
    }

    char *end;
    long val = strtol(modestr, &end, 8);
    if (*end != '\0' || val < 0 || val > 07777) {
        fprintf(stderr, "%s: invalid mode '%s'\n", PROG_NAME, modestr);
        exit(EXIT_FAILURE);
    }
    return (mode_t)val;
}

static int make_dir(const char *path, mode_t mode)
{
    if (mkdir(path, mode) == -1) {
        fprintf(stderr, "%s: cannot create directory '%s': %s\n",
                PROG_NAME, path, strerror(errno));
        return -1;
    }
    if (flag_verbose)
        printf("%s: created directory '%s'\n", PROG_NAME, path);
    return 0;
}

static int make_parents(const char *path, mode_t mode)
{
    char tmp[4096];
    size_t len = strlen(path);

    if (len == 0 || len >= sizeof(tmp)) {
        fprintf(stderr, "%s: path too long or empty\n", PROG_NAME);
        return -1;
    }

    memcpy(tmp, path, len + 1);
    if (tmp[len - 1] == '/')
        tmp[--len] = '\0';

    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir(tmp, mode) == -1 && errno != EEXIST) {
                fprintf(stderr, "%s: cannot create directory '%s': %s\n",
                        PROG_NAME, tmp, strerror(errno));
                return -1;
            }
            if (flag_verbose && errno != EEXIST)
                printf("%s: created directory '%s'\n", PROG_NAME, tmp);
            *p = '/';
        }
    }

    if (mkdir(tmp, mode) == -1 && errno != EEXIST) {
        fprintf(stderr, "%s: cannot create directory '%s': %s\n",
                PROG_NAME, tmp, strerror(errno));
        return -1;
    }
    if (flag_verbose && errno != EEXIST)
        printf("%s: created directory '%s'\n", PROG_NAME, tmp);

    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        wout_args();
        return EXIT_FAILURE;
    }

    int dir_start = argc;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (strcmp(arg, "--") == 0) {
            dir_start = i + 1;
            break;
        }

        if (arg[0] != '-') {
            if (dir_start == argc)
                dir_start = i;
            continue;
        }

        if (strcmp(arg, "--help") == 0 || strcmp(arg, "-h") == 0) {
            help_menu();
            return EXIT_SUCCESS;
        }
        if (strcmp(arg, "--version") == 0) {
            version_flag();
            return EXIT_SUCCESS;
        }
        if (strcmp(arg, "--parents") == 0) { flag_parents = 1; continue; }
        if (strcmp(arg, "--verbose") == 0) { flag_verbose = 1; continue; }

        if (strncmp(arg, "--mode=", 7) == 0) {
            flag_mode = parse_mode(arg + 7);
            continue;
        }
        if (strcmp(arg, "--mode") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "%s: option '--mode' requires an argument\n", PROG_NAME);
                return EXIT_FAILURE;
            }
            flag_mode = parse_mode(argv[++i]);
            continue;
        }

        if (arg[1] != '\0' && arg[1] != '-') {
            int ok = 1;
            for (int k = 1; arg[k] != '\0'; k++) {
                switch (arg[k]) {
                    case 'p': flag_parents = 1; break;
                    case 'v': flag_verbose = 1; break;
                    case 'm':
                        if (arg[k + 1] != '\0') {
                            flag_mode = parse_mode(arg + k + 1);
                            k = (int)strlen(arg) - 1;
                        } else if (i + 1 < argc) {
                            flag_mode = parse_mode(argv[++i]);
                        } else {
                            fprintf(stderr, "%s: option '-m' requires an argument\n",
                                    PROG_NAME);
                            return EXIT_FAILURE;
                        }
                        break;
                    default:
                        invalid_flag(argv[i]);
                        ok = 0;
                        break;
                }
                if (!ok) break;
            }
            if (!ok) return EXIT_FAILURE;
            continue;
        }

        invalid_flag(arg);
        return EXIT_FAILURE;
    }

    if (dir_start >= argc) {
        wout_args();
        return EXIT_FAILURE;
    }

    int ret = EXIT_SUCCESS;
    for (int i = dir_start; i < argc; i++) {
        int r = flag_parents
                ? make_parents(argv[i], flag_mode)
                : make_dir(argv[i],     flag_mode);
        if (r != 0)
            ret = EXIT_FAILURE;
    }

    return ret;
}
