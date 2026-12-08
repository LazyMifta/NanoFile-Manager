#ifndef LOGGER_H
#define LOGGER_H

#include <stddef.h>

/* Full path of the log file. */
int get_log_path(char *out, size_t size);

/* Add one line to the log. err == 0 means the action worked. */
void log_action(const char *action, const char *details, int err);

/* Print an error message, write it to the log, and return -1.
   path    = the item to show in the message
   details = text for the log (NULL means: use path) */
int report_failure(const char *action, const char *path,
                   const char *details, int err);

#endif
