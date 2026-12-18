/*
 * classify.c - decide category, size group, age group and
 *              permission profile for a file.
 */
#include <string.h>
#include <strings.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "organizer.h"

#define MB (1024L * 1024L)
#define DAY (24L * 60L * 60L)

/* Extension tables. The last entry of every list is NULL. */
static const char *doc_ext[]     = { "txt", "pdf", "doc", "docx", "odt", "rtf", "md",
                                     "xls", "xlsx", "ods", "csv", "ppt", "pptx", "odp", NULL };
static const char *image_ext[]   = { "jpg", "jpeg", "png", "gif", "bmp", "svg", "webp",
                                     "tiff", "ico", NULL };
static const char *audio_ext[]   = { "mp3", "wav", "ogg", "flac", "aac", "m4a", NULL };
static const char *video_ext[]   = { "mp4", "mkv", "avi", "mov", "wmv", "webm", NULL };
static const char *archive_ext[] = { "zip", "tar", "gz", "bz2", "xz", "7z", "rar", "tgz", NULL };
static const char *script_ext[]  = { "sh", "bash", "py", "pl", "rb", NULL };
static const char *code_ext[]    = { "c", "h", "cpp", "hpp", "java", "js", "html", "css",
                                     "json", "xml", NULL };
static const char *private_ext[] = { "pem", "key", "p12", "pfx", "gpg", "kdbx", NULL };
static const char *private_names[] = { "id_rsa", "id_dsa", "id_ecdsa", "id_ed25519", NULL };

static const char *cat_names[CAT_COUNT] = {
    "Documents", "Images", "Audio", "Video", "Archives",
    "Scripts", "Code", "Executables", "Private", "Others"
};

/* Is 'value' in the NULL-terminated list? (case-insensitive) */
static int in_list(const char *value, const char **list)
{
    for (int i = 0; list[i] != NULL; i++)
        if (strcasecmp(value, list[i]) == 0)
            return 1;
    return 0;
}

/* Return the extension after the last dot, or "" if there is none. */
static const char *extension_of(const char *name)
{
    const char *dot = strrchr(name, '.');
    if (dot == NULL || dot == name)
        return "";
    return dot + 1;
}

/*
 * Look at the first bytes of a file with open()/read():
 * returns 1 for an ELF binary, 2 for a "#!" script, 0 otherwise.
 */
static int magic_type(const char *path)
{
    unsigned char buf[4] = {0};
    int fd = open(path, O_RDONLY);
    if (fd == -1)
        return 0;
    ssize_t n = read(fd, buf, 4);
    close(fd);
    if (n == 4 && buf[0] == 0x7f && buf[1] == 'E' && buf[2] == 'L' && buf[3] == 'F')
        return 1;
    if (n >= 2 && buf[0] == '#' && buf[1] == '!')
        return 2;
    return 0;
}

Category classify_file(const char *path, const char *name, mode_t mode)
{
    const char *ext = extension_of(name);

    if (in_list(name, private_names) || in_list(ext, private_ext)) return CAT_PRIVATE;
    if (in_list(ext, doc_ext))     return CAT_DOCUMENTS;
    if (in_list(ext, image_ext))   return CAT_IMAGES;
    if (in_list(ext, audio_ext))   return CAT_AUDIO;
    if (in_list(ext, video_ext))   return CAT_VIDEO;
    if (in_list(ext, archive_ext)) return CAT_ARCHIVES;
    if (in_list(ext, script_ext))  return CAT_SCRIPTS;
    if (in_list(ext, code_ext))    return CAT_CODE;

    /* Unknown extension: check the file contents */
    int magic = magic_type(path);
    if (magic == 1) return CAT_EXECUTABLES;
    if (magic == 2) return CAT_SCRIPTS;
    if (ext[0] == '\0' && (mode & S_IXUSR)) return CAT_EXECUTABLES;
    return CAT_OTHERS;
}

SizeClass size_class_of(off_t size)
{
    if (size < 1 * MB)   return SIZE_SMALL;
    if (size <= 100 * MB) return SIZE_MEDIUM;
    return SIZE_LARGE;
}

AgeClass age_class_of(time_t mtime, time_t now)
{
    time_t age = now - mtime;
    if (age < 7 * DAY)  return AGE_RECENT;
    if (age < 30 * DAY) return AGE_MONTH;
    return AGE_OLD;
}

const char *category_name(Category c) { return cat_names[c]; }

const char *size_class_name(SizeClass s)
{
    static const char *n[SIZE_COUNT] = { "Small (<1MB)", "Medium (1-100MB)", "Large (>100MB)" };
    return n[s];
}

const char *age_class_name(AgeClass a)
{
    static const char *n[AGE_COUNT] = { "Recent (<7 days)", "This month (7-30 days)", "Old (30+ days)" };
    return n[a];
}

/*
 * Permission profiles:
 *   scripts and executables -> 755 (rwxr-xr-x)
 *   private keys            -> 600 (rw-------)
 *   everything else         -> 644 (rw-r--r--)
 */
mode_t profile_mode(Category c)
{
    switch (c) {
    case CAT_SCRIPTS:
    case CAT_EXECUTABLES:
        return 0755;
    case CAT_PRIVATE:
        return 0600;
    default:
        return 0644;
    }
}
