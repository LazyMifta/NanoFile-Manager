# NanoFile Manager - Design

## Structure

| File | Job |
|------|-----|
| `main.c` | Menu loop: read a number, run the task, repeat until 0 |
| `menu.c` | Prints the menu; asks the needed questions for each number |
| `fileops.c` | List, create, rename, move, copy, view, file info |
| `trash.c` | Move to trash, list, restore, delete for good |
| `extras.c` | Hard/symbolic links, backup (fork/exec/wait), chmod, search |
| `utils.c` | Input reading, path helpers, error texts, data folder setup |
| `logger.c` | One log line per action |

Rule used everywhere: a function returns `0` (success) or `-1` (failure), prints its own
result message, and writes the log. Errors come from `errno` (`strerror`), plus a few
own codes (for example "same file").

## Data folder

Everything NanoFile stores is in `~/.nanofile/` (override with `NANOFILE_HOME`):

```
nanofile.log           time | action | details | OK or FAILED: reason
trash/files/<ID>       the deleted item
trash/info/<ID>.info   line 1: original full path, line 2: deletion time
backups/               tar.gz files from the backup feature
```

## Key decisions (and why)

- **Never overwrite.** Create/copy use `O_EXCL`; move, rename and restore check first.
  Reason: no accidental data loss.
- **Trash uses simple numeric IDs** (1, 2, 3 ...). The ID typed by the user must be digits
  only, which also blocks path tricks such as `../..`.
- **Restore refuses** if the original folder is gone or the name is taken; the item stays
  in the trash. Simplest safe behavior.
- **Move/trash across file systems** (`rename()` fails with `EXDEV`): files are copied then
  removed; folders are refused with a clear message.
- **`.`, `..` and `/` are refused** for delete, rename, move and chmod.
- **No `malloc`, no function pointers**, short functions: easy to explain line by line.
- **Backup** runs the `tar` program through `fork` + `execvp` + `waitpid`
  (the only place where another program is started).

## Dropped features

- **Undo:** interacts with trash, copy and move; too complex for the benefit.
- **Disk usage:** needs the same recursion as search; not essential.
- **Colored output:** cosmetic; decided to leave out.

## Limits

Copy is for regular files only; folders cannot be copied or moved across file systems;
the file list is not sorted; search is case-sensitive; paths are limited to 4095 characters.
