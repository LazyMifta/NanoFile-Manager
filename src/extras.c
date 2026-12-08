#define _XOPEN_SOURCE 700
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "extras.h"
#include "logger.h"
#include "utils.h"

#define MAX_SEARCH_DEPTH 40

/* ------------------------------------------------------------------ */
/* Links                                                               */
/* ------------------------------------------------------------------ */

int make_hard_link(const char *target, const char *link_path)
{
    char details[PATH_LEN * 2 + 8];
    struct stat st_target;
    struct stat st_link;

    snprintf(details, sizeof details, "%s -> %s", link_path, target);

    if (lstat(target, &st_target) == -1) {
        return report_failure("hard link", target, details, errno);
    }
    if (S_ISDIR(st_target.st_mode)) {
        return report_failure("hard link", target, details, ERR_HARDLINK_DIR);
    }
    /* link() fails with EEXIST if the new name is already taken. */
    if (link(target, link_path) == -1) {
        return report_failure("hard link", link_path, details, errno);
    }

    printf("Hard link created: '%s' -> '%s'\n", link_path, target);
    if (lstat(link_path, &st_link) == 0 && lstat(target, &st_target) == 0) {
        printf("  Inode of '%s': %llu\n", target, (unsigned long long)st_target.st_ino);
        printf("  Inode of '%s': %llu\n", link_path, (unsigned long long)st_link.st_ino);
        printf("  Both names share inode %llu (hard link count is now %lu).\n",
               (unsigned long long)st_link.st_ino, (unsigned long)st_link.st_nlink);
    }
    log_action("hard link", details, 0);
    return 0;
}

int make_symbolic_link(const char *target, const char *link_path)
{
    char details[PATH_LEN * 2 + 8];
    struct stat st_link;
    struct stat st_target;

    snprintf(details, sizeof details, "%s -> %s", link_path, target);

    /* symlink() only stores the text of the target; it does not check it. */
    if (symlink(target, link_path) == -1) {
        return report_failure("symbolic link", link_path, details, errno);
    }

    printf("Symbolic link created: '%s' -> '%s'\n", link_path, target);
    if (lstat(link_path, &st_link) == 0) {
        printf("  Inode of the link itself: %llu\n", (unsigned long long)st_link.st_ino);
    }
    if (stat(link_path, &st_target) == 0) {     /* stat follows the link */
        printf("  Inode of the target     : %llu (a symbolic link has its own inode)\n",
               (unsigned long long)st_target.st_ino);
    } else {
        printf("  Note: the target does not exist (yet), so this link is broken.\n");
    }
    if (target[0] != '/') {
        printf("  Note: a relative target is read from the folder that holds the link.\n");
    }
    log_action("symbolic link", details, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Backup with fork + exec + wait                                      */
/* ------------------------------------------------------------------ */

/* Make  <data_dir>/backups/<name>_<date>_<time>.tar.gz  using the tar program.
   fork() creates a child process, the child turns itself into tar with execvp(),
   and the parent waits for it with waitpid(). */
int backup_item(const char *source)
{
    char resolved[PATH_MAX];
    char dir[PATH_LEN];
    char base[PATH_LEN];
    char member[PATH_LEN + 4];
    char archive[PATH_LEN];
    char name[PATH_LEN];
    char stamp[32];
    char details[PATH_LEN * 2 + 8];

    /* realpath also gives a real name for "." and "..". */
    if (realpath(source, resolved) == NULL) {
        return report_failure("backup", source, NULL, errno);
    }
    split_path(resolved, dir, sizeof dir, base, sizeof base);
    if (base[0] == '\0') {                      /* the whole root folder */
        return report_failure("backup", source, NULL, ERR_DANGEROUS);
    }

    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    if (tm == NULL || strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", tm) == 0) {
        snprintf(stamp, sizeof stamp, "backup");
    }
    int n = snprintf(name, sizeof name, "backups/%s_%s.tar.gz", base, stamp);
    if (n < 0 || (size_t)n >= sizeof name ||
        make_path(archive, sizeof archive, data_dir, name) == -1) {
        return report_failure("backup", source, NULL, ENAMETOOLONG);
    }
    snprintf(details, sizeof details, "%s -> %s", resolved, archive);

    if (path_exists(archive)) {
        return report_failure("backup", archive, details, EEXIST);
    }

    /* A name that starts with '-' would look like a tar option, so add "./". */
    if (base[0] == '-') {
        snprintf(member, sizeof member, "./%s", base);
    } else {
        snprintf(member, sizeof member, "%s", base);
    }

    char *args[] = { "tar", "-czf", archive, "-C", dir, member, NULL };

    fflush(stdout);                             /* so the child does not copy unsent text */
    pid_t pid = fork();
    if (pid == -1) {
        return report_failure("backup", source, details, errno);
    }
    if (pid == 0) {
        /* ---- child process ---- */
        execvp("tar", args);
        /* execvp only returns if it failed */
        const char *msg = "backup: could not start the tar program\n";
        write(STDERR_FILENO, msg, strlen(msg));
        _exit(127);
    }

    /* ---- parent process ---- */
    int status = 0;
    while (waitpid(pid, &status, 0) == -1) {
        if (errno != EINTR) {
            return report_failure("backup", source, details, errno);
        }
    }
    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        unlink(archive);                        /* remove a broken archive */
        return report_failure("backup", source, details, ERR_TAR_FAILED);
    }

    printf("Backup created: %s\n", archive);
    log_action("backup", details, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* chmod                                                               */
/* ------------------------------------------------------------------ */

int change_permissions(const char *path, const char *mode_text)
{
    char details[PATH_LEN + 64];
    struct stat st;
    char perms[11];

    snprintf(details, sizeof details, "%s %s", path, mode_text);

    /* Accept only 3 or 4 octal digits such as 644 or 0755. */
    size_t len = strlen(mode_text);
    if (len < 3 || len > 4) {
        return report_failure("chmod", mode_text, details, ERR_BAD_INPUT);
    }
    for (size_t i = 0; i < len; i++) {
        if (mode_text[i] < '0' || mode_text[i] > '7') {
            return report_failure("chmod", mode_text, details, ERR_BAD_INPUT);
        }
    }
    long mode = strtol(mode_text, NULL, 8);

    if (is_dangerous_path(path)) {
        return report_failure("chmod", path, details, ERR_DANGEROUS);
    }
    if (chmod(path, (mode_t)mode) == -1) {
        return report_failure("chmod", path, details, errno);
    }
    if (stat(path, &st) == 0) {
        mode_to_string(st.st_mode, perms);
        printf("Permissions of '%s' are now %04o (%s)\n", path,
               (unsigned)(st.st_mode & 07777), perms);
    }
    log_action("chmod", details, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Search                                                              */
/* ------------------------------------------------------------------ */

/* Look in one folder, then in every sub-folder (recursion). */
static void search_in(const char *dir_path, const char *pattern, int depth, int *count)
{
    if (depth > MAX_SEARCH_DEPTH) {
        return;
    }
    DIR *dir = opendir(dir_path);
    if (dir == NULL) {
        printf("  (cannot read folder '%s': %s)\n", dir_path, error_text(errno));
        return;
    }

    struct dirent *entry;
    while (1) {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) {
            break;
        }
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        char full[PATH_LEN];
        struct stat st;
        if (make_path(full, sizeof full, dir_path, entry->d_name) == -1) {
            continue;                           /* path too long: skip it */
        }
        int is_dir = (lstat(full, &st) == 0 && S_ISDIR(st.st_mode));

        if (strstr(entry->d_name, pattern) != NULL) {
            printf("  ");
            print_safe(full);
            printf("%s\n", is_dir ? "/" : "");
            (*count)++;
        }
        if (is_dir) {                           /* lstat: symlinks are not followed */
            search_in(full, pattern, depth + 1, count);
        }
    }
    closedir(dir);
}

int search_by_name(const char *start, const char *pattern)
{
    struct stat st;
    char details[PATH_LEN * 2 + 16];
    int count = 0;

    snprintf(details, sizeof details, "'%s' in %s", pattern, start);

    if (stat(start, &st) == -1) {
        return report_failure("search", start, details, errno);
    }
    if (!S_ISDIR(st.st_mode)) {
        return report_failure("search", start, details, ENOTDIR);
    }

    printf("\nSearching for names containing '%s' in %s ...\n", pattern, start);
    search_in(start, pattern, 0, &count);
    printf("%d match(es) found.\n", count);
    log_action("search", details, 0);
    return 0;
}
