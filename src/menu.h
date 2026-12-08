#ifndef MENU_H
#define MENU_H

#define MAX_CHOICE 19

void print_menu(void);
int  parse_choice(const char *text, int *choice);
void run_choice(int choice);

#endif
