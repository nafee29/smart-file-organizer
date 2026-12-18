#!/bin/bash
# run_tests.sh - automatic test cases for the Smart File Organizer
#
# Run from the project folder:   bash tests/run_tests.sh
# It builds the program, creates a test folder full of sample files,
# runs the organizer and checks the results. Every test prints PASS or FAIL.

PROG=./organizer
BOX=tests/sandbox          # sample files are created here
REP=tests/sandbox_reports  # reports of the test runs go here
pass=0
fail=0

# ---------- helper functions ----------
check() {                  # check "description" <command...>
    desc=$1
    shift
    if "$@" > /dev/null 2>&1; then
        echo "  PASS  $desc"
        pass=$((pass + 1))
    else
        echo "  FAIL  $desc"
        fail=$((fail + 1))
    fi
}

has_perm() {               # has_perm <file> <rwx-string>, e.g. -rw-r--r--
    ls -l "$1" | grep -q "^$2"
}

out_has() {                # out_has <text>  (searches the last program output)
    grep -q -- "$1" tests/last_output.txt
}

make_sandbox() {           # build a fresh folder of sample files
    rm -rf "$BOX" "$REP"
    mkdir -p "$BOX/work/sub" "$BOX/music" "$BOX/shared" "$BOX/public"
    echo "hello"            > "$BOX/notes.txt"
    echo "second notes"     > "$BOX/work/notes.txt"
    echo "report"           > "$BOX/work/report.pdf"
    echo "img"              > "$BOX/photo.JPG"
    echo "song"             > "$BOX/music/song.mp3"
    echo "zip"              > "$BOX/backup.zip"
    echo "int main(){}"     > "$BOX/work/sub/main.c"
    echo "echo hi"          > "$BOX/deploy.sh"
    echo "#!/bin/bash"      > "$BOX/runme"
    echo "secret"           > "$BOX/server.key"
    echo "data"             > "$BOX/unknown.xyz"
    echo "comma"            > "$BOX/my file, v2.txt"
    echo "hidden"           > "$BOX/.hidden.txt"
    cp /bin/ls "$BOX/tool"
    ln -s notes.txt "$BOX/link_to_notes"
    head -c 2000000 /dev/zero > "$BOX/big.iso"     # about 2 MB -> medium
    touch -d "40 days ago" "$BOX/work/report.pdf"  # old file
    touch -d "10 days ago" "$BOX/photo.JPG"        # this month
    # wrong permissions on purpose
    chmod 777 "$BOX/deploy.sh"        # world-writable script  -> HIGH
    chmod 666 "$BOX/notes.txt"        # world-writable document -> MEDIUM
    chmod 600 "$BOX/runme"
    chmod 644 "$BOX/server.key"
    chmod 777 "$BOX/shared"           # world-writable folder
    chmod 1777 "$BOX/public"          # world-writable with sticky bit
}

run() {                    # run the organizer and save its output
    $PROG -r "$REP" "$@" > tests/last_output.txt 2>&1
    echo $? > tests/last_status.txt
}

status_is() { grep -q "^$1\$" tests/last_status.txt; }
no_ww_files() { ! grep -q "\] FILE" tests/last_output.txt; }

# ---------- build ----------
echo "Building..."
gcc -Wall -o organizer src/*.c || { echo "Build failed"; exit 1; }

echo
echo "TC01  Help and wrong usage"
run
check "no folder given -> exit code 1 and usage text" status_is 1
check "usage text is shown" out_has "Usage:"
run --bogus "$BOX"
check "unknown option is rejected" out_has "unknown option"

echo "TC02  Folder does not exist (edge case)"
run /no/such/folder
check "exit code 1" status_is 1
check "error message printed" out_has "No such file or directory"

echo "TC03  Target is a file, not a folder (edge case)"
make_sandbox
run "$BOX/notes.txt"
check "rejected with message" out_has "is not a directory"

echo "TC04  Dry run changes nothing"
make_sandbox
run "$BOX"
check "exit code 0" status_is 0
check "says DRY RUN" out_has "DRY RUN"
check "notes.txt still in place" test -f "$BOX/notes.txt"
check "no Documents folder created" test ! -d "$BOX/Documents"
check "deploy.sh still 777" has_perm "$BOX/deploy.sh" "-rwxrwxrwx"
check "CSV report written" ls "$REP"/report_*.csv

echo "TC05  Categorize by type, size and age"
check "photo.JPG -> Images (upper-case extension)" out_has "Images .*photo.JPG"
check "song.mp3 -> Audio" out_has "Audio .*song.mp3"
check "main.c -> Code" out_has "Code .*main.c"
check "server.key -> Private" out_has "Private .*server.key"
check "unknown.xyz -> Others" out_has "Others .*unknown.xyz"
check "runme (#! line, no extension) -> Scripts" out_has "Scripts .*runme"
check "tool (ELF binary) -> Executables" out_has "Executables .*tool"
check "big.iso (2 MB) is medium" out_has "medium .*big.iso"
check "report.pdf (40 days) is old" out_has "old .*report.pdf"
check "photo.JPG (10 days) is this-month" out_has "this-month .*photo.JPG"

echo "TC06  Security audit flags world-writable items"
check "deploy.sh flagged HIGH" out_has "HIGH.*deploy.sh"
check "notes.txt flagged MEDIUM" out_has "MEDIUM.*notes.txt"
check "shared/ folder flagged" out_has "DIR  0777.*shared"
check "public/ folder flagged LOW (sticky bit)" out_has "LOW.*public"
check "security report file written" grep -q "deploy.sh" "$REP"/security_*.txt

echo "TC07  Apply: move files and set permission profiles"
run --apply "$BOX"
check "exit code 0" status_is 0
check "notes.txt moved to Documents" test -f "$BOX/Documents/notes.txt"
check "song.mp3 moved to Audio" test -f "$BOX/Audio/song.mp3"
check "tool moved to Executables" test -f "$BOX/Executables/tool"
check "original notes.txt is gone" test ! -f "$BOX/notes.txt"
check "document is 644" has_perm "$BOX/Documents/notes.txt" "-rw-r--r--"
check "script is 755 (was 777)" has_perm "$BOX/Scripts/deploy.sh" "-rwxr-xr-x"
check "script runme is 755 (was 600)" has_perm "$BOX/Scripts/runme" "-rwxr-xr-x"
check "private key is 600 (was 644)" has_perm "$BOX/Private/server.key" "-rw-------"
check "moves written to log" grep -q "MOVE" "$REP/organizer.log"
check "chmods written to log" grep -q "CHMOD" "$REP/organizer.log"

echo "TC08  Same file name in two folders is not overwritten (edge case)"
check "first notes.txt kept" test -f "$BOX/Documents/notes.txt"
check "second one renamed notes_1.txt" test -f "$BOX/Documents/notes_1.txt"

echo "TC09  Names with spaces and commas (edge case)"
check "file moved" test -f "$BOX/Documents/my file, v2.txt"
check "quoted correctly in CSV" grep -q '"[^"]*my file, v2.txt"' "$REP"/report_*.csv

echo "TC10  Hidden files and symbolic links are skipped (edge case)"
check "hidden file not moved" test -f "$BOX/.hidden.txt"
check "symlink not moved" test -L "$BOX/link_to_notes"

echo "TC11  Running --apply again changes nothing"
run --apply "$BOX"
check "0 files to move" out_has "Moved: 0"
check "0 permissions to fix" out_has "Permissions fixed: 0"
check "no world-writable files left" no_ww_files

echo "TC12  Empty folder (edge case)"
rm -rf tests/empty_box
mkdir tests/empty_box
run tests/empty_box
check "exit code 0" status_is 0
check "Total files: 0" out_has "Total files: 0"
rm -rf tests/empty_box

# clean up
rm -rf "$BOX" "$REP"
rm -f tests/last_output.txt tests/last_status.txt

echo
echo "RESULT: $pass passed, $fail failed"
if [ $fail -eq 0 ]; then
    exit 0
else
    exit 1
fi
