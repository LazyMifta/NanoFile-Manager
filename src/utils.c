#define _XOPEN_SOURCE 700
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <sys/stat.h>
#include "utils.h"

char data_dir[PATH_LEN] = "";

/* Turn an error number into a readable sentence.
   Our own codes get our own text, everything else uses strerror(). */
const char *error_text(int err)
{
    switch (err) {
    case ERR_SAME_FILE:    return "source and destination are the same file";
    case ERR_DANGEROUS:    return "refusing to touch '.', '..' or the root folder";
    case ERR_CROSS_FS_DIR: return "moving a folder to another file system is not supported";
    case ERR_BAD_INFO:     return "the trash record is damaged";
    case ERR_NOT_REGULAR:  return "only regular files can be used here";
    case ERR_BAD_NAME:     return "the name contains a line break";
    case ERR_NO_PARENT:    return "the original folder no longer exists";
    case ERR_BAD_ID:       return "not a valid trash ID (use the number shown in the trash list)";
    case ERR_BAD_INPUT:    return "invalid value (use 3 or 4 octal digits such as 644 or 0755)";
    case ERR_NO_ITEM:      return "there is no item with this ID in the trash";
    case ERR_HARDLINK_DIR: return "hard links to folders are not allowed";
    case ERR_TAR_FAILED:   return "the tar program did not finish successfully";
    default:               return strerror(err);
    }
}

/* Show a prompt and read one line from the keyboard.
   Returns  0 = ok (newline removed),
           -1 = end of input (Ctrl+D),
           -2 = line was too long (it is thrown away). */
int read_line(const char *prompt, char *buf, size_t size)
{
    printf("%s", prompt);
    fflush(stdout);

    if (fgets(buf, (int)size, stdin) == NULL) {
        buf[0] = '\0';
        return -1;
    }

    size_t len = strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
        len--;
    } else if (!feof(stdin)) {
        /* No newline and not at the end: the line did not fit. Throw the rest away. */
        int ch;
        while ((ch = getchar()) != '\n' && ch != EOF) {
        }
        buf[0] = '\0';
        printf("Input too long.\n");
        return -2;
    }
    if (len > 0 && buf[len - 1] == '\r') {
        buf[len - 1] = '\0';
    }
    return 0;
}

/* Like read_line, but an empty answer also counts as "cancelled". */
int ask_path(const char *prompt, char *buf, size_t size)
{
    if (read_line(prompt, buf, size) != 0) {
        return -1;
    }
    if (buf[0] == '\0') {
        printf("Nothing entered. Cancelled.\n");
        return -1;
    }
    return 0;
}

/* Ask a yes/no question. Returns 1 only for y / yes. */
int confirm(const char *question)
{
    char prompt[256];
    char answer[16];

    snprintf(prompt, sizeof prompt, "%s (y/n): ", question);
    if (read_line(prompt, answer, sizeof answer) != 0) {
        return 0;
    }
    return strcasecmp(answer, "y") == 0 || strcasecmp(answer, "yes") == 0;
}

/* Print text, but replace control characters so a strange file name
   cannot mess up the terminal. */
void print_safe(const char *text)
{
    for (const char *p = text; *p != '\0'; p++) {
        unsigned char c = (unsigned char)*p;
        if (c < 32 || c == 127) {
            putchar('?');
        } else {
            putchar(c);
        }
    }
}

/* Does something exist at this path? (lstat does not follow symlinks,
   so a broken symlink still counts as existing.) */
int path_exists(const char *path)
{
    struct stat st;
    return lstat(path, &st) == 0;
}

int is_directory(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

/* Two names are the same file when device number and inode number match. */
int same_file(const char *a, const char *b)
{
    struct stat sa, sb;
    if (stat(a, &sa) == -1 || stat(b, &sb) == -1) {
        return 0;
    }
    return sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

/* Join folder and name with a single '/'. Fails if the result is too long. */
int make_path(char *out, size_t size, const char *dir, const char *name)
{
    size_t dir_len = strlen(dir);
    const char *sep = (dir_len > 0 && dir[dir_len - 1] == '/') ? "" : "/";
    int n = snprintf(out, size, "%s%s%s", dir, sep, name);
    if (n < 0 || (size_t)n >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

/* Cut a path into its folder part and its last name.
   "a/b/c.txt" -> dir "a/b", base "c.txt";  "c.txt" -> dir ".", base "c.txt". */
void split_path(const char *path, char *dir, size_t dir_size,
                char *base, size_t base_size)
{
    char tmp[PATH_LEN];
    snprintf(tmp, sizeof tmp, "%s", path);

    size_t len = strlen(tmp);
    while (len > 1 && tmp[len - 1] == '/') {   /* remove trailing slashes */
        tmp[len - 1] = '\0';
        len--;
    }

    char *slash = strrchr(tmp, '/');
    if (slash == NULL) {
        snprintf(dir, dir_size, ".");
        snprintf(base, base_size, "%s", tmp);
    } else if (slash == tmp) {
        snprintf(dir, dir_size, "/");
        snprintf(base, base_size, "%s", slash + 1);
    } else {
        *slash = '\0';
        snprintf(dir, dir_size, "%s", tmp);
        snprintf(base, base_size, "%s", slash + 1);
    }
}

/* Paths like "/", ".", ".." or "x/.." must never be deleted, moved or renamed. */
int is_dangerous_path(const char *path)
{
    char dir[PATH_LEN];
    char base[PATH_LEN];

    split_path(path, dir, sizeof dir, base, sizeof base);
    return base[0] == '\0' || strcmp(base, ".") == 0 || strcmp(base, "..") == 0;
}

/* Full path of an item. The folder part is resolved with realpath(),
   but the last name is kept as it is (so a symlink stays a symlink). */
int get_absolute_path(const char *path, char *out, size_t size)
{
    char dir[PATH_LEN];
    char base[PATH_LEN];
    char resolved[PATH_MAX];

    split_path(path, dir, sizeof dir, base, sizeof base);
    if (realpath(dir, resolved) == NULL) {
        return -1;
    }
    if (strcmp(resolved, "/") == 0) {
        resolved[0] = '\0';        /* avoid a double slash: "" + "/name" */
    }
    int n = snprintf(out, size, "%s/%s", resolved, base);
    if (n < 0 || (size_t)n >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

/* If dst is an existing folder, the item goes INSIDE it (like the mv command). */
int resolve_destination(const char *src, const char *dst, char *out, size_t size)
{
    if (is_directory(dst)) {
        char dir[PATH_LEN];
        char base[PATH_LEN];
        split_path(src, dir, sizeof dir, base, sizeof base);
        return make_path(out, size, dst, base);
    }

    int n = snprintf(out, size, "%s", dst);
    if (n < 0 || (size_t)n >= size) {
        errno = ENAMETOOLONG;
        return -1;
    }
    return 0;
}

/* write() may write less than we asked. Keep writing until everything is out. */
int write_all(int fd, const char *buf, size_t count)
{
    size_t done = 0;
    while (done < count) {
        ssize_t n = write(fd, buf + done, count - done);
        if (n == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }
        done += (size_t)n;
    }
    return 0;
}

/* "2026-11-25 14:30:05" */
void format_time(time_t t, char *out, size_t size)
{
    struct tm *tm = localtime(&t);
    if (tm == NULL || strftime(out, size, "%Y-%m-%d %H:%M:%S", tm) == 0) {
        snprintf(out, size, "unknown time");
    }
}

/* Turn the mode bits into text like "-rwxr-xr-x". `out` needs 11 bytes. */
void mode_to_string(mode_t mode, char *out)
{
    out[0] = S_ISDIR(mode) ? 'd' : S_ISLNK(mode) ? 'l' : S_ISREG(mode) ? '-'
           : S_ISCHR(mode) ? 'c' : S_ISBLK(mode) ? 'b' : S_ISFIFO(mode) ? 'p'
           : S_ISSOCK(mode) ? 's' : '?';
    out[1] = (mode & S_IRUSR) ? 'r' : '-';
    out[2] = (mode & S_IWUSR) ? 'w' : '-';
    out[3] = (mode & S_IXUSR) ? 'x' : '-';
    out[4] = (mode & S_IRGRP) ? 'r' : '-';
    out[5] = (mode & S_IWGRP) ? 'w' : '-';
    out[6] = (mode & S_IXGRP) ? 'x' : '-';
    out[7] = (mode & S_IROTH) ? 'r' : '-';
    out[8] = (mode & S_IWOTH) ? 'w' : '-';
    out[9] = (mode & S_IXOTH) ? 'x' : '-';
    out[10] = '\0';
}

/* Create one folder; it is fine if it already exists. */
static int make_dir_if_missing(const char *path)
{
    if (mkdir(path, 0700) == -1) {
        if (errno != EEXIST) {
            return -1;
        }
        if (!is_directory(path)) {
            errno = ENOTDIR;
            return -1;
        }
    }
    return 0;
}

/* Find (and create) the folder for trash, backups and the log.
   Default: ~/.nanofile   (tests can set NANOFILE_HOME to use another place). */
int init_data_dir(void)
{
    const char *custom = getenv("NANOFILE_HOME");
    const char *home = getenv("HOME");
    char first[PATH_LEN];
    char resolved[PATH_MAX];
    int n;

    if (custom != NULL && custom[0] != '\0') {
        n = snprintf(first, sizeof first, "%s", custom);
    } else if (home != NULL && home[0] != '\0') {
        n = snprintf(first, sizeof first, "%s/.nanofile", home);
    } else {
        printf("Error: cannot find your home folder (HOME is not set).\n");
        return -1;
    }
    if (n < 0 || (size_t)n >= sizeof first) {
        printf("Error: the data folder path is too long.\n");
        return -1;
    }

    if (make_dir_if_missing(first) == -1) {
        printf("Error: cannot create data folder '%s': %s\n", first, strerror(errno));
        return -1;
    }
    /* Use the full path, so the program still finds it after 'change folder'. */
    if (realpath(first, resolved) == NULL) {
        printf("Error: cannot use data folder '%s': %s\n", first, strerror(errno));
        return -1;
    }
    snprintf(data_dir, sizeof data_dir, "%s", resolved);

    const char *parts[] = { "trash", "trash/files", "trash/info", "backups" };
    for (size_t i = 0; i < sizeof parts / sizeof parts[0]; i++) {
        char path[PATH_LEN];
        if (make_path(path, sizeof path, data_dir, parts[i]) == -1 ||
            make_dir_if_missing(path) == -1) {
            printf("Error: cannot create '%s/%s': %s\n", data_dir, parts[i],
                   strerror(errno));
            return -1;
        }
    }
    return 0;
}
