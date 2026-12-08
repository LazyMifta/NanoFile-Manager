#define _XOPEN_SOURCE 700
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "logger.h"
#include "utils.h"

int get_log_path(char *out, size_t size)
{
    return make_path(out, size, data_dir, "nanofile.log");
}

void log_action(const char *action, const char *details, int err)
{
    char log_path[PATH_LEN];
    char line[PATH_LEN * 2 + 256];
    char stamp[32];
    int n;

    if (get_log_path(log_path, sizeof log_path) == -1) {
        return;
    }
    format_time(time(NULL), stamp, sizeof stamp);

    if (err == 0) {
        n = snprintf(line, sizeof line, "%s | %s | %s | OK", stamp, action, details);
    } else {
        n = snprintf(line, sizeof line, "%s | %s | %s | FAILED: %s",
                     stamp, action, details, error_text(err));
    }
    if (n < 0) {
        return;
    }
    if ((size_t)n > sizeof line - 2) {      /* text was cut: keep room for '\n' */
        n = (int)sizeof line - 2;
    }
    for (int i = 0; i < n; i++) {           /* one action = exactly one line */
        if ((unsigned char)line[i] < 32 || line[i] == 127) {
            line[i] = '?';
        }
    }
    line[n++] = '\n';

    int fd = open(log_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (fd == -1) {
        return;                              /* logging must never stop the program */
    }
    write_all(fd, line, (size_t)n);
    close(fd);
}

int report_failure(const char *action, const char *path,
                   const char *details, int err)
{
    printf("Error: cannot %s '%s': %s\n", action, path, error_text(err));
    log_action(action, details != NULL ? details : path, err);
    return -1;
}
