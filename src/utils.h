#ifndef UTILS_H
#define UTILS_H

#include <stddef.h>
#include <time.h>
#include <sys/types.h>

/* Maximum length of any path we handle (same as Linux PATH_MAX). */
#define PATH_LEN 4096

/* Our own error codes. They are bigger than every real errno value,
   so they can never be confused with a system error. */
#define ERR_SAME_FILE     1001
#define ERR_DANGEROUS     1002
#define ERR_CROSS_FS_DIR  1003
#define ERR_BAD_INFO      1004
#define ERR_NOT_REGULAR   1005
#define ERR_BAD_NAME      1006
#define ERR_NO_PARENT     1007
#define ERR_BAD_ID        1008
#define ERR_BAD_INPUT     1009
#define ERR_NO_ITEM       1010
#define ERR_HARDLINK_DIR  1011
#define ERR_TAR_FAILED    1012

/* Folder where NanoFile keeps its trash, backups and log file. */
extern char data_dir[PATH_LEN];

/* ---- messages and input ---- */
const char *error_text(int err);
int  read_line(const char *prompt, char *buf, size_t size);
int  ask_path(const char *prompt, char *buf, size_t size);
int  confirm(const char *question);
void print_safe(const char *text);

/* ---- paths and files ---- */
int  path_exists(const char *path);
int  is_directory(const char *path);
int  same_file(const char *a, const char *b);
int  is_dangerous_path(const char *path);
int  make_path(char *out, size_t size, const char *dir, const char *name);
void split_path(const char *path, char *dir, size_t dir_size,
                char *base, size_t base_size);
int  get_absolute_path(const char *path, char *out, size_t size);
int  resolve_destination(const char *src, const char *dst,
                         char *out, size_t size);

/* ---- small helpers ---- */
int  write_all(int fd, const char *buf, size_t count);
void format_time(time_t t, char *out, size_t size);
void mode_to_string(mode_t mode, char *out);
int  init_data_dir(void);

#endif
