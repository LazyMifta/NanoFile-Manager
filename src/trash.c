/* The trash lives in  <data_dir>/trash/
     files/<ID>        the deleted item itself
     info/<ID>.info    two text lines: original full path, time of deletion
   IDs are simple numbers 1, 2, 3 ... */
#define _XOPEN_SOURCE 700
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <ftw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "fileops.h"
#include "logger.h"
#include "trash.h"
#include "utils.h"

#define MAX_ID 999999999L

/* ------------------------------------------------------------------ */
/* Small helpers                                                       */
/* ------------------------------------------------------------------ */

static int files_path_for(long id, char *out, size_t size)
{
    char name[64];
    snprintf(name, sizeof name, "trash/files/%ld", id);
    return make_path(out, size, data_dir, name);
}

static int info_path_for(long id, char *out, size_t size)
{
    char name[64];
    snprintf(name, sizeof name, "trash/info/%ld.info", id);
    return make_path(out, size, data_dir, name);
}

static DIR *open_info_dir(void)
{
    char path[PATH_LEN];
    if (make_path(path, sizeof path, data_dir, "trash/info") == -1) {
        return NULL;
    }
    return opendir(path);
}

/* "12.info" -> 12.  Returns -1 for any other name. */
static int id_from_info_name(const char *name, long *id)
{
    char *end;
    if (name[0] < '0' || name[0] > '9') {
        return -1;
    }
    long value = strtol(name, &end, 10);
    if (strcmp(end, ".info") != 0 || value < 1 || value > MAX_ID) {
        return -1;
    }
    *id = value;
    return 0;
}

/* The ID typed by the user: only digits, 1 to 9 of them, not zero.
   This also stops tricks like "../../etc/passwd". */
static int parse_id(const char *text, long *id)
{
    size_t len = strlen(text);
    if (len == 0 || len > 9) {
        return -1;
    }
    for (size_t i = 0; i < len; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return -1;
        }
    }
    long value = strtol(text, NULL, 10);
    if (value < 1) {
        return -1;
    }
    *id = value;
    return 0;
}

/* Highest ID in the trash (0 if the trash is empty), or -1 on error. */
static long find_max_id(void)
{
    DIR *dir = open_info_dir();
    if (dir == NULL) {
        return -1;
    }
    long max = 0;
    struct dirent *entry;
    while (1) {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) {
            break;
        }
        long id;
        if (id_from_info_name(entry->d_name, &id) == 0 && id > max) {
            max = id;
        }
    }
    int err = errno;
    closedir(dir);
    if (err != 0) {
        errno = err;
        return -1;
    }
    return max;
}

/* Read the .info file of an item. Returns 0, or -1 with errno set. */
static int read_info(long id, char *orig, size_t orig_size,
                     char *when, size_t when_size)
{
    char info_path[PATH_LEN];
    if (info_path_for(id, info_path, sizeof info_path) == -1) {
        return -1;
    }
    FILE *fp = fopen(info_path, "r");
    if (fp == NULL) {
        return -1;
    }
    int ok = fgets(orig, (int)orig_size, fp) != NULL &&
             fgets(when, (int)when_size, fp) != NULL;
    fclose(fp);

    size_t len = ok ? strlen(orig) : 0;
    if (!ok || len == 0 || orig[len - 1] != '\n') {
        errno = ERR_BAD_INFO;
        return -1;
    }
    orig[len - 1] = '\0';
    when[strcspn(when, "\n")] = '\0';
    if (orig[0] != '/') {
        errno = ERR_BAD_INFO;
        return -1;
    }
    return 0;
}

/* Check the typed ID and read its .info file. Prints the error itself. */
static int load_item(const char *action, const char *id_text, long *id,
                     char *orig, size_t orig_size, char *when, size_t when_size)
{
    if (parse_id(id_text, id) == -1) {
        return report_failure(action, id_text, NULL, ERR_BAD_ID);
    }
    if (read_info(*id, orig, orig_size, when, when_size) == -1) {
        int err = (errno == ENOENT) ? ERR_NO_ITEM : errno;
        return report_failure(action, id_text, NULL, err);
    }
    return 0;
}

/* Reserve a free ID by creating its .info file (O_EXCL means: only one
   program can win the same ID) and write the original path into it. */
static long claim_trash_id(const char *abs_path, char *info_path, size_t info_size,
                           char *files_path, size_t files_size)
{
    long max_id = find_max_id();
    if (max_id == -1) {
        return -1;
    }
    for (long id = max_id + 1; id <= max_id + 1000; id++) {
        if (id > MAX_ID) {
            errno = ENOSPC;
            return -1;
        }
        if (files_path_for(id, files_path, files_size) == -1 ||
            info_path_for(id, info_path, info_size) == -1) {
            return -1;
        }
        if (path_exists(files_path)) {          /* leftover data: skip this ID */
            continue;
        }
        int fd = open(info_path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (fd == -1) {
            if (errno == EEXIST) {
                continue;
            }
            return -1;
        }

        char when[32];
        char text[PATH_LEN + 64];
        format_time(time(NULL), when, sizeof when);
        int n = snprintf(text, sizeof text, "%s\n%s\n", abs_path, when);
        if (n < 0 || (size_t)n >= sizeof text) {
            close(fd);
            unlink(info_path);
            errno = ENAMETOOLONG;
            return -1;
        }
        if (write_all(fd, text, (size_t)n) == -1) {
            int err = errno;
            close(fd);
            unlink(info_path);
            errno = err;
            return -1;
        }
        if (close(fd) == -1) {
            int err = errno;
            unlink(info_path);
            errno = err;
            return -1;
        }
        return id;
    }
    errno = EEXIST;
    return -1;
}

/* ------------------------------------------------------------------ */
/* Move to trash                                                       */
/* ------------------------------------------------------------------ */

int trash_item(const char *path)
{
    char abs_path[PATH_LEN];
    char info_path[PATH_LEN];
    char files_path[PATH_LEN];
    struct stat st;

    if (is_dangerous_path(path)) {
        return report_failure("move to trash", path, NULL, ERR_DANGEROUS);
    }
    if (lstat(path, &st) == -1) {
        return report_failure("move to trash", path, NULL, errno);
    }
    if (get_absolute_path(path, abs_path, sizeof abs_path) == -1) {
        return report_failure("move to trash", path, NULL, errno);
    }
    if (strchr(abs_path, '\n') != NULL) {       /* would break the .info file */
        return report_failure("move to trash", path, NULL, ERR_BAD_NAME);
    }

    long id = claim_trash_id(abs_path, info_path, sizeof info_path,
                             files_path, sizeof files_path);
    if (id == -1) {
        return report_failure("move to trash", path, NULL, errno);
    }

    int err = 0;
    if (rename(path, files_path) == -1) {
        err = errno;
        if (err == EXDEV) {                     /* trash is on another file system */
            if (S_ISREG(st.st_mode)) {
                err = (move_by_copy(path, files_path) == 0) ? 0 : errno;
            } else {
                err = ERR_CROSS_FS_DIR;
            }
        }
    }
    if (err != 0) {
        unlink(info_path);                      /* give the ID back */
        return report_failure("move to trash", path, NULL, err);
    }

    printf("Moved to trash (ID %ld): %s\n", id, path);
    log_action("move to trash", abs_path, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* List the trash                                                      */
/* ------------------------------------------------------------------ */

int list_trash(void)
{
    DIR *dir = open_info_dir();
    if (dir == NULL) {
        return report_failure("list trash", "trash", NULL, errno);
    }

    printf("\n%-6s %-5s %-19s  %s\n", "ID", "TYPE", "DELETED AT", "ORIGINAL LOCATION");
    int count = 0;
    struct dirent *entry;
    while (1) {
        errno = 0;
        entry = readdir(dir);
        if (entry == NULL) {
            break;
        }
        long id;
        if (id_from_info_name(entry->d_name, &id) == -1) {
            continue;
        }

        char orig[PATH_LEN];
        char when[64];
        char files_path[PATH_LEN];
        struct stat st;
        const char *type = "?";

        if (read_info(id, orig, sizeof orig, when, sizeof when) == -1) {
            printf("%-6ld (damaged trash record)\n", id);
            count++;
            continue;
        }
        if (files_path_for(id, files_path, sizeof files_path) == 0 &&
            lstat(files_path, &st) == 0) {
            type = S_ISDIR(st.st_mode) ? "dir" : S_ISLNK(st.st_mode) ? "link" : "file";
        }
        printf("%-6ld %-5s %-19s  ", id, type, when);
        print_safe(orig);
        printf("\n");
        count++;
    }
    int err = errno;
    closedir(dir);
    if (err != 0) {
        return report_failure("list trash", "trash", NULL, err);
    }

    if (count == 0) {
        printf("(the trash is empty)\n");
    } else {
        printf("%d item(s) in the trash\n", count);
    }
    log_action("list trash", "trash", 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Restore                                                             */
/* ------------------------------------------------------------------ */

int restore_item(const char *id_text)
{
    long id;
    char orig[PATH_LEN];
    char when[64];
    char files_path[PATH_LEN];
    char info_path[PATH_LEN];
    char dir[PATH_LEN];
    char base[PATH_LEN];
    struct stat st;

    if (load_item("restore", id_text, &id, orig, sizeof orig, when, sizeof when) == -1) {
        return -1;
    }
    if (files_path_for(id, files_path, sizeof files_path) == -1 ||
        info_path_for(id, info_path, sizeof info_path) == -1) {
        return report_failure("restore", id_text, NULL, errno);
    }
    if (lstat(files_path, &st) == -1) {         /* the .info file exists, the data does not */
        return report_failure("restore", id_text, NULL,
                              errno == ENOENT ? ERR_BAD_INFO : errno);
    }

    split_path(orig, dir, sizeof dir, base, sizeof base);
    if (!is_directory(dir)) {
        return report_failure("restore", orig, NULL, ERR_NO_PARENT);
    }
    if (path_exists(orig)) {                    /* never overwrite something */
        return report_failure("restore", orig, NULL, EEXIST);
    }

    int err = 0;
    if (rename(files_path, orig) == -1) {
        err = errno;
        if (err == EXDEV) {
            if (S_ISREG(st.st_mode)) {
                err = (move_by_copy(files_path, orig) == 0) ? 0 : errno;
            } else {
                err = ERR_CROSS_FS_DIR;
            }
        }
    }
    if (err != 0) {
        return report_failure("restore", orig, NULL, err);
    }

    if (unlink(info_path) == -1) {
        printf("Warning: could not remove the trash record: %s\n", strerror(errno));
    }
    printf("Restored: ");
    print_safe(orig);
    printf("\n");
    log_action("restore", orig, 0);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Delete from trash for good                                          */
/* ------------------------------------------------------------------ */

static int remove_error = 0;

/* Called by nftw() for every file and folder inside a folder tree.
   remove() deletes a file, or an (already empty) folder. */
static int remove_callback(const char *path, const struct stat *sb,
                           int type_flag, struct FTW *ftw)
{
    (void)sb;
    (void)type_flag;
    (void)ftw;
    if (remove(path) == -1) {
        remove_error = errno;
        return -1;
    }
    return 0;
}

int delete_from_trash(const char *id_text)
{
    long id;
    char orig[PATH_LEN];
    char when[64];
    char files_path[PATH_LEN];
    char info_path[PATH_LEN];
    struct stat st;
    int have_data = 1;

    if (load_item("delete forever", id_text, &id, orig, sizeof orig,
                  when, sizeof when) == -1) {
        return -1;
    }
    if (files_path_for(id, files_path, sizeof files_path) == -1 ||
        info_path_for(id, info_path, sizeof info_path) == -1) {
        return report_failure("delete forever", id_text, NULL, errno);
    }
    if (lstat(files_path, &st) == -1) {
        if (errno != ENOENT) {
            return report_failure("delete forever", id_text, NULL, errno);
        }
        have_data = 0;                          /* only the record is left */
    }

    printf("\nTrash item %ld, deleted at %s:\n  ", id, when);
    print_safe(orig);
    printf("\nThis will delete it permanently. It cannot be restored.\n");
    if (!confirm("Delete permanently?")) {
        printf("Cancelled. Nothing was deleted.\n");
        return 0;
    }

    int err = 0;
    if (have_data) {
        if (S_ISDIR(st.st_mode)) {
            /* FTW_DEPTH: contents first, then the folder. FTW_PHYS: never follow symlinks. */
            remove_error = 0;
            if (nftw(files_path, remove_callback, 16, FTW_DEPTH | FTW_PHYS) != 0) {
                err = (remove_error != 0) ? remove_error : errno;
            }
        } else if (unlink(files_path) == -1) {
            err = errno;
        }
    }
    if (err == 0 && unlink(info_path) == -1) {
        err = errno;
    }
    if (err != 0) {
        return report_failure("delete forever", orig, NULL, err);
    }

    printf("Deleted permanently.\n");
    log_action("delete forever", orig, 0);
    return 0;
}
