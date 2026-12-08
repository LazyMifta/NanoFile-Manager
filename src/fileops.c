#define _XOPEN_SOURCE 700
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fileops.h"
#include "logger.h"
#include "utils.h"

/* ------------------------------------------------------------------ */
/* List a folder                                                       */
/* ------------------------------------------------------------------ */

static void print_entry(const char *dir, const char *name)
{
    char full[PATH_LEN];
    char perms[11];
    char when[32];
    struct stat st;

    if (make_path(full, sizeof full, dir, name) == -1 || lstat(full, &st) == -1) {
        printf("%-10s %10s  %-19s ", "?", "?", "?");
        print_safe(name);
        printf("\n");
        return;
    }

    mode_to_string(st.st_mode, perms);
    format_time(st.st_mtime, when, sizeof when);
    printf("%-10s %10lld  %-19s ", perms, (long long)st.st_size, when);
    print_safe(name);

    if (S_ISLNK(st.st_mode)) {                 /* show where a symlink points */
        char target[PATH_LEN];
        ssize_t n = readlink(full, target, sizeof target - 1);
        if (n >= 0) {
            target[n] = '\0';
            printf(" -> ");
            print_safe(target);
        }
    }
    printf("\n");
}

int list_directory(const char *path)
{
    DIR *dir = opendir(path);
    if (dir == NULL) {
        return report_failure("list", path, NULL, errno);
    }

    printf("\nContents of %s\n", path);
    printf("%-10s %10s  %-19s %s\n", "PERMS", "SIZE", "MODIFIED", "NAME");

    int count = 0;
    struct dirent *entry;
    while (1) {
        errno = 0;                              /* to tell "end" from "error" */
        entry = readdir(dir);
        if (entry == NULL) {
            break;
        }
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        print_entry(path, entry->d_name);
        count++;
    }
    int err = errno;
    closedir(dir);
    if (err != 0) {
        return report_failure("list", path, NULL, err);
    }

    if (count == 0) {
        printf("(empty folder)\n");
    } else {
        printf("%d item(s)\n", count);
    }
    log_action("list", path, 0);
    return 0;
}

int change_directory(const char *path)
{
    if (chdir(path) == -1) {
        return report_failure("change folder", path, NULL, errno);
    }
    char cwd[PATH_LEN];
    if (getcwd(cwd, sizeof cwd) != NULL) {
        printf("Now in: ");
        print_safe(cwd);
        printf("\n");
    }
    log_action("change folder", path, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Create                                                              */
/* ------------------------------------------------------------------ */

int create_file(const char *path)
{
    /* O_EXCL: fail if the file already exists, so we never erase anything. */
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0644);
    if (fd == -1) {
        return report_failure("create file", path, NULL, errno);
    }
    if (close(fd) == -1) {
        return report_failure("create file", path, NULL, errno);
    }
    printf("File created: %s\n", path);
    log_action("create file", path, 0);
    return 0;
}

int create_folder(const char *path)
{
    if (mkdir(path, 0755) == -1) {
        return report_failure("create folder", path, NULL, errno);
    }
    printf("Folder created: %s\n", path);
    log_action("create folder", path, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Copy                                                                */
/* ------------------------------------------------------------------ */

/* Copy the bytes of one regular file into a NEW file.
   Returns 0, -1 (source problem) or -2 (destination problem); errno is set. */
int copy_data(const char *src, const char *dst)
{
    struct stat st;
    char buf[8192];
    int rc = 0;
    int err = 0;

    int in = open(src, O_RDONLY);
    if (in == -1) {
        return -1;
    }
    if (fstat(in, &st) == -1) {
        err = errno;
        close(in);
        errno = err;
        return -1;
    }

    /* O_EXCL: never overwrite. The new file gets the same permission bits. */
    int out = open(dst, O_WRONLY | O_CREAT | O_EXCL, st.st_mode & 0777);
    if (out == -1) {
        err = errno;
        close(in);
        errno = err;
        return -2;
    }

    while (1) {
        ssize_t n = read(in, buf, sizeof buf);
        if (n == 0) {                           /* end of file */
            break;
        }
        if (n == -1) {
            if (errno == EINTR) {
                continue;
            }
            err = errno;
            rc = -1;
            break;
        }
        if (write_all(out, buf, (size_t)n) == -1) {
            err = errno;
            rc = -2;
            break;
        }
    }

    close(in);
    if (close(out) == -1 && err == 0) {         /* close() can report a late write error */
        err = errno;
        rc = -2;
    }
    if (err != 0) {
        unlink(dst);                            /* do not leave a half-written copy */
        errno = err;
        return rc;
    }
    return 0;
}

/* Move a file across file systems: copy it, then remove the original. */
int move_by_copy(const char *src, const char *dst)
{
    int rc = copy_data(src, dst);
    if (rc != 0) {
        return rc;
    }
    if (unlink(src) == -1) {
        int err = errno;
        unlink(dst);                            /* undo the copy */
        errno = err;
        return -3;
    }
    return 0;
}

int copy_item(const char *src, const char *dst)
{
    char final_path[PATH_LEN];
    char details[PATH_LEN * 2 + 8];
    struct stat st;

    if (stat(src, &st) == -1) {
        return report_failure("copy", src, NULL, errno);
    }
    if (S_ISDIR(st.st_mode)) {
        return report_failure("copy", src, NULL, EISDIR);
    }
    if (!S_ISREG(st.st_mode)) {
        return report_failure("copy", src, NULL, ERR_NOT_REGULAR);
    }
    if (resolve_destination(src, dst, final_path, sizeof final_path) == -1) {
        return report_failure("copy", dst, NULL, errno);
    }
    snprintf(details, sizeof details, "%s -> %s", src, final_path);

    if (same_file(src, final_path)) {
        return report_failure("copy", src, details, ERR_SAME_FILE);
    }
    if (path_exists(final_path)) {
        return report_failure("copy", final_path, details, EEXIST);
    }

    int rc = copy_data(src, final_path);
    if (rc != 0) {
        return report_failure("copy", rc == -2 ? final_path : src, details, errno);
    }
    printf("Copied '%s' to '%s'\n", src, final_path);
    log_action("copy", details, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Rename and move                                                     */
/* ------------------------------------------------------------------ */

int rename_item(const char *old_path, const char *new_path)
{
    char details[PATH_LEN * 2 + 8];
    snprintf(details, sizeof details, "%s -> %s", old_path, new_path);

    if (is_dangerous_path(old_path) || is_dangerous_path(new_path)) {
        return report_failure("rename", old_path, details, ERR_DANGEROUS);
    }
    if (!path_exists(old_path)) {
        return report_failure("rename", old_path, details, ENOENT);
    }
    if (same_file(old_path, new_path)) {
        return report_failure("rename", old_path, details, ERR_SAME_FILE);
    }
    if (path_exists(new_path)) {                /* rename() would silently replace it */
        return report_failure("rename", new_path, details, EEXIST);
    }
    if (rename(old_path, new_path) == -1) {
        return report_failure("rename", old_path, details, errno);
    }
    printf("Renamed '%s' to '%s'\n", old_path, new_path);
    log_action("rename", details, 0);
    return 0;
}

int move_item(const char *src, const char *dst)
{
    char final_path[PATH_LEN];
    char details[PATH_LEN * 2 + 8];
    struct stat st;

    if (is_dangerous_path(src)) {
        return report_failure("move", src, NULL, ERR_DANGEROUS);
    }
    if (lstat(src, &st) == -1) {
        return report_failure("move", src, NULL, errno);
    }
    if (resolve_destination(src, dst, final_path, sizeof final_path) == -1) {
        return report_failure("move", dst, NULL, errno);
    }
    snprintf(details, sizeof details, "%s -> %s", src, final_path);

    if (same_file(src, final_path)) {
        return report_failure("move", src, details, ERR_SAME_FILE);
    }
    if (path_exists(final_path)) {
        return report_failure("move", final_path, details, EEXIST);
    }

    if (rename(src, final_path) == 0) {
        printf("Moved '%s' to '%s'\n", src, final_path);
        log_action("move", details, 0);
        return 0;
    }
    if (errno != EXDEV) {
        return report_failure("move", src, details, errno);
    }

    /* EXDEV: the destination is on another file system, rename() cannot do it. */
    if (!S_ISREG(st.st_mode)) {
        return report_failure("move", src, details, ERR_CROSS_FS_DIR);
    }
    int rc = move_by_copy(src, final_path);
    if (rc != 0) {
        return report_failure("move", rc == -2 ? final_path : src, details, errno);
    }
    printf("Moved '%s' to '%s' (copied across file systems)\n", src, final_path);
    log_action("move", details, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* View a file                                                         */
/* ------------------------------------------------------------------ */

/* Show a text file. Stops after max_lines lines (0 = show everything).
   Control characters are replaced by '.', so binary files cannot break the terminal. */
int view_file(const char *path, int max_lines)
{
    struct stat st;
    char buf[4096];
    int lines = 0;
    int stopped = 0;
    int last_char = '\n';

    if (stat(path, &st) == -1) {
        return report_failure("view", path, NULL, errno);
    }
    if (S_ISDIR(st.st_mode)) {
        return report_failure("view", path, NULL, EISDIR);
    }
    if (!S_ISREG(st.st_mode)) {
        return report_failure("view", path, NULL, ERR_NOT_REGULAR);
    }
    int fd = open(path, O_RDONLY);
    if (fd == -1) {
        return report_failure("view", path, NULL, errno);
    }

    printf("\n");
    while (!stopped) {
        ssize_t n = read(fd, buf, sizeof buf);
        if (n == 0) {
            break;
        }
        if (n == -1) {
            if (errno == EINTR) {
                continue;
            }
            int err = errno;
            close(fd);
            printf("\n");
            return report_failure("view", path, NULL, err);
        }
        for (ssize_t i = 0; i < n && !stopped; i++) {
            unsigned char c = (unsigned char)buf[i];
            if (c == '\n') {
                putchar('\n');
                lines++;
                if (max_lines > 0 && lines >= max_lines) {
                    stopped = 1;
                }
            } else if (c == '\t' || (c >= 32 && c != 127)) {
                putchar(c);
            } else {
                putchar('.');
            }
            last_char = c;
        }
    }
    close(fd);

    if (stopped) {
        printf("... (stopped after %d lines)\n", max_lines);
    } else if (last_char != '\n') {
        printf("\n");                           /* file did not end with a newline */
    }
    log_action("view", path, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* File information                                                    */
/* ------------------------------------------------------------------ */

static const char *file_type_name(mode_t mode)
{
    if (S_ISREG(mode))  return "regular file";
    if (S_ISDIR(mode))  return "directory";
    if (S_ISLNK(mode))  return "symbolic link";
    if (S_ISCHR(mode))  return "character device";
    if (S_ISBLK(mode))  return "block device";
    if (S_ISFIFO(mode)) return "named pipe (FIFO)";
    if (S_ISSOCK(mode)) return "socket";
    return "unknown";
}

int show_file_info(const char *path)
{
    struct stat st;
    char perms[11];
    char when[32];

    if (lstat(path, &st) == -1) {               /* lstat: describe a symlink itself */
        return report_failure("info", path, NULL, errno);
    }
    mode_to_string(st.st_mode, perms);
    struct passwd *pw = getpwuid(st.st_uid);
    struct group *gr = getgrgid(st.st_gid);

    printf("\n  Path        : ");
    print_safe(path);
    printf("\n  Type        : %s\n", file_type_name(st.st_mode));
    printf("  Size        : %lld bytes\n", (long long)st.st_size);
    printf("  Inode       : %llu\n", (unsigned long long)st.st_ino);
    printf("  Hard links  : %lu\n", (unsigned long)st.st_nlink);
    printf("  Permissions : %04o (%s)\n", (unsigned)(st.st_mode & 07777), perms);
    printf("  Owner       : %s (uid %u)\n", pw != NULL ? pw->pw_name : "?",
           (unsigned)st.st_uid);
    printf("  Group       : %s (gid %u)\n", gr != NULL ? gr->gr_name : "?",
           (unsigned)st.st_gid);
    printf("  Disk blocks : %lld (512 bytes each)\n", (long long)st.st_blocks);
    format_time(st.st_atime, when, sizeof when);
    printf("  Last access : %s\n", when);
    format_time(st.st_mtime, when, sizeof when);
    printf("  Modified    : %s\n", when);
    format_time(st.st_ctime, when, sizeof when);
    printf("  Status change : %s\n", when);

    if (S_ISLNK(st.st_mode)) {
        char target[PATH_LEN];
        ssize_t n = readlink(path, target, sizeof target - 1);
        if (n >= 0) {
            target[n] = '\0';
            printf("  Points to   : ");
            print_safe(target);
            printf("\n");
        }
    }
    log_action("info", path, 0);
    return 0;
}
