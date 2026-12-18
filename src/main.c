/*
 * main.c - command line handling and the overall flow.
 *
 * Smart File Organizer with Permission Auditing
 * CSC322 Operating Systems - Project #2
 * M. Nafay Anjum (FA24-BCS-078), Sidra Tul Muntaha (FA24-BCS-097), BCS-5B
 *
 * Flow: scan -> classify -> security audit -> plan -> (apply) -> report
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include "organizer.h"

static void usage(const char *prog)
{
    printf("Usage: %s [options] <directory>\n\n", prog);
    printf("Scans <directory> and all its sub-folders, sorts files by type, size\n");
    printf("and age, and audits permissions. By default it is a DRY RUN: it only\n");
    printf("shows what it would do.\n\n");
    printf("Options:\n");
    printf("  -a, --apply        really move files into category folders and chmod them\n");
    printf("  -r, --reports DIR  where to save the log, CSV and security report\n");
    printf("                     (default: ./reports)\n");
    printf("  -h, --help         show this help\n\n");
    printf("Permission profiles: Scripts/Executables 755, Private keys 600, others 644\n");
}

int main(int argc, char *argv[])
{
    int apply = 0;
    const char *reports_dir = "reports";
    char root[MAX_PATH] = "";

    /* ---- 1. read the command line ---- */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 || strcmp(argv[i], "--apply") == 0) {
            apply = 1;
        } else if (strcmp(argv[i], "-r") == 0 || strcmp(argv[i], "--reports") == 0) {
            if (i + 1 >= argc) {
                fprintf(stderr, "error: %s needs a folder name\n", argv[i]);
                return 1;
            }
            reports_dir = argv[++i];
        } else if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0) {
            usage(argv[0]);
            return 0;
        } else if (argv[i][0] == '-') {
            fprintf(stderr, "error: unknown option %s\n\n", argv[i]);
            usage(argv[0]);
            return 1;
        } else if (root[0] == '\0') {
            snprintf(root, sizeof(root), "%s", argv[i]);
        } else {
            fprintf(stderr, "error: only one directory can be given\n");
            return 1;
        }
    }
    if (root[0] == '\0') {
        usage(argv[0]);
        return 1;
    }

    /* remove trailing slashes: "docs///" -> "docs" */
    size_t len = strlen(root);
    while (len > 1 && root[len - 1] == '/')
        root[--len] = '\0';

    /* ---- 2. check the target folder ---- */
    struct stat st;
    if (stat(root, &st) == -1) {
        perror(root);
        return 1;
    }
    if (!S_ISDIR(st.st_mode)) {
        fprintf(stderr, "error: %s is not a directory\n", root);
        return 1;
    }
    if (apply && strcmp(root, "/") == 0) {
        fprintf(stderr, "error: refusing to organize the whole file system (/)\n");
        return 1;
    }

    /* ---- 3. prepare the reports folder and log ---- */
    if (access(reports_dir, F_OK) == -1 && mkdir(reports_dir, 0755) == -1) {
        perror(reports_dir);
        return 1;
    }
    struct stat rst;
    if (stat(reports_dir, &rst) == -1) {
        perror(reports_dir);
        return 1;
    }

    char log_path[MAX_PATH], csv_path[MAX_PATH], sec_path[MAX_PATH], stamp[32];
    time_t now = time(NULL);
    strftime(stamp, sizeof(stamp), "%Y%m%d_%H%M%S", localtime(&now));
    snprintf(log_path, sizeof(log_path), "%s/organizer.log", reports_dir);
    snprintf(csv_path, sizeof(csv_path), "%s/report_%s.csv", reports_dir, stamp);
    snprintf(sec_path, sizeof(sec_path), "%s/security_%s.txt", reports_dir, stamp);

    if (log_open(log_path) == -1)
        return 1;

    printf("==============================================================\n");
    printf(" Smart File Organizer with Permission Auditing\n");
    printf(" CSC322 Operating Systems | FA24-BCS-078/097\n");
    printf("==============================================================\n");
    printf("Target folder : %s\n", root);
    printf("Mode          : %s\n", apply ? "APPLY (files will be moved and chmod-ed)" : "DRY RUN");
    log_msg("START  %s on %s", apply ? "apply" : "dry-run", root);

    /* ---- 4. scan the tree ---- */
    ScanResult res;
    memset(&res, 0, sizeof(res));
    scan_tree(root, &res, rst.st_dev, rst.st_ino);
    log_msg("SCAN   %d files, %d world-writable folders, %d skipped",
            res.nfiles, res.ndirs, res.skipped);

    /* ---- 5. security audit (uses permissions BEFORE any change) ---- */
    print_security_report(&res);
    int flagged = write_security_file(&res, root, sec_path);
    for (int i = 0; i < res.nfiles; i++)
        if (res.files[i].world_writable)
            log_msg("AUDIT  world-writable file %s (%04o)", res.files[i].path,
                    (unsigned)res.files[i].old_mode);
    for (int i = 0; i < res.ndirs; i++)
        log_msg("AUDIT  world-writable folder %s (%04o)", res.dirs[i].path,
                (unsigned)res.dirs[i].mode);

    /* ---- 6. plan, and apply if asked ---- */
    plan_actions(&res, root);
    if (apply)
        apply_actions(&res, root);

    /* ---- 7. reports ---- */
    print_summary(&res, root, apply);
    write_csv(&res, csv_path);
    printf("\nReports saved:\n  %s\n  %s\n  %s\n", csv_path, sec_path, log_path);
    log_msg("END    files=%d flagged=%d errors=%d", res.nfiles, flagged, res.errors);

    log_close();
    int errors = res.errors;
    free_result(&res);
    return errors ? 2 : 0;
}
