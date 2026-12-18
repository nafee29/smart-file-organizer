/*
 * organizer.h - shared types and function declarations
 *
 * Smart File Organizer with Permission Auditing
 * CSC322 Operating Systems - Project #2
 * M. Nafay Anjum (FA24-BCS-078), Sidra Tul Muntaha (FA24-BCS-097), BCS-5B
 */
#ifndef ORGANIZER_H
#define ORGANIZER_H

#include <sys/types.h>
#include <time.h>

#define MAX_PATH 4096
#define MAX_NAME 256

/* File categories. Each category is also the name of the folder
 * the file is moved into when --apply is used. */
typedef enum {
    CAT_DOCUMENTS = 0,
    CAT_IMAGES,
    CAT_AUDIO,
    CAT_VIDEO,
    CAT_ARCHIVES,
    CAT_SCRIPTS,
    CAT_CODE,
    CAT_EXECUTABLES,
    CAT_PRIVATE,
    CAT_OTHERS,
    CAT_COUNT
} Category;

/* Size groups */
typedef enum { SIZE_SMALL = 0, SIZE_MEDIUM, SIZE_LARGE, SIZE_COUNT } SizeClass;

/* Age groups (based on last modification time) */
typedef enum { AGE_RECENT = 0, AGE_MONTH, AGE_OLD, AGE_COUNT } AgeClass;

/* Everything we know about one regular file */
typedef struct {
    char      path[MAX_PATH];   /* where the file is now              */
    char      name[MAX_NAME];   /* file name only                     */
    char      new_path[MAX_PATH]; /* where it will go / went          */
    Category  cat;
    SizeClass size_class;
    AgeClass  age_class;
    off_t     size;
    time_t    mtime;
    mode_t    old_mode;         /* permission bits before (07777)     */
    mode_t    new_mode;         /* permission bits from the profile   */
    int       world_writable;   /* 1 if others had write permission   */
    int       moved;            /* 1 if moved (or would move)         */
    int       chmodded;         /* 1 if chmod (or would chmod)        */
    int       error;            /* 1 if a system call failed          */
} FileInfo;

/* A world-writable directory found during the scan */
typedef struct {
    char   path[MAX_PATH];
    mode_t mode;
} DirInfo;

/* All results of one run */
typedef struct {
    FileInfo *files;
    int       nfiles;
    int       cap_files;
    DirInfo  *dirs;             /* world-writable directories only    */
    int       ndirs;
    int       cap_dirs;
    int       skipped;          /* hidden files, links, devices ...   */
    int       errors;
} ScanResult;

/* scan.c */
int  scan_tree(const char *dir, ScanResult *res, dev_t skip_dev, ino_t skip_ino);
void free_result(ScanResult *res);

/* classify.c */
Category    classify_file(const char *path, const char *name, mode_t mode);
SizeClass   size_class_of(off_t size);
AgeClass    age_class_of(time_t mtime, time_t now);
const char *category_name(Category c);
const char *size_class_name(SizeClass s);
const char *age_class_name(AgeClass a);
mode_t      profile_mode(Category c);

/* actions.c */
void plan_actions(ScanResult *res, const char *root);
void apply_actions(ScanResult *res, const char *root);

/* report.c */
int  log_open(const char *log_path);
void log_msg(const char *fmt, ...);
void log_close(void);
void mode_to_string(mode_t mode, char out[11]);
void print_summary(const ScanResult *res, const char *root, int apply);
void print_security_report(const ScanResult *res);
int  write_csv(const ScanResult *res, const char *csv_path);
int  write_security_file(const ScanResult *res, const char *root, const char *path);

#endif
