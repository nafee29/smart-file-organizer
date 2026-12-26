# Smart File Organizer with Permission Auditing

A command-line tool written in C for Kali Linux (any Debian/Ubuntu-based Linux works). It scans a directory tree, sorts
every file by **type, size and age**, moves files into category folders, applies the
correct **permission profile** to each file, and produces a **security report** of
world-writable files and folders.

## Features

- Walks the whole directory tree with `opendir()`, `readdir()` and `lstat()`.
- Sorts files into 10 categories by extension. Files without a known extension are
  checked by reading their first bytes with `open()`/`read()`: ELF binaries become
  *Executables* and files starting with `#!` become *Scripts*.
- Groups files by size (small < 1 MB, medium 1–100 MB, large > 100 MB) and by age
  (recent < 7 days, this month 7–30 days, old 30+ days).
- Applies permission profiles with `chmod()`:

  | Category | Profile |
  |----------|---------|
  | Scripts, Executables | `755` (rwxr-xr-x) |
  | Private (keys: `.pem`, `.key`, `id_rsa` ...) | `600` (rw-------) |
  | Documents, Images, Audio, Video, Archives, Code, Others | `644` (rw-r--r--) |

- Moves files into `Documents/`, `Images/`, `Scripts/` ... inside the scanned folder
  using `link()` + `unlink()`. A file is never overwritten: a second `notes.txt`
  becomes `notes_1.txt`.
- Security audit: flags world-writable files (HIGH for scripts, executables and keys,
  MEDIUM for others) and world-writable folders (LOW if the sticky bit is set).
- **Dry run by default.** Nothing changes until you add `--apply`.
- Saves a CSV report, a security report and a timestamped log file (written with
  `open()`/`write()`).
- Skips hidden files and symbolic links.

## Build

You only need `gcc` (already installed on Kali Linux):

```bash
gcc -Wall -o organizer src/*.c
```

If `gcc` is missing: `sudo apt install gcc`

Tested on Kali Linux 2026.2 (64-bit, VirtualBox) with gcc 15.2: all 48 test checks pass.
Screenshots from that run are in `docs/screenshots/`.

## Usage

```bash
./organizer <folder>              # dry run: show what would happen
./organizer --apply <folder>      # really move files and fix permissions
./organizer -r myreports <folder> # save reports somewhere else (default: ./reports)
./organizer --help
```

Example with the demo data:

```bash
bash tests/make_demo.sh      # creates a messy "demo" folder
./organizer demo             # look at the plan and the security report
./organizer --apply demo     # organize it
ls -lR demo                  # check the result
cat reports/organizer.log    # see every move and chmod
```

## Output files (in `reports/`)

| File | Contents |
|------|----------|
| `report_<date>_<time>.csv` | one row per file: category, size, age, old/new permission, new path |
| `security_<date>_<time>.txt` | all world-writable files and folders with risk level |
| `organizer.log` | timestamped log of every run, move and chmod |

## Tests

```bash
bash tests/run_tests.sh
```

Builds the program, creates sample files with wrong permissions, runs 12 test cases
(48 checks, including edge cases: missing folder, file instead of folder, duplicate
names, names with spaces and commas, hidden files, empty folder, running
twice) and prints PASS/FAIL for each.

## Project structure

```
src/organizer.h   shared types and function declarations
src/main.c        command line, overall flow
src/scan.c        recursive directory traversal (opendir/readdir/lstat)
src/classify.c    category, size and age rules, permission profiles
src/actions.c     moving files (link/unlink) and chmod
src/report.c      terminal output, log (open/write), CSV, security report
tests/run_tests.sh   automatic test cases
tests/make_demo.sh   creates demo data for the live demo
docs/             design document, project report, diagrams, output figures
```

## OS concepts used

File system traversal, inodes and file metadata (`stat`), file permission bits and
octal modes (Lab 3), low-level file I/O system calls (`open`, `read`, `write`,
`close`, `link`, `unlink`, `mkdir`, `chmod`, `access`), error handling with `perror`,
and shell scripting for testing (Labs 11–14).

## Contributors

| | Name | GitHub |
| --- | --- | --- |
| <img src="https://github.com/nafee29.png?size=80" width="40" alt=""> | Nafay Anjum | [@nafee29](https://github.com/nafee29) |
| <img src="https://github.com/sidra-16.png?size=80" width="40" alt=""> | Sidra Tul Muntaha | [@sidra-16](https://github.com/sidra-16) |
