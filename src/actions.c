/*
 * actions.c - work out and carry out the moves and chmods.
 *
 * plan_actions()  decides the new path and permissions of every file
 *                 (used for both dry run and real run).
 * apply_actions() really does it: mkdir(), link()+unlink() to move,
 *                 chmod() to set the permission profile.
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/stat.h>
#include "organizer.h"

/* Is 'path' already the destination of an earlier file in the plan? */
static int taken_by_plan(const ScanResult *res, int upto, const char *path)
{
    for (int i = 0; i < upto; i++)
        if (res->files[i].moved && strcmp(res->files[i].new_path, path) == 0)
            return 1;
    return 0;
}

/*
 * Build "<root>/<Category>/<name>". If that name is already used,
 * try name_1.ext, name_2.ext ... so no file is ever overwritten.
 */
static void make_destination(const ScanResult *res, int idx, const char *root)
{
    const FileInfo *f = &res->files[idx];
    char *out = res->files[idx].new_path;
    const char *folder = category_name(f->cat);

    snprintf(out, MAX_PATH, "%s/%s/%s", root, folder, f->name);
    if (strcmp(out, f->path) == 0)
        return;                                  /* already in place */

    /* split name into base and extension */
    char base[MAX_NAME], ext[MAX_NAME] = "";
    snprintf(base, sizeof(base), "%s", f->name);
    char *dot = strrchr(base, '.');
    if (dot != NULL && dot != base) {
        snprintf(ext, sizeof(ext), "%s", dot);
        *dot = '\0';
    }

    int n = 1;
    while (access(out, F_OK) == 0 || taken_by_plan(res, idx, out)) {
        snprintf(out, MAX_PATH, "%s/%s/%s_%d%s", root, folder, base, n, ext);
        n++;
    }
}

void plan_actions(ScanResult *res, const char *root)
{
    for (int i = 0; i < res->nfiles; i++) {
        FileInfo *f = &res->files[i];
        make_destination(res, i, root);
        f->moved = (strcmp(f->new_path, f->path) != 0);
        f->chmodded = (f->old_mode != f->new_mode);
    }
}

/* Move a file. The lab way is link() then unlink(); if the file
 * system does not support hard links (EPERM/ENOTSUP, e.g. a VirtualBox
 * shared folder), fall back to rename(). Neither link() nor rename() can
 * cross file systems, but every move stays inside the target folder. */
static int move_file(const char *from, const char *to)
{
    if (link(from, to) == 0) {
        if (unlink(from) == -1) {
            perror(from);
            return -1;
        }
        return 0;
    }
    if (errno == EPERM || errno == ENOTSUP)
        return rename(from, to);
    return -1;
}

void apply_actions(ScanResult *res, const char *root)
{
    char folder[MAX_PATH];
    char before[11], after[11];

    for (int i = 0; i < res->nfiles; i++) {
        FileInfo *f = &res->files[i];

        if (f->moved) {
            /* create the category folder the first time it is needed */
            snprintf(folder, sizeof(folder), "%s/%s", root, category_name(f->cat));
            if (access(folder, F_OK) == -1) {
                if (mkdir(folder, 0755) == -1) {
                    perror(folder);
                    f->error = 1;
                    res->errors++;
                    continue;
                }
                log_msg("MKDIR  %s", folder);
            }
            if (move_file(f->path, f->new_path) == -1) {
                perror(f->path);
                log_msg("ERROR  could not move %s", f->path);
                f->error = 1;
                res->errors++;
                continue;
            }
            log_msg("MOVE   %s -> %s", f->path, f->new_path);
        }

        if (f->chmodded) {
            if (chmod(f->new_path, f->new_mode) == -1) {
                perror(f->new_path);
                log_msg("ERROR  could not chmod %s", f->new_path);
                f->error = 1;
                res->errors++;
                continue;
            }
            mode_to_string(f->old_mode, before);
            mode_to_string(f->new_mode, after);
            log_msg("CHMOD  %s  %04o (%s) -> %04o (%s)", f->new_path,
                    (unsigned)f->old_mode, before, (unsigned)f->new_mode, after);
        }
    }
}
