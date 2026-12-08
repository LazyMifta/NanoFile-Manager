# NanoFile Manager

A small file manager for the Linux terminal, written in C. You do not type shell
commands: you type a **menu number** and answer a few questions. Every action uses
real Linux system calls (`open`, `read`, `write`, `stat`, `rename`, `unlink`, `link`,
`symlink`, `chmod`, `fork`, `execvp`, `waitpid` ...), not `system()` or shell commands.

Made for the Operating System Lab course (Ubuntu / WSL2).

## 1. Requirements

- Ubuntu or WSL2 (Ubuntu), `gcc`, `make`, `tar`

```
sudo apt update
sudo apt install build-essential
```

## 2. Build and run

```
make          # builds the program called ./nanofile
./nanofile    # starts the menu
```

Type the number of a task and press Enter. `0` exits. Typing something else
(letters, empty line, a very long line) just shows "Invalid choice" and never crashes.

Try it safely on practice files first:

```
cp -r examples /tmp/practice
cd /tmp/practice
~/path/to/nanofile/nanofile        # use the real path of your nanofile program
```

## 3. The menu

| # | Task | Main system calls |
|---|------|-------------------|
| 1 | Change folder | `chdir` |
| 2 | List files (type, rwx, size, time) | `opendir`, `readdir`, `lstat`, `readlink` |
| 3 | Create file | `open` with `O_CREAT \| O_EXCL` |
| 4 | Create folder | `mkdir` |
| 5 | Rename | `rename` |
| 6 | Move (file or folder) | `rename`; for files across file systems: copy + `unlink` |
| 7 | Copy file | `open`, `read`, `write`, `close` |
| 8 | View file content (first 50 lines) | `stat`, `open`, `read` |
| 9 | File information | `lstat`, `getpwuid`, `getgrgid` |
| 10 | Delete = move to trash | `rename` (fallback copy + `unlink`) |
| 11 | List trash | `opendir`, `readdir`, `fopen` |
| 12 | Restore from trash | `rename` |
| 13 | Delete from trash for good | `unlink`, `nftw` + `remove` |
| 14 | Create hard link | `link` |
| 15 | Create symbolic link | `symlink` |
| 16 | Backup a file/folder as `.tar.gz` | `fork`, `execvp("tar")`, `waitpid` |
| 17 | Change permissions | `chmod` |
| 18 | Search by name (all sub-folders) | `opendir`, `readdir`, `lstat` (recursion) |
| 19 | View operation log | `open`, `read` |

## 4. Rules the program follows

- **Nothing is overwritten.** Create, copy, move, rename and restore all refuse if the
  target name already exists.
- **Copy or move "into a folder":** if the destination is an existing folder, the item
  goes inside it (like `cp` / `mv`).
- **Delete is safe.** Option 10 moves the item to the trash. Option 12 restores it to its
  original full path. Restore refuses (and keeps the item in the trash) if the original
  folder no longer exists or the name is taken.
- **Permanent delete** only exists for trash items (option 13) and always asks first.
- **Refused paths:** `.`, `..` and `/` can never be deleted, renamed, moved or chmod-ed.
- **Copy works for regular files only.** Folders can be moved (same file system),
  trashed, backed up and searched, but not copied.
- Errors are shown as clear sentences built from `errno`
  (for example "Permission denied", "No such file or directory", "File exists").

## 5. Where NanoFile keeps its own data

Everything is inside `~/.nanofile/`:

```
~/.nanofile/nanofile.log      one line per action (time | action | details | OK or FAILED)
~/.nanofile/trash/files/      deleted items (named by ID: 1, 2, 3 ...)
~/.nanofile/trash/info/       ID.info = original path + deletion time
~/.nanofile/backups/          tar.gz archives made by option 16
```

Set the environment variable `NANOFILE_HOME` to use another folder
(the tests do this, so your real trash and log are never touched).

## 6. How to check that everything works

### 6.1 Automated tests (56 tests)

```
make test
```

Each test runs in its own temporary folder. Results are printed and saved to
`tests/TEST_REPORT.md` (this is your test report for the submission).

- Run it as a **normal user**. Four tests (permission denied, read-only folders ...)
  are skipped when you run as `root`, because root ignores permissions.
- Three tests (move/trash across file systems) use `/dev/shm`. If your system has no
  second file system there, they are skipped.

### 6.2 Memory-error check (optional, strict)

```
make asan
BIN=./nanofile-asan bash tests/run_tests.sh
```

This builds with AddressSanitizer and UndefinedBehaviorSanitizer. Any memory mistake
makes a test fail with a detailed message.

### 6.3 Manual 5-minute walk-through

Start in your practice folder (`cp -r examples /tmp/practice && cd /tmp/practice`)
and run `nanofile`. Type these inputs one after another:

| Input | What you should see |
|-------|---------------------|
| `2`, Enter | list of the practice files |
| `7`, `hello.txt`, `copy.txt` | "Copied 'hello.txt' to 'copy.txt'" |
| `7`, `hello.txt`, `hello.txt` | Error: source and destination are the same file |
| `7`, `my file.txt`, `my copy.txt` | works (names with spaces are fine) |
| `5`, `copy.txt`, `renamed.txt` | "Renamed ..." |
| `6`, `renamed.txt`, `sample_folder` | file moved into the folder |
| `10`, `notes.txt`, `y` | "Moved to trash (ID 1)" |
| `11` | notes.txt is listed with ID 1 |
| `12`, `1` | "Restored: .../notes.txt" |
| `14`, `hello.txt`, `hard.txt` | both names share the same inode |
| `15`, `hello.txt`, `soft.txt` | symbolic link has a different inode |
| `9`, `hello.txt` | inode, size, permissions, owner, times |
| `16`, `sample_folder` | "Backup created: ~/.nanofile/backups/..." |
| `17`, `hello.txt`, `600` | permissions now 0600 (-rw-------) |
| `18`, `report`, Enter | finds `sample_folder/inner/report.txt` |
| `19` | the log with every action above |

### 6.4 Prove the system calls are real

```
sudo apt install strace
printf '7\nhello.txt\ncopy.txt\n0\n' | strace -o /tmp/trace.txt -e trace=file,read,write,close ./nanofile > /dev/null
cat /tmp/trace.txt
```

Look in `trace.txt` for the `openat(...)` of `hello.txt` (read) and `copy.txt`
(create), then the `read(...)` / `write(...)` lines that copy the bytes. For rename,
use menu option 5 and look for the `rename` / `renameat2` line. The exact syscall
names depend on your glibc version (the C function `open()` shows up as `openat`),
so read your own trace before the demo.

## 7. OS concepts shown

- **File system:** inodes, directory entries, hard vs symbolic links, permissions, owner/group
- **System calls:** every file action goes straight to the kernel through libc wrappers
- **Process management:** `fork` + `execvp` + `waitpid` in the backup feature
- **Error handling:** `errno`, EXDEV (`rename()` cannot cross file systems, so we copy then delete)

## 8. Project layout

```
Makefile
src/
  main.c      menu loop
  menu.c      menu text and "what to ask for each number"
  fileops.c   list, create, rename, move, copy, view, info
  trash.c     trash, list, restore, delete for good
  extras.c    links, backup (fork/exec/wait), chmod, search
  utils.c     input reading, path helpers, error texts
  logger.c    operation log
tests/
  run_tests.sh      56 automated tests
  TEST_REPORT.md    written by the test script
examples/           practice files
```
