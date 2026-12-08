#ifndef EXTRAS_H
#define EXTRAS_H

/* Same rules as fileops.h: print the result, write the log, return 0 or -1. */

int make_hard_link(const char *target, const char *link_path);
int make_symbolic_link(const char *target, const char *link_path);
int backup_item(const char *source);
int change_permissions(const char *path, const char *mode_text);
int search_by_name(const char *start, const char *pattern);

#endif
