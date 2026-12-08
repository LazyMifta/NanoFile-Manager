#define _XOPEN_SOURCE 700
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include "extras.h"
#include "fileops.h"
#include "logger.h"
#include "menu.h"
#include "trash.h"
#include "utils.h"

/* Print two menu entries side by side. */
static void menu_row(const char *left, const char *right)
{
    printf("  %-30s%s\n", left, right);
}

void print_menu(void)
{
    char cwd[PATH_LEN];
    if (getcwd(cwd, sizeof cwd) == NULL) {
        snprintf(cwd, sizeof cwd, "(unknown)");
    }

    printf("\n================ NanoFile Manager ================\n");
    printf(" Current folder: ");
    print_safe(cwd);
    printf("\n--------------------------------------------------\n");
    printf(" FILES AND FOLDERS\n");
    menu_row(" 1. Change folder",       " 2. List files");
    menu_row(" 3. Create file",         " 4. Create folder");
    menu_row(" 5. Rename",              " 6. Move");
    menu_row(" 7. Copy file",           " 8. View file content");
    menu_row(" 9. File information",    "");
    printf(" TRASH\n");
    menu_row("10. Delete (to trash)",   "11. List trash");
    menu_row("12. Restore from trash",  "13. Delete from trash for good");
    printf(" EXTRA TOOLS\n");
    menu_row("14. Create hard link",    "15. Create symbolic link");
    menu_row("16. Backup (tar.gz)",     "17. Change permissions");
    menu_row("18. Search by name",      "19. View operation log");
    printf("   0. Exit\n");
    printf("--------------------------------------------------\n");
}

/* Turn the typed text into a menu number. Returns -1 if it is not valid. */
int parse_choice(const char *text, int *choice)
{
    char *end;

    while (*text == ' ') {
        text++;
    }
    if (*text == '\0') {
        return -1;
    }
    errno = 0;
    long value = strtol(text, &end, 10);
    if (errno != 0 || end == text) {
        return -1;
    }
    while (*end == ' ') {
        end++;
    }
    if (*end != '\0') {                         /* extra characters such as "3abc" */
        return -1;
    }
    if (value < 0 || value > MAX_CHOICE) {
        return -1;
    }
    *choice = (int)value;
    return 0;
}

/* Ask for the needed input, then call the right function.
   The "&&" chain stops asking as soon as one answer is missing. */
void run_choice(int choice)
{
    char a[PATH_LEN];
    char b[PATH_LEN];

    switch (choice) {
    case 1:
        if (ask_path("Folder to go to: ", a, sizeof a) == 0) {
            change_directory(a);
        }
        break;
    case 2:
        if (read_line("Folder to list (Enter = current folder): ", a, sizeof a) == 0) {
            list_directory(a[0] != '\0' ? a : ".");
        }
        break;
    case 3:
        if (ask_path("New file name: ", a, sizeof a) == 0) {
            create_file(a);
        }
        break;
    case 4:
        if (ask_path("New folder name: ", a, sizeof a) == 0) {
            create_folder(a);
        }
        break;
    case 5:
        if (ask_path("Current name: ", a, sizeof a) == 0 &&
            ask_path("New name: ", b, sizeof b) == 0) {
            rename_item(a, b);
        }
        break;
    case 6:
        if (ask_path("Item to move: ", a, sizeof a) == 0 &&
            ask_path("Move to (new path, or an existing folder): ", b, sizeof b) == 0) {
            move_item(a, b);
        }
        break;
    case 7:
        if (ask_path("File to copy: ", a, sizeof a) == 0 &&
            ask_path("Copy to (new path, or an existing folder): ", b, sizeof b) == 0) {
            copy_item(a, b);
        }
        break;
    case 8:
        if (ask_path("File to view: ", a, sizeof a) == 0) {
            view_file(a, 50);
        }
        break;
    case 9:
        if (ask_path("File or folder name: ", a, sizeof a) == 0) {
            show_file_info(a);
        }
        break;
    case 10:
        if (ask_path("Item to delete: ", a, sizeof a) == 0) {
            printf("'%s' will be moved to the trash (you can restore it later).\n", a);
            if (confirm("Continue?")) {
                trash_item(a);
            } else {
                printf("Cancelled.\n");
            }
        }
        break;
    case 11:
        list_trash();
        break;
    case 12:
        if (ask_path("Trash ID to restore (see option 11): ", a, sizeof a) == 0) {
            restore_item(a);
        }
        break;
    case 13:
        if (ask_path("Trash ID to delete for good (see option 11): ", a, sizeof a) == 0) {
            delete_from_trash(a);
        }
        break;
    case 14:
        if (ask_path("Existing file to link to: ", a, sizeof a) == 0 &&
            ask_path("Name of the new hard link: ", b, sizeof b) == 0) {
            make_hard_link(a, b);
        }
        break;
    case 15:
        if (ask_path("Target the link should point to: ", a, sizeof a) == 0 &&
            ask_path("Name of the new symbolic link: ", b, sizeof b) == 0) {
            make_symbolic_link(a, b);
        }
        break;
    case 16:
        if (ask_path("File or folder to back up: ", a, sizeof a) == 0) {
            backup_item(a);
        }
        break;
    case 17:
        if (ask_path("File or folder name: ", a, sizeof a) == 0 &&
            ask_path("New permissions in octal (for example 644 or 755): ", b, sizeof b) == 0) {
            change_permissions(a, b);
        }
        break;
    case 18:
        if (ask_path("Part of the name to search for: ", a, sizeof a) == 0 &&
            read_line("Folder to search in (Enter = current folder): ", b, sizeof b) == 0) {
            search_by_name(b[0] != '\0' ? b : ".", a);
        }
        break;
    case 19:
        if (get_log_path(a, sizeof a) == 0 && path_exists(a)) {
            view_file(a, 0);
        } else {
            printf("The log is empty. Do something first!\n");
        }
        break;
    default:
        printf("Invalid choice.\n");
        break;
    }
}
