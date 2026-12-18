/*
 * report.c - terminal output, log file, CSV and security report.
 *
 * The log file is written with the low-level system calls
 * open(), write() and close().
 */
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/stat.h>
#include "organizer.h"

static int log_fd = -1;

/* ANSI colours, only used when printing to a real terminal */
static const char *RED = "", *YEL = "", *GRN = "", *BLD = "", *RST = "";

static void setup_colors(void)
{
    if (isatty(STDOUT_FILENO)) {
        RED = "\033[31m"; YEL = "\033[33m"; GRN = "\033[32m";
        BLD = "\033[1m";  RST = "\033[0m";
    }
}

/* Current time as "YYYY-MM-DD HH:MM:SS" */
static void timestamp(char *buf, size_t len)
{
    time_t now = time(NULL);
    strftime(buf, len, "%Y-%m-%d %H:%M:%S", localtime(&now));
}

int log_open(const char *log_path)
{
    log_fd = open(log_path, O_WRONLY | O_CREAT | O_APPEND, 0644);
    if (log_fd == -1) {
        perror(log_path);
        return -1;
    }
    return 0;
}

/* Write one timestamped line to the log file (printf-style). */
void log_msg(const char *fmt, ...)
{
    char line[MAX_PATH * 3];
    char ts[32];
    va_list ap;

    if (log_fd == -1)
        return;
    timestamp(ts, sizeof(ts));
    int n = snprintf(line, sizeof(line), "[%s] ", ts);
    va_start(ap, fmt);
    n += vsnprintf(line + n, sizeof(line) - n - 1, fmt, ap);
    va_end(ap);
    if (n > (int)sizeof(line) - 2)
        n = sizeof(line) - 2;
    line[n++] = '\n';
    if (write(log_fd, line, n) != n)
        perror("write log");
}

void log_close(void)
{
    if (log_fd != -1)
        close(log_fd);
    log_fd = -1;
}

/* 0754 -> "rwxr-xr--" (also shows setuid/setgid/sticky bits) */
void mode_to_string(mode_t mode, char out[11])
{
    const char *rwx = "rwxrwxrwx";
    for (int i = 0; i < 9; i++)
        out[i] = (mode & (1 << (8 - i))) ? rwx[i] : '-';
    if (mode & S_ISUID) out[2] = (out[2] == 'x') ? 's' : 'S';
    if (mode & S_ISGID) out[5] = (out[5] == 'x') ? 's' : 'S';
    if (mode & S_ISVTX) out[8] = (out[8] == 'x') ? 't' : 'T';
    out[9] = '\0';
}

/* Show a path relative to the scanned folder to keep lines short */
static const char *short_path(const char *path, const char *root)
{
    size_t n = strlen(root);
    if (strncmp(path, root, n) == 0 && path[n] == '/')
        return path + n + 1;
    return path;
}

void print_summary(const ScanResult *res, const char *root, int apply)
{
    int cat_count[CAT_COUNT] = {0}, size_count[SIZE_COUNT] = {0}, age_count[AGE_COUNT] = {0};
    int moves = 0, chmods = 0;
    char before[11], after[11];

    setup_colors();

    printf("\n%s%-12s %-9s %-11s %-12s %-6s %-6s %s%s\n", BLD,
           "CATEGORY", "SIZE", "AGE", "PERMISSION", "", "", "FILE", RST);
    printf("-------------------------------------------------------------------------------\n");
    for (int i = 0; i < res->nfiles; i++) {
        const FileInfo *f = &res->files[i];
        cat_count[f->cat]++;
        size_count[f->size_class]++;
        age_count[f->age_class]++;
        moves += f->moved;
        chmods += f->chmodded;

        mode_to_string(f->old_mode, before);
        mode_to_string(f->new_mode, after);
        const char *sz[] = { "small", "medium", "large" };
        const char *ag[] = { "recent", "this-month", "old" };
        printf("%-12s %-9s %-11s %s%04o -> %04o%s  %s%s\n",
               category_name(f->cat), sz[f->size_class], ag[f->age_class],
               f->chmodded ? YEL : "", (unsigned)f->old_mode, (unsigned)f->new_mode,
               f->chmodded ? RST : "",
               short_path(f->path, root),
               f->world_writable ? "   [WORLD-WRITABLE]" : "");
        if (f->moved)
            printf("%-12s %-9s %-11s %-12s  -> %s\n", "", "", "", "",
                   short_path(f->new_path, root));
    }

    printf("\n%sFiles by category%s\n", BLD, RST);
    for (int c = 0; c < CAT_COUNT; c++)
        if (cat_count[c] > 0)
            printf("  %-14s %5d   (profile %04o)\n", category_name(c), cat_count[c],
                   (unsigned)profile_mode(c));

    printf("%sFiles by size%s\n", BLD, RST);
    for (int s = 0; s < SIZE_COUNT; s++)
        printf("  %-24s %5d\n", size_class_name(s), size_count[s]);

    printf("%sFiles by age%s\n", BLD, RST);
    for (int a = 0; a < AGE_COUNT; a++)
        printf("  %-24s %5d\n", age_class_name(a), age_count[a]);

    printf("\n%sTotal files:%s %d   %s%s:%s %d   %s%s:%s %d   Skipped: %d   Errors: %d\n",
           BLD, RST, res->nfiles,
           BLD, apply ? "Moved" : "To move", RST, moves,
           BLD, apply ? "Permissions fixed" : "Permissions to fix", RST, chmods,
           res->skipped, res->errors);
    if (!apply)
        printf("%sDRY RUN: nothing was changed. Run again with --apply to organize.%s\n",
               GRN, RST);
}

void print_security_report(const ScanResult *res)
{
    int flagged = 0;
    char m[11];

    setup_colors();
    printf("\n%s========== SECURITY AUDIT: WORLD-WRITABLE ITEMS ==========%s\n", BLD, RST);
    for (int i = 0; i < res->nfiles; i++) {
        const FileInfo *f = &res->files[i];
        if (!f->world_writable)
            continue;
        flagged++;
        /* a script or program anyone can change is the worst case */
        int high = (f->cat == CAT_SCRIPTS || f->cat == CAT_EXECUTABLES || f->cat == CAT_PRIVATE);
        mode_to_string(f->old_mode, m);
        printf("%s[%s]%s FILE %04o %s  %s\n", high ? RED : YEL, high ? "HIGH  " : "MEDIUM",
               RST, (unsigned)f->old_mode, m, f->path);
    }
    for (int i = 0; i < res->ndirs; i++) {
        const DirInfo *d = &res->dirs[i];
        flagged++;
        mode_to_string(d->mode, m);
        if (d->mode & S_ISVTX)
            printf("%s[LOW   ]%s DIR  %04o %s  %s (sticky bit set)\n", GRN, RST,
                   (unsigned)d->mode, m, d->path);
        else
            printf("%s[MEDIUM]%s DIR  %04o %s  %s\n", YEL, RST, (unsigned)d->mode, m, d->path);
    }
    if (flagged == 0)
        printf("%sNo world-writable files or folders found.%s\n", GRN, RST);
    else
        printf("%d world-writable item(s) found. Files get their safe profile with --apply;\n"
               "folders are only reported (fix them by hand with chmod o-w).\n", flagged);
}

/* Put a field in double quotes for CSV (handles commas in names) */
static void csv_field(FILE *fp, const char *s)
{
    fputc('"', fp);
    for (; *s; s++) {
        if (*s == '"')
            fputc('"', fp);
        fputc(*s, fp);
    }
    fputc('"', fp);
}

int write_csv(const ScanResult *res, const char *csv_path)
{
    FILE *fp = fopen(csv_path, "w");
    char tbuf[32];
    if (fp == NULL) {
        perror(csv_path);
        return -1;
    }
    fprintf(fp, "path,category,size_bytes,size_group,modified,age_group,"
                "old_mode,new_mode,world_writable,new_path,status\n");
    for (int i = 0; i < res->nfiles; i++) {
        const FileInfo *f = &res->files[i];
        strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M", localtime(&f->mtime));
        csv_field(fp, f->path);
        fprintf(fp, ",%s,%lld,%s,%s,%s,%04o,%04o,%s,", category_name(f->cat),
                (long long)f->size, size_class_name(f->size_class), tbuf,
                age_class_name(f->age_class), (unsigned)f->old_mode,
                (unsigned)f->new_mode, f->world_writable ? "yes" : "no");
        csv_field(fp, f->new_path);
        fprintf(fp, ",%s\n", f->error ? "error" : "ok");
    }
    fclose(fp);
    return 0;
}

int write_security_file(const ScanResult *res, const char *root, const char *path)
{
    FILE *fp = fopen(path, "w");
    char ts[32], m[11];
    int count = 0;
    if (fp == NULL) {
        perror(path);
        return -1;
    }
    timestamp(ts, sizeof(ts));
    fprintf(fp, "SECURITY REPORT - world-writable items\n");
    fprintf(fp, "Scanned folder : %s\nDate           : %s\n\n", root, ts);
    for (int i = 0; i < res->nfiles; i++) {
        const FileInfo *f = &res->files[i];
        if (!f->world_writable)
            continue;
        int high = (f->cat == CAT_SCRIPTS || f->cat == CAT_EXECUTABLES || f->cat == CAT_PRIVATE);
        mode_to_string(f->old_mode, m);
        fprintf(fp, "[%s] FILE %04o %s %s (%s, safe profile %04o)\n",
                high ? "HIGH  " : "MEDIUM", (unsigned)f->old_mode, m, f->path,
                category_name(f->cat), (unsigned)f->new_mode);
        count++;
    }
    for (int i = 0; i < res->ndirs; i++) {
        mode_to_string(res->dirs[i].mode, m);
        fprintf(fp, "[%s] DIR  %04o %s %s\n",
                (res->dirs[i].mode & S_ISVTX) ? "LOW   " : "MEDIUM",
                (unsigned)res->dirs[i].mode, m, res->dirs[i].path);
        count++;
    }
    fprintf(fp, "\nTotal world-writable items: %d\n", count);
    fclose(fp);
    return count;
}
