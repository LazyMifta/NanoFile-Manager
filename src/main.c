#define _XOPEN_SOURCE 700
#include <stdio.h>
#include "menu.h"
#include "utils.h"

int main(void)
{
    char line[64];
    int choice;

    if (init_data_dir() == -1) {
        return 1;
    }

    while (1) {
        print_menu();
        int rc = read_line("Enter your choice: ", line, sizeof line);
        if (rc == -1) {                         /* Ctrl+D or end of input */
            printf("\nInput ended. Goodbye!\n");
            break;
        }
        if (rc == -2) {                         /* line too long (message already shown) */
            continue;
        }
        if (parse_choice(line, &choice) == -1) {
            printf("Invalid choice. Please type a number from 0 to %d.\n", MAX_CHOICE);
            continue;
        }
        if (choice == 0) {
            printf("Goodbye!\n");
            break;
        }
        run_choice(choice);
    }
    return 0;
}
