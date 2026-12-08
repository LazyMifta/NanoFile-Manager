# Operating System Concepts in NanoFile Manager

## 1. System calls
A system call is a request from a program to the kernel (the only code allowed to touch
files and devices). Functions like `open()` in C are small library wrappers around them.
NanoFile never uses `system()`, so every action is a visible system call
(`strace` shows them; `open()` appears as `openat`).

| Task | System calls |
|------|--------------|
| List | `opendir`, `readdir`, `lstat`, `readlink` |
| Create file / folder | `open(O_CREAT\|O_EXCL)`, `mkdir` |
| Copy | `open`, `read`, `write`, `close` |
| Rename / move | `rename` (fallback: copy + `unlink`) |
| Delete (trash) | `rename` |
| File info | `lstat`, `getpwuid`, `getgrgid` |
| Links | `link`, `symlink` |
| Permissions | `chmod` |
| Backup | `fork`, `execvp`, `waitpid` |

## 2. File system
- **Inode:** the structure that stores a file's data about itself: size, owner, permissions,
  times, where its data blocks are. The file name is only an entry in a folder that points
  to an inode number.
- **Folder:** a file that lists names and inode numbers.
- **Permissions:** owner/group/others x read/write/execute (`rwxr-xr-x` = octal `755`).
  `chmod` changes them; `stat` shows them.

## 3. Hard link vs symbolic link
- **Hard link:** a second name for the *same inode* (same inode number, link count goes up).
  The data survives until the last name is removed. Not allowed for folders and cannot cross
  file systems.
- **Symbolic link:** a small file with its *own inode* that stores a path. It breaks if the
  target is removed or moved.
NanoFile (menu 14, 15) prints the inode numbers so the difference is visible.

## 4. `rename()` and EXDEV
`rename()` only changes a directory entry, so it is instant, but it cannot move data to a
different file system. Then it fails with `EXDEV`. NanoFile handles this for files by
copying and then deleting the original (and refuses folders). Example: Linux home on
WSL2 versus `/mnt/c`.

## 5. File descriptors and flags
`open()` returns a small number (file descriptor) used by `read`, `write`, `close`.
`O_CREAT|O_EXCL` means "create, but fail if it exists", which prevents overwriting.
`read()`/`write()` may transfer fewer bytes than asked, so NanoFile loops until done.

## 6. Process management (backup feature)
- `fork()` creates a child process (a copy of the parent).
- `execvp("tar", ...)` replaces the child with the `tar` program.
- `waitpid()` makes the parent wait until the child ends and read its exit status.
Without `wait`, the child would become a zombie process.

## 7. Error handling
Failed system calls return `-1` and set `errno` (for example `EACCES` = "Permission
denied", `ENOENT` = "No such file or directory", `EEXIST` = "File exists").
`strerror(errno)` turns it into text. `errno` must be saved right after the failing call,
because later calls such as `printf` may change it.
