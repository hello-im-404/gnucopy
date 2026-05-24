#define _DEFAULT_SOURCE
#define _BSD_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <pwd.h>
#include <grp.h>
#include <time.h>
#include <unistd.h>

#define VERSION   "1.0.0"
#define AUTHOR    "r31v14n"
#define PROG_NAME "ls"

#define COL_RESET  "\033[0m"
#define COL_DIR    "\033[1;34m" 
#define COL_LINK   "\033[1;36m" 
#define COL_EXEC   "\033[1;32m" 

static int flag_all     = 0;  
static int flag_long    = 0;  
static int flag_color   = 1;  
static int flag_human   = 0; 
static int flag_reverse = 0; 
static int flag_sort_sz = 0; 
static int flag_time    = 0; 
static int flag_inode   = 0; 
static int flag_one     = 0; 

static void help_menu(void)
{
    printf("Usage: %s [OPTION]... [FILE]...\n", PROG_NAME);
    printf("LIST COMMAND COPY by %s\n\n", AUTHOR);
    printf("  -a, --all          show hidden files (starting with .)\n");
    printf("  -l                 use a long listing format\n");
    printf("  -h                 with -l: print sizes in human-readable form\n");
    printf("  -i                 print the inode number of each file\n");
    printf("  -r, --reverse      reverse order while sorting\n");
    printf("  -S                 sort by file size, largest first\n");
    printf("  -t                 sort by modification time, newest first\n");
    printf("  -1                 list one file per line\n");
    printf("      --no-color     disable color output\n");
    printf("  -v, --version      print version\n");
    printf("      --help         display this help and exit\n");
}

static void version_flag(void)
{
    printf("%s (r31v14n coreutils) %s\n", PROG_NAME, VERSION);
    printf("Written by %s.\n", AUTHOR);
}

static void human_size(off_t size, char *buf, size_t bufsz)
{
    const char *units[] = {"B", "K", "M", "G", "T", "P"};
    double s = (double)size;
    int u = 0;
    while (s >= 1024.0 && u < 5) { s /= 1024.0; u++; }
    if (u == 0)
        snprintf(buf, bufsz, "%4lld%s", (long long)size, units[u]);
    else
        snprintf(buf, bufsz, "%6.1f%s", s, units[u]);
}

static void mode_str(mode_t mode, char *buf)
{
    buf[0] = S_ISDIR(mode)  ? 'd' :
             S_ISLNK(mode)  ? 'l' :
             S_ISFIFO(mode) ? 'p' :
#ifdef S_ISSOCK
             S_ISSOCK(mode) ? 's' :
#endif
             S_ISBLK(mode)  ? 'b' :
             S_ISCHR(mode)  ? 'c' : '-';
    buf[1] = (mode & S_IRUSR) ? 'r' : '-';
    buf[2] = (mode & S_IWUSR) ? 'w' : '-';
    buf[3] = (mode & S_ISUID) ? 's' : (mode & S_IXUSR) ? 'x' : '-';
    buf[4] = (mode & S_IRGRP) ? 'r' : '-';
    buf[5] = (mode & S_IWGRP) ? 'w' : '-';
    buf[6] = (mode & S_ISGID) ? 's' : (mode & S_IXGRP) ? 'x' : '-';
    buf[7] = (mode & S_IROTH) ? 'r' : '-';
    buf[8] = (mode & S_IWOTH) ? 'w' : '-';
#ifdef S_ISVTX
    buf[9] = (mode & S_ISVTX) ? 't' : (mode & S_IXOTH) ? 'x' : '-';
#else
    buf[9] = (mode & S_IXOTH) ? 'x' : '-';
#endif
    buf[10] = '\0';
}

static const char *color_for(mode_t mode)
{
    if (!flag_color)        return "";
    if (S_ISDIR(mode))      return COL_DIR;
    if (S_ISLNK(mode))      return COL_LINK;
    if (mode & (S_IXUSR|S_IXGRP|S_IXOTH)) return COL_EXEC;
    return "";
}

typedef struct {
    char      name[1024];
    char      fullpath[2048];
    struct stat st;
} Entry;

typedef struct {
    Entry  *data;
    size_t  len;
    size_t  cap;
} EntryList;

static void el_init(EntryList *el)   { el->data = NULL; el->len = 0; el->cap = 0; }
static void el_free(EntryList *el)   { free(el->data); el->data = NULL; el->len = 0; el->cap = 0; }

static int el_push(EntryList *el, const Entry *e)
{
    if (el->len == el->cap) {
        size_t nc = el->cap ? el->cap * 2 : 32;
        Entry *nd = realloc(el->data, nc * sizeof *nd);
        if (!nd) { perror("realloc"); return -1; }
        el->data = nd; el->cap = nc;
    }
    el->data[el->len++] = *e;
    return 0;
}

static int cmp_name(const void *a, const void *b)
{
    return strcmp(((Entry *)a)->name, ((Entry *)b)->name);
}
static int cmp_size(const void *a, const void *b)
{
    off_t sa = ((Entry *)a)->st.st_size;
    off_t sb = ((Entry *)b)->st.st_size;
    return (sb > sa) - (sb < sa);   
}
static int cmp_time(const void *a, const void *b)
{
    time_t ta = ((Entry *)a)->st.st_mtime;
    time_t tb = ((Entry *)b)->st.st_mtime;
    return (tb > ta) - (tb < ta);   
}
static int cmp_name_r(const void *a, const void *b) { return cmp_name(b, a); }
static int cmp_size_r(const void *a, const void *b) { return cmp_size(b, a); }
static int cmp_time_r(const void *a, const void *b) { return cmp_time(b, a); }

static void sort_entries(EntryList *el)
{
    int (*fn)(const void *, const void *);
    if      (flag_sort_sz && flag_reverse) fn = cmp_size_r;
    else if (flag_sort_sz)                 fn = cmp_size;
    else if (flag_time    && flag_reverse) fn = cmp_time_r;
    else if (flag_time)                    fn = cmp_time;
    else if (flag_reverse)                 fn = cmp_name_r;
    else                                   fn = cmp_name;
    qsort(el->data, el->len, sizeof *el->data, fn);
}

static void print_entry(const Entry *e)
{
    const char *col   = color_for(e->st.st_mode);
    const char *reset = flag_color ? COL_RESET : "";

    if (flag_inode)
        printf("%8llu ", (unsigned long long)e->st.st_ino);

    if (flag_long) {
        char     modestr[12];
        char     sizebuf[16];
        char     timebuf[20];
        struct tm *tm = localtime(&e->st.st_mtime);

        mode_str(e->st.st_mode, modestr);
        if (flag_human)
            human_size(e->st.st_size, sizebuf, sizeof sizebuf);
        else
            snprintf(sizebuf, sizeof sizebuf, "%8lld", (long long)e->st.st_size);
        strftime(timebuf, sizeof timebuf, "%Y-%m-%d %H:%M", tm);

        struct passwd *pw = getpwuid(e->st.st_uid);
        struct group  *gr = getgrgid(e->st.st_gid);
        const char *owner = pw ? pw->pw_name : "?";
        const char *group = gr ? gr->gr_name : "?";

        printf("%s %2lu %-8s %-8s %s %s %s%s%s",
               modestr,
               (unsigned long)e->st.st_nlink,
               owner, group,
               sizebuf,
               timebuf,
               col, e->name, reset);

        
        if (S_ISLNK(e->st.st_mode)) {
            char target[1024] = {0};
            if (readlink(e->fullpath, target, sizeof target - 1) != -1)
                printf(" -> %s", target);
        }
        printf("\n");

    } else if (flag_one) {
        printf("%s%s%s\n", col, e->name, reset);
    } else {
        printf("%s%s%s  ", col, e->name, reset);
    }
}

static int list_path(const char *path)
{
    struct stat st;
    if (lstat(path, &st) == -1) {
        fprintf(stderr, "%s: cannot access '%s': %s\n",
                PROG_NAME, path, strerror(errno));
        return 1;
    }

    if (!S_ISDIR(st.st_mode)) {
        Entry e;
        snprintf(e.name,     sizeof e.name,     "%s", path);
        snprintf(e.fullpath, sizeof e.fullpath,  "%s", path);
        e.st = st;
        print_entry(&e);
        if (!flag_long && !flag_one) printf("\n");
        return 0;
    }

    DIR *dir = opendir(path);
    if (!dir) {
        fprintf(stderr, "%s: cannot open directory '%s': %s\n",
                PROG_NAME, path, strerror(errno));
        return 1;
    }

    EntryList el;
    el_init(&el);

    struct dirent *de;
    while ((de = readdir(dir)) != NULL) {
        if (!flag_all && de->d_name[0] == '.') continue;

        Entry e;
        snprintf(e.name,     sizeof e.name,    "%s", de->d_name);
        snprintf(e.fullpath, sizeof e.fullpath, "%s/%s", path, de->d_name);

        if (lstat(e.fullpath, &e.st) == -1) {
            memset(&e.st, 0, sizeof e.st);
        }
        el_push(&el, &e);
    }
    closedir(dir);

    sort_entries(&el);

    if (flag_long) {
        blkcnt_t total = 0;
        for (size_t i = 0; i < el.len; i++) total += el.data[i].st.st_blocks;
        printf("total %lld\n", (long long)total / 2);
    }

    for (size_t i = 0; i < el.len; i++)
        print_entry(&el.data[i]);

    if (!flag_long && !flag_one && el.len > 0)
        printf("\n");

    el_free(&el);
    return 0;
}

int main(int argc, char **argv)
{
    if (!isatty(STDOUT_FILENO))
        flag_color = 0;

    char *paths[1024];
    int   pathc = 0;
    int   status = 0;

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (strcmp(arg, "--") == 0) {
            for (int j = i + 1; j < argc && pathc < 1024; j++)
                paths[pathc++] = argv[j];
            break;
        }

        if (arg[0] != '-') {
            if (pathc < 1024) paths[pathc++] = argv[i];
            continue;
        }

        if (strcmp(arg, "--help")     == 0) { help_menu();    return 0; }
        if (strcmp(arg, "--version")  == 0) { version_flag(); return 0; }
        if (strcmp(arg, "--all")      == 0) { flag_all     = 1; continue; }
        if (strcmp(arg, "--reverse")  == 0) { flag_reverse = 1; continue; }
        if (strcmp(arg, "--no-color") == 0) { flag_color   = 0; continue; }

        for (int k = 1; arg[k] != '\0'; k++) {
            switch (arg[k]) {
                case 'a': flag_all     = 1; break;
                case 'l': flag_long    = 1; break;
                case 'h': flag_human   = 1; break;
                case 'r': flag_reverse = 1; break;
                case 'S': flag_sort_sz = 1; break;
                case 't': flag_time    = 1; break;
                case 'i': flag_inode   = 1; break;
                case '1': flag_one     = 1; break;
                case 'v': version_flag(); return 0;
                default:
                    fprintf(stderr, "%s: invalid option -- '%c'\n", PROG_NAME, arg[k]);
                    fprintf(stderr, "Try '%s --help' for more information\n", PROG_NAME);
                    return EXIT_FAILURE;
            }
        }
    }

    if (flag_long) flag_one = 0;

    if (pathc == 0) {
        status = list_path(".");
    } else if (pathc == 1) {
        status = list_path(paths[0]);
    } else {
        for (int i = 0; i < pathc; i++) {
            printf("%s:\n", paths[i]);
            if (list_path(paths[i]) != 0) status = 1;
            if (i + 1 < pathc) printf("\n");
        }
    }

    return status;
}
