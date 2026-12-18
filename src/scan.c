/*
 * scan.c - recursive directory traversal
 *
 * Walks a directory tree with opendir()/readdir() and collects
 * information about every regular file with lstat().
 * lstat() is used instead of stat() so that symbolic links are
 * not followed (following them could cause endless loops).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>
#include <time.h>
#include "organizer.h"

/* Add one file to the result list, growing the array if needed. */
static FileInfo *add_file(ScanResult *res)
{
    if (res->nfiles == res->cap_files) {
        int newcap = res->cap_files ? res->cap_files * 2 : 64;
        FileInfo *p = realloc(res->files, newcap * sizeof(FileInfo));
        if (p == NULL) {
            perror("realloc");
            return NULL;
        }
        res->files = p;
        res->cap_files = newcap;
    }
    memset(&res->files[res->nfiles], 0, sizeof(FileInfo));
    return &res->files[res->nfiles++];
}

/* Remember a world-writable directory for the security report. */
static void add_dir(ScanResult *res, const char *path, mode_t mode)
{
    if (res->ndirs == res->cap_dirs) {
        int newcap = res->cap_dirs ? res->cap_dirs * 2 : 16;
        DirInfo *p = realloc(res->dirs, newcap * sizeof(DirInfo));
        if (p == NULL) {
            perror("realloc");
            return;
        }
        res->dirs = p;
        res->cap_dirs = newcap;
    }
    snprintf(res->dirs[res->ndirs].path, MAX_PATH, "%s", path);
    res->dirs[res->ndirs].mode = mode & 07777;
    res->ndirs++;
}

/*
 * scan_tree - visit every entry under 'dir'.
 * skip_dev/skip_ino identify the reports folder, which is never scanned.
 * Returns 0 on success, -1 if 'dir' itself could not be opened.
 */
int scan_tree(const char *dir, ScanResult *res, dev_t skip_dev, ino_t skip_ino)
{
    DIR *dp = opendir(dir);
    struct dirent *entry;
    struct stat st;
    char path[MAX_PATH];
    time_t now = time(NULL);

    if (dp == NULL) {
        perror(dir);
        res->errors++;
        return -1;
    }

    while ((entry = readdir(dp)) != NULL) {
        /* skip "." and ".." and hidden files/folders */
        if (entry->d_name[0] == '.') {
            if (strcmp(entry->d_name, ".") != 0 && strcmp(entry->d_name, "..") != 0)
                res->skipped++;
            continue;
        }

        if (snprintf(path, sizeof(path), "%s/%s", dir, entry->d_name) >= (int)sizeof(path)) {
            fprintf(stderr, "path too long, skipped: %s/%s\n", dir, entry->d_name);
            res->skipped++;
            continue;
        }

        if (lstat(path, &st) == -1) {
            perror(path);
            res->errors++;
            continue;
        }

        if (S_ISDIR(st.st_mode)) {
            if (st.st_dev == skip_dev && st.st_ino == skip_ino)
                continue;                       /* our own reports folder */
            if (st.st_mode & S_IWOTH)
                add_dir(res, path, st.st_mode);  /* audit the folder too */
            scan_tree(path, res, skip_dev, skip_ino);  /* recurse */
        } else if (S_ISREG(st.st_mode)) {
            FileInfo *f = add_file(res);
            if (f == NULL)
                break;
            snprintf(f->path, MAX_PATH, "%s", path);
            snprintf(f->name, MAX_NAME, "%s", entry->d_name);
            f->size = st.st_size;
            f->mtime = st.st_mtime;
            f->old_mode = st.st_mode & 07777;
            f->world_writable = (st.st_mode & S_IWOTH) ? 1 : 0;
            f->cat = classify_file(path, entry->d_name, st.st_mode);
            f->size_class = size_class_of(st.st_size);
            f->age_class = age_class_of(st.st_mtime, now);
            f->new_mode = profile_mode(f->cat);
        } else {
            /* symbolic links, sockets, pipes, devices are left alone */
            res->skipped++;
        }
    }
    closedir(dp);
    return 0;
}

void free_result(ScanResult *res)
{
    free(res->files);
    free(res->dirs);
    memset(res, 0, sizeof(*res));
}
