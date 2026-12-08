# NanoFile Manager - Project Proposal

**Course:** Operating System Lab (Linux)
**Team name:** ________________
**Team members (ID):** ________________ (leader), ________________, ________________

## Problem statement

Managing files in the Linux terminal means remembering many commands (`ls`, `cp`, `mv`,
`rm`, `chmod`) and their options. This is hard for beginners, and mistakes are costly:
`rm` deletes permanently with no way back. Graphical file managers are not available on
servers or SSH sessions, and they hide how the operating system really handles files.

## Proposed solution

NanoFile Manager is a menu-driven file manager written in C. The user types a number to
choose a task, so no shell commands need to be remembered. Deleted items go to a trash
folder and can be restored, and risky actions ask for confirmation. The program uses Linux
system calls directly (`open`, `read`, `write`, `stat`, `rename`, `unlink`, ...), which shows
how file operations work inside the operating system.

## OS concepts involved

File system (inodes, permissions, links), system calls, process management (`fork`, `exec`, `wait`).

## Approved scope (14 proposed features)

| Core (MVP) | Advanced |
|------------|----------|
| Numbered menu loop with safe input | Search by name |
| List files (name, type, rwx, size, time) | Change permissions (chmod) |
| Create file / folder, rename, move, copy | Hard and symbolic links |
| Safe delete: trash, list, restore | Disk usage |
| View content and file information | Backup with fork + exec + wait |
| Confirmations and errno error messages | Undo last operation |
| Operation log | Colored output |

**Result:** 11 of 14 implemented. Dropped to keep the code simple and explainable:
undo, disk usage, colored output (see `DESIGN.md`).

## Technology stack (approved)

C (GCC + Makefile) on Ubuntu / WSL2. POSIX/Linux system calls and libc only.
No `system()`, `popen()` or shell commands for core operations;
`fork()` + `execvp()` only for the backup feature.

## Expected outcome

A fast, safe, beginner-friendly terminal file manager with a trash/restore system,
a documented test suite, and a demo that proves the system calls are real (`strace`).
