#ifndef TRASH_H
#define TRASH_H

/* Same rules as fileops.h: print the result, write the log, return 0 or -1. */

int trash_item(const char *path);              /* move an item into the trash */
int list_trash(void);                          /* show what is in the trash */
int restore_item(const char *id_text);         /* put an item back where it was */
int delete_from_trash(const char *id_text);    /* delete one trash item for good */

#endif
