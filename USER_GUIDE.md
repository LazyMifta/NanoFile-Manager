# NanoFile Manager - User Guide

## Start

```
make
./nanofile
```

Type a number and press Enter. `0` exits. Wrong input just shows "Invalid choice".
Practise first on a copy of the examples: `cp -r examples /tmp/practice && cd /tmp/practice`.

## Menu

| # | Task | It asks for | Notes |
|---|------|-------------|-------|
| 1 | Change folder | folder | like `cd` |
| 2 | List files | folder (Enter = current) | type, permissions, size, time |
| 3 | Create file | name | fails if it exists |
| 4 | Create folder | name | |
| 5 | Rename | old name, new name | refuses if new name exists |
| 6 | Move | item, destination | destination may be an existing folder |
| 7 | Copy file | file, destination | files only; refuses to overwrite |
| 8 | View file content | file | first 50 lines |
| 9 | File information | name | inode, size, permissions, owner, times |
| 10 | Delete (to trash) | name, confirm `y` | can be restored |
| 11 | List trash | - | shows IDs |
| 12 | Restore from trash | ID | back to original path |
| 13 | Delete from trash for good | ID, confirm `y` | cannot be undone |
| 14 | Create hard link | existing file, new name | shows shared inode |
| 15 | Create symbolic link | target, link name | shows both inodes |
| 16 | Backup | file or folder | `.tar.gz` in `~/.nanofile/backups/` |
| 17 | Change permissions | name, octal mode (e.g. 644) | 3 or 4 octal digits |
| 18 | Search by name | part of name, folder | searches all sub-folders |
| 19 | View operation log | - | every action with time and result |

## Typical use: delete and restore

1. `10`, type the file name, `y` - the program prints the trash ID.
2. `11` - see the list of trashed items.
3. `12`, type the ID - the file returns to its original place.

## Common messages

- **File exists:** the name is already used; nothing was changed.
- **No such file or directory:** wrong name or path.
- **Permission denied:** you are not allowed to do this.
- **source and destination are the same file:** you tried to copy/move onto itself.
- **the original folder no longer exists:** restore needs that folder; create it, then restore again.
- **refusing to touch '.', '..' or the root folder:** safety rule.

## Where things are stored

`~/.nanofile/` holds the log, the trash and the backups.

## Running the tests

`make test` (as a normal user, not root). Results are written to `tests/TEST_REPORT.md`.
