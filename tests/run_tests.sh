#!/usr/bin/env bash
# NanoFile Manager - automated tests.
# Run from the project folder:   make test      (or: bash tests/run_tests.sh)
# Every test works in its own temporary folder, so your real files are never touched.
# Results are also written to tests/TEST_REPORT.md.

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BIN="${BIN:-$ROOT/nanofile}"
REPORT="$ROOT/tests/TEST_REPORT.md"

if [ ! -x "$BIN" ]; then
    echo "Program not found: $BIN   (run 'make' first)"
    exit 2
fi
BIN="$(cd "$(dirname "$BIN")" && pwd)/$(basename "$BIN")"   # absolute path (tests change folder)

PASS=0; FAIL=0; SKIP=0; ROWS=""

# nf: send each argument as one typed line into the program, show its output.
nf() { printf '%s\n' "$@" | "$BIN" 2>&1; }

# contains "text to search" "needle"
contains() { grep -qF -- "$2" <<<"$1"; }

# Folder on a different file system (for the "move across file systems" tests).
other_fs_dir() {
    [ -d /dev/shm ] || return 1
    [ "$(stat -c %d /dev/shm)" != "$(stat -c %d .)" ] || return 1
    mktemp -d /dev/shm/nanofile_test.XXXXXX 2>/dev/null
}

run_test() {   # id, what is tested, expected result, function
    local id="$1" what="$2" expected="$3" fn="$4" status rc
    W="$(mktemp -d)"
    mkdir "$W/work"
    export NANOFILE_HOME="$W/data"
    cd "$W/work" || exit 2
    "$fn"
    rc=$?
    cd "$ROOT" || exit 2
    chmod -R u+rwx "$W" 2>/dev/null
    rm -rf "$W"
    case $rc in
        0)  status=PASS; PASS=$((PASS+1)) ;;
        77) status=SKIP; SKIP=$((SKIP+1)) ;;
        *)  status=FAIL; FAIL=$((FAIL+1)) ;;
    esac
    printf '%-4s %-5s %s\n' "$id" "$status" "$what"
    ROWS+="| $id | $what | $expected | $status |"$'\n'
}

# ---------------------------------------------------------------- menu / input
t01() { out=$(nf 0); rc=$?; [ $rc -eq 0 ] && contains "$out" "Goodbye"; }
t02() {
    long=$(printf 'x%.0s' $(seq 1 6000))
    out=$(nf "abc" "99" "" "-1" "3.5" "3abc" "$long" 0); rc=$?
    [ $rc -eq 0 ] && contains "$out" "Invalid choice" && contains "$out" "Input too long" \
        && contains "$out" "Goodbye"
}
t03() { out=$(printf '7\n' | "$BIN" 2>&1); rc=$?; [ $rc -eq 0 ] && contains "$out" "Input ended"; }

# ---------------------------------------------------------------- create / list / cd
t04() { nf 3 new.txt 0 >/dev/null; [ -f new.txt ]; }
t05() { echo hi > a.txt; out=$(nf 3 a.txt 0); contains "$out" "File exists" && [ "$(cat a.txt)" = hi ]; }
t06() { nf 4 docs 0 >/dev/null; [ -d docs ] && out=$(nf 2 "" 0) && contains "$out" "docs"; }
t07() { mkdir sub; echo x > sub/in.txt; out=$(nf 1 sub 2 "" 0); contains "$out" "in.txt"; }
t08() { out=$(nf 1 nothere 0); contains "$out" "No such file"; }

# ---------------------------------------------------------------- copy
t09() { echo "hello world" > "my file.txt"; nf 7 "my file.txt" "my copy.txt" 0 >/dev/null; cmp -s "my file.txt" "my copy.txt"; }
t10() { echo data > a.txt; out=$(nf 7 a.txt a.txt 0); contains "$out" "same file" && [ "$(cat a.txt)" = data ]; }
t11() { out=$(nf 7 nothere.txt x.txt 0); contains "$out" "No such file" && [ ! -e x.txt ]; }
t12() {
    [ "$(id -u)" -eq 0 ] && return 77            # root ignores permissions
    echo s > secret.txt; chmod 000 secret.txt
    out=$(nf 7 secret.txt out.txt 0)
    contains "$out" "Permission denied" && [ ! -e out.txt ]
}
t13() { mkdir box; echo x > a.txt; nf 7 a.txt box 0 >/dev/null; [ -f box/a.txt ] && [ -f a.txt ]; }
t14() { echo 1 > a; echo 2 > b; out=$(nf 7 a b 0); contains "$out" "File exists" && [ "$(cat b)" = 2 ]; }
t15() {
    head -c 1000000 /dev/urandom > big.bin; : > empty
    nf 7 big.bin big2.bin 7 empty empty2 0 >/dev/null
    cmp -s big.bin big2.bin && [ -f empty2 ] && [ ! -s empty2 ]
}
t16() { echo x > s.sh; chmod 750 s.sh; nf 7 s.sh t.sh 0 >/dev/null; [ "$(stat -c %a t.sh)" = 750 ]; }
t17() { mkdir d; out=$(nf 7 d e 0); contains "$out" "Is a directory" && [ ! -e e ]; }

# ---------------------------------------------------------------- rename / move
t18() { echo x > old.txt; nf 5 old.txt new.txt 0 >/dev/null; [ -f new.txt ] && [ ! -e old.txt ]; }
t19() { echo 1 > a; echo 2 > b; out=$(nf 5 a b 0); contains "$out" "File exists" && [ "$(cat a)" = 1 ] && [ "$(cat b)" = 2 ]; }
t20() { mkdir box; echo x > a.txt; nf 6 a.txt box 0 >/dev/null; [ -f box/a.txt ] && [ ! -e a.txt ]; }
t21() {
    d=$(other_fs_dir) || return 77
    echo content > a.txt
    out=$(nf 6 a.txt "$d/a.txt" 0)
    ok=1
    contains "$out" "across file systems" && [ "$(cat "$d/a.txt")" = content ] && [ ! -e a.txt ] && ok=0
    rm -rf "$d"; return $ok
}
t22() {
    d=$(other_fs_dir) || return 77
    mkdir -p fold; echo x > fold/f
    out=$(nf 6 fold "$d/fold" 0)
    ok=1
    contains "$out" "not supported" && [ -f fold/f ] && [ ! -e "$d/fold" ] && ok=0
    rm -rf "$d"; return $ok
}

# ---------------------------------------------------------------- trash
t23() {
    echo keep > a.txt
    nf 10 a.txt y 0 >/dev/null
    [ ! -e a.txt ] || return 1
    out=$(nf 11 0); contains "$out" "a.txt" || return 1
    nf 12 1 0 >/dev/null
    [ "$(cat a.txt)" = keep ]
}
t24() { echo x > a.txt; nf 10 a.txt n 0 >/dev/null; [ -f a.txt ]; }
t25() {
    mkdir d; echo x > d/f.txt
    nf 10 d/f.txt y 0 >/dev/null; rmdir d
    out=$(nf 12 1 0)
    contains "$out" "no longer exists" && [ ! -e d/f.txt ] && out2=$(nf 11 0) && contains "$out2" "f.txt"
}
t26() {
    echo old > a.txt; nf 10 a.txt y 0 >/dev/null; echo new > a.txt
    out=$(nf 12 1 0)
    contains "$out" "File exists" && [ "$(cat a.txt)" = new ] && out2=$(nf 11 0) && contains "$out2" "a.txt"
}
t27() {
    mkdir -p proj/sub; echo a > proj/sub/f.txt
    nf 10 proj y 0 >/dev/null
    [ ! -e proj ] || return 1
    nf 12 1 0 >/dev/null
    [ "$(cat proj/sub/f.txt)" = a ]
}
t28() {
    echo x > a.txt; nf 10 a.txt y 0 >/dev/null
    nf 13 1 n 0 >/dev/null
    out=$(nf 11 0); contains "$out" "a.txt" || return 1
    nf 13 1 y 0 >/dev/null
    out=$(nf 11 0); contains "$out" "a.txt" && return 1
    [ -z "$(ls -A "$NANOFILE_HOME/trash/files")" ] && [ -z "$(ls -A "$NANOFILE_HOME/trash/info")" ]
}
t29() {
    mkdir -p p/q; echo 1 > p/q/f; nf 10 p y 0 >/dev/null
    nf 13 1 y 0 >/dev/null
    [ -z "$(ls -A "$NANOFILE_HOME/trash/files")" ] && [ -z "$(ls -A "$NANOFILE_HOME/trash/info")" ]
}
t30() {
    echo 1 > a; echo 2 > b
    nf 10 a y 0 >/dev/null; nf 10 b y 0 >/dev/null
    nf 12 2 12 1 0 >/dev/null
    [ "$(cat a)" = 1 ] && [ "$(cat b)" = 2 ]
}
t31() {
    for bad_id in abc 0 "../x" "1 2" 12345678901; do
        out=$(nf 12 "$bad_id" 0); contains "$out" "valid trash ID" || return 1
    done
    out=$(nf 12 77 0); contains "$out" "no item with this ID"
}
t32() {
    echo t > target.txt; ln -s target.txt lnk
    nf 10 lnk y 0 >/dev/null
    [ ! -L lnk ] && [ -f target.txt ] || return 1
    nf 12 1 0 >/dev/null
    [ -L lnk ] && [ "$(readlink lnk)" = target.txt ]
}
t33() {
    echo x > a.txt; nf 10 a.txt y 0 >/dev/null
    out=$(nf 11 0); contains "$out" "1 item(s) in the trash"
}

# ---------------------------------------------------------------- links
t34() {
    echo h > a.txt
    out=$(nf 14 a.txt b.txt 0)
    [ "$(stat -c %i a.txt)" = "$(stat -c %i b.txt)" ] && [ "$(stat -c %h a.txt)" = 2 ] && contains "$out" "share inode"
}
t35() { mkdir d; out=$(nf 14 d dl 0); contains "$out" "folders are not allowed" && [ ! -e dl ]; }
t36() {
    echo s > a.txt; out=$(nf 15 a.txt sl 0)
    [ -L sl ] && [ "$(cat sl)" = s ] && [ "$(stat -c %i sl)" != "$(stat -c %i a.txt)" ]
}
t37() { out=$(nf 15 nothing dl 0); [ -L dl ] && contains "$out" "does not exist"; }

# ---------------------------------------------------------------- backup / chmod / search
t38() {
    mkdir proj; echo z > proj/f.txt
    out=$(nf 16 proj 0); contains "$out" "Backup created" || return 1
    set -- "$NANOFILE_HOME"/backups/proj_*.tar.gz
    [ -f "$1" ] && tar -tzf "$1" | grep -q 'proj/f.txt'
}
t39() { out=$(nf 16 nothere 0); contains "$out" "No such file" && [ -z "$(ls -A "$NANOFILE_HOME/backups")" ]; }
t40() { echo x > a.txt; nf 17 a.txt 600 0 >/dev/null; [ "$(stat -c %a a.txt)" = 600 ]; }
t41() {
    echo x > a.txt; chmod 644 a.txt
    for m in 999 abc 12 77777; do
        out=$(nf 17 a.txt "$m" 0); contains "$out" "invalid value" || return 1
    done
    [ "$(stat -c %a a.txt)" = 644 ]
}
t42() {
    mkdir -p a/b; echo x > a/b/report.txt; echo y > other.txt
    out=$(nf 18 report "" 0)
    contains "$out" "a/b/report.txt" && ! contains "$out" "other.txt" && contains "$out" "1 match(es)"
}
t43() { echo y > other.txt; out=$(nf 18 zzz "" 0); contains "$out" "0 match(es)"; }

# ---------------------------------------------------------------- view / info
t44() { printf 'line1\nline2\n' > f.txt; out=$(nf 8 f.txt 0); contains "$out" "line1" && contains "$out" "line2"; }
t45() { mkdir d; out=$(nf 8 d 0); contains "$out" "Is a directory"; }
t46() {
    seq 1 100 > n.txt; out=$(nf 8 n.txt 0)
    contains "$out" "stopped after 50 lines" && grep -qx 50 <<<"$out" && ! grep -qx 51 <<<"$out"
}
t47() { echo hello > f.txt; out=$(nf 9 f.txt 0); contains "$out" "Inode" && contains "$out" "6 bytes"; }

# ---------------------------------------------------------------- safety and log
t48() {
    echo x > keep.txt
    for cmd in "10 . y" "10 / y" "10 .. y" "10 ./ y" "5 .. x" "6 / x" "17 . 777"; do
        out=$(nf $cmd 0); contains "$out" "refusing" || return 1
    done
    [ -f keep.txt ] && [ "$(stat -c %a .)" != 777 ]
}
t49() {
    echo x > a.txt
    nf 7 a.txt a.txt 0 >/dev/null; nf 7 a.txt b.txt 0 >/dev/null
    log="$NANOFILE_HOME/nanofile.log"
    grep -q "| copy | a.txt -> b.txt | OK" "$log" \
      && grep -q "| copy | a.txt -> a.txt | FAILED: source and destination are the same file" "$log" \
      && out=$(nf 19 0) && contains "$out" "copy"
}
t50() { out=$(nf 19 0); contains "$out" "log is empty"; }


# ---------------------------------------------------------------- more edge cases
t51() {
    d=$(other_fs_dir) || return 77
    export NANOFILE_HOME="$d/data"               # trash on another file system
    echo c > a.txt
    nf 10 a.txt y 0 >/dev/null
    [ ! -e a.txt ] || { rm -rf "$d"; return 1; }
    nf 12 1 0 >/dev/null
    ok=1; [ "$(cat a.txt)" = c ] && [ -z "$(ls -A "$d/data/trash/files")" ] && ok=0
    rm -rf "$d"; return $ok
}
t52() {
    mkdir $'nl\ndir'; cd $'nl\ndir' || return 1  # folder name with a line break inside
    echo x > f
    out=$(nf 10 f y 0)
    contains "$out" "line break" && [ -f f ]
}
t53() {
    [ "$(id -u)" -eq 0 ] && return 77
    mkdir secret; echo x > secret/hidden_xyz; mkdir pub; echo y > pub/hidden_abc
    chmod 000 secret
    out=$(nf 2 secret 0); contains "$out" "Permission denied" || return 1
    out=$(nf 18 hidden "" 0)
    contains "$out" "cannot read folder" && contains "$out" "hidden_abc"
}
t54() {
    [ "$(id -u)" -eq 0 ] && return 77
    mkdir ro; echo x > ro/f; nf 10 ro/f y 0 >/dev/null; chmod 555 ro
    out=$(nf 12 1 0); chmod 755 ro
    contains "$out" "Permission denied" && [ ! -e ro/f ] && out2=$(nf 11 0) && contains "$out2" "f"
}
t55() {
    [ "$(id -u)" -eq 0 ] && return 77
    mkdir ro; echo x > ro/f; chmod 555 ro
    out=$(nf 10 ro/f y 11 0); chmod 755 ro
    contains "$out" "Permission denied" && [ -f ro/f ] && contains "$out" "trash is empty"
}
t56() {
    mkdir -- "-dir"; echo z > "-dir/f"; echo q > ./-opt.txt
    nf 16 ./-dir 16 ./-opt.txt 0 >/dev/null
    set -- "$NANOFILE_HOME"/backups/*.tar.gz
    [ "$#" -eq 2 ] && for f in "$@"; do tar -tzf "$f" >/dev/null || return 1; done
}

# ---------------------------------------------------------------- run everything
echo "NanoFile Manager tests (program: $BIN)"
echo
run_test T01 "Menu exits cleanly with option 0" "Prints Goodbye, exit code 0" t01
run_test T02 "Bad menu input never crashes (letters, empty, negative, 3abc, 6000 characters)" "Invalid choice / Input too long, program keeps running" t02
run_test T03 "End of input (Ctrl+D) in the middle of a question" "Program ends cleanly" t03
run_test T04 "Create a file" "File exists afterwards" t04
run_test T05 "Create a file that already exists" "Error: File exists, old content untouched" t05
run_test T06 "Create a folder and list the current folder" "Folder appears in the list" t06
run_test T07 "Change folder, then list" "Files of the new folder are shown" t07
run_test T08 "Change to a folder that does not exist" "Error: No such file or directory" t08
run_test T09 "Copy a file whose name contains spaces" "Copy has identical content" t09
run_test T10 "Copy a file onto itself" "Error: same file, original content intact" t10
run_test T11 "Copy a nonexistent file" "Error: No such file or directory, nothing created" t11
run_test T12 "Copy a file without read permission (non-root)" "Error: Permission denied, nothing created" t12
run_test T13 "Copy a file into an existing folder" "Copy is inside the folder, original stays" t13
run_test T14 "Copy onto an existing file" "Error: File exists, existing file unchanged" t14
run_test T15 "Copy a 1 MB binary file and an empty file" "Byte-for-byte identical copies" t15
run_test T16 "Copy keeps the permission bits" "Copy of a 750 file is also 750" t16
run_test T17 "Copy a folder" "Error: Is a directory" t17
run_test T18 "Rename a file" "New name exists, old name is gone" t18
run_test T19 "Rename onto an existing name" "Error: File exists, both files unchanged" t19
run_test T20 "Move a file into a folder" "File is in the folder, no longer in the old place" t20
run_test T21 "Move a file to another file system (EXDEV fallback)" "Copied then removed, content identical" t21
run_test T22 "Move a folder to another file system" "Error: not supported, folder untouched" t22
run_test T23 "Delete to trash, list trash, restore" "File disappears, is listed, comes back with same content" t23
run_test T24 "Answer 'n' when asked to delete" "File stays" t24
run_test T25 "Restore when the original folder was removed" "Error: original folder no longer exists, item stays in trash" t25
run_test T26 "Restore when the name is already used" "Error: File exists, new file untouched, item stays in trash" t26
run_test T27 "Trash a non-empty folder and restore it" "Whole folder tree comes back" t27
run_test T28 "Delete from trash for good (answer n, then y)" "n keeps it, y removes data and record" t28
run_test T29 "Delete a folder tree from trash for good" "Trash is completely empty afterwards" t29
run_test T30 "Trash two files, restore them by ID" "Each file comes back with its own content" t30
run_test T31 "Invalid trash IDs (abc, 0, ../x, '1 2', too long, unknown)" "Rejected with a clear message" t31
run_test T32 "Trash and restore a symbolic link" "The link moves, its target is untouched, link restored" t32
run_test T33 "Trash list counts items" "Shows '1 item(s) in the trash'" t33
run_test T34 "Hard link shares the inode" "Same inode, link count 2" t34
run_test T35 "Hard link to a folder" "Error: not allowed, nothing created" t35
run_test T36 "Symbolic link has its own inode" "Different inode, content readable through the link" t36
run_test T37 "Symbolic link to a missing target" "Link created, 'broken' note shown" t37
run_test T38 "Backup a folder with tar (fork/exec/wait)" "tar.gz exists and contains the folder files" t38
run_test T39 "Backup of a nonexistent path" "Error: No such file or directory, no archive" t39
run_test T40 "Change permissions to 600" "stat shows 600" t40
run_test T41 "Invalid permission values (999, abc, 12, 77777)" "Rejected, permissions unchanged" t41
run_test T42 "Search by name in sub-folders" "Finds the nested file, not the other one" t42
run_test T43 "Search with no match" "0 match(es) found" t43
run_test T44 "View a text file" "Both lines are shown" t44
run_test T45 "View a folder" "Error: Is a directory" t45
run_test T46 "View a 100-line file" "Stops after 50 lines with a notice" t46
run_test T47 "File information" "Shows inode and size (6 bytes)" t47
run_test T48 "Dangerous paths (., .., /, ./) for trash, rename, move, chmod" "All refused, nothing changed" t48
run_test T49 "Operation log records successes and failures" "OK and FAILED lines with timestamps" t49
run_test T50 "View log before anything was done" "Says the log is empty" t50
run_test T51 "Trash and restore when the trash is on another file system" "File goes to trash and comes back (copy fallback), content identical" t51
run_test T52 "Trash while the current folder name contains a line break" "Error: name contains a line break, file untouched" t52
run_test T53 "List and search with an unreadable folder (non-root)" "Permission denied shown, search keeps going" t53
run_test T54 "Restore into a read-only folder (non-root)" "Error: Permission denied, item stays in trash" t54
run_test T55 "Delete a file from a read-only folder (non-root)" "Error: Permission denied, file stays, trash stays empty" t55
run_test T56 "Backup names that start with '-'" "Valid tar.gz archives are created" t56

TOTAL=$((PASS+FAIL+SKIP))
echo
echo "Passed: $PASS   Failed: $FAIL   Skipped: $SKIP   (total $TOTAL)"

{
    echo "# NanoFile Manager - Test Report"
    echo
    echo "Generated by \`tests/run_tests.sh\` on $(date '+%Y-%m-%d %H:%M:%S')."
    echo "System: $(uname -sr), user id $(id -u). Program tested: \`$(basename "$BIN")\`."
    echo
    echo "**Result: $PASS passed, $FAIL failed, $SKIP skipped (of $TOTAL).**"
    echo "SKIP means the test cannot run in this environment (for example the permission test when running as root)."
    echo
    echo "| ID | What is tested | Expected result | Result |"
    echo "|----|----------------|-----------------|--------|"
    printf '%s' "$ROWS"
} > "$REPORT"

[ "$FAIL" -eq 0 ]
