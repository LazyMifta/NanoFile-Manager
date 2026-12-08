#ifndef FILEOPS_H
#define FILEOPS_H

/* Every function below prints its own result message, writes the log,
   and returns 0 on success or -1 on failure. */

int list_directory(const char *path);
int change_directory(const char *path);
int create_file(const char *path);
int create_folder(const char *path);
int rename_item(const char *old_path, const char *new_path);
int move_item(const char *src, const char *dst);
int copy_item(const char *src, const char *dst);
int view_file(const char *path, int max_lines);
int show_file_info(const char *path);

/* Low-level helpers (also used by trash.c).
   copy_data:    0 = ok, -1 = problem with source, -2 = problem with destination
   move_by_copy: same, and -3 = copied but could not remove the source */
int copy_data(const char *src, const char *dst);
int move_by_copy(const char *src, const char *dst);

#endif
