// The platform on Linux, for tests.
#include "platform.h"

#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char problem[200];

const char *platform_problem(void)
{
    return problem;
}

static bool failed(const char *why)
{
    snprintf(problem, sizeof problem, "%s", why);
    return false;
}

static bool worked(bool ok)
{
    return ok || failed(strerror(errno));
}

const char *platform_settings_folder(void)
{
    return "";
}

bool platform_file_info(const char *path, FileInfo *info)
{
    struct stat st;
    memset(info, 0, sizeof *info);
    if (stat(path, &st) != 0)
        return errno == ENOENT || worked(false);
    info->exists = true;
    info->is_folder = S_ISDIR(st.st_mode);
    info->read_only = !(st.st_mode & S_IWUSR);
    info->size = st.st_size;
    info->changed[0] = st.st_mtim.tv_sec;
    info->changed[1] = st.st_mtim.tv_nsec;
    return true;
}

static bool finish_name(Buf *name)
{
    buf_string(name); // puts the zero after it
    return !name->failed || failed("Out of memory");
}

// Where the file's own name begins in a path.
static const char *last_part(const char *path)
{
    const char *slash = strrchr(path, '/');
    return slash ? slash + 1 : path;
}

bool platform_full_name(const char *path, Buf *name)
{
    char full[PATH_MAX], folder[PATH_MAX];
    if (realpath(path, full)) {
        buf_add_string(name, full);
        return finish_name(name);
    }
    snprintf(folder, sizeof folder, "%.*s", (int)(last_part(path) - path), path);
    if (!realpath(folder[0] ? folder : ".", full))
        return worked(false);
    buf_printf(name, "%s/%s", full, last_part(path));
    return finish_name(name);
}

bool platform_same_file(const char *a, const char *b)
{
    struct stat sa, sb;
    if (strcmp(a, b) == 0)
        return true;
    return stat(a, &sa) == 0 && stat(b, &sb) == 0 && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

bool platform_current_folder(Buf *name)
{
    char folder[PATH_MAX];
    if (!getcwd(folder, sizeof folder))
        return worked(false);
    buf_add_string(name, folder);
    return finish_name(name);
}

static char first_folder[PATH_MAX];

bool platform_change_folder(const char *path)
{
    if (!first_folder[0] && !getcwd(first_folder, sizeof first_folder))
        return worked(false);
    return worked(chdir(path) == 0);
}

void platform_restore_folder(void)
{
    if (first_folder[0] && chdir(first_folder) == 0)
        first_folder[0] = '\0';
}

void platform_ask_for_disks(bool asks)
{
    (void)asks;
}

struct PlatformFolder {
    DIR *dir;
};

PlatformFolder *platform_folder_open(const char *path)
{
    DIR *dir = opendir(*path ? path : ".");
    PlatformFolder *folder = dir ? mem_get(sizeof *folder) : NULL;
    worked(dir != NULL);
    if (folder)
        folder->dir = dir;
    else if (dir)
        closedir(dir);
    return folder;
}

const char *platform_folder_next(PlatformFolder *folder, bool *is_folder)
{
    struct dirent *entry;
    struct stat st;
    do
        entry = readdir(folder->dir);
    while (entry && (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0));
    if (!entry)
        return NULL;
    *is_folder = fstatat(dirfd(folder->dir), entry->d_name, &st, 0) == 0 && S_ISDIR(st.st_mode);
    return entry->d_name;
}

void platform_folder_close(PlatformFolder *folder)
{
    closedir(folder->dir);
    mem_free(folder);
}

bool platform_name_beside(const char *path, const char *name, Buf *result)
{
    if (name[0] != '/')
        buf_add(result, path, last_part(path) - path);
    buf_add_string(result, name);
    return finish_name(result);
}

PlatformFile *platform_open(const char *path)
{
    FILE *file = fopen(path, "rb");
    worked(file != NULL);
    return (PlatformFile *)file;
}

PlatformFile *platform_create(const char *path)
{
    FILE *file = fopen(path, "wb");
    worked(file != NULL);
    return (PlatformFile *)file;
}

long platform_read(PlatformFile *file, void *to, long len)
{
    long got = fread(to, 1, len, (FILE *)file);
    return worked(!ferror((FILE *)file)) ? got : -1;
}

bool platform_write(PlatformFile *file, const void *from, long len)
{
    return worked(fwrite(from, 1, len, (FILE *)file) == (size_t)len);
}

bool platform_close(PlatformFile *file)
{
    return worked(fclose((FILE *)file) == 0);
}

bool platform_rename(const char *from, const char *to)
{
    return worked(rename(from, to) == 0);
}

bool platform_delete(const char *path)
{
    return worked(unlink(path) == 0);
}

bool platform_copy_details(const char *from, const char *to)
{
    struct stat st;
    return worked(stat(from, &st) == 0 && chmod(to, st.st_mode) == 0);
}

// ---- The clipboard, where a test can put text as another program would

static char clipboard[1000];
static long clipboard_len;

bool platform_clipboard_write(const char *text, long len)
{
    if (len > (long)sizeof clipboard)
        return failed("too long for the test clipboard");
    memcpy(clipboard, len ? text : "", len);
    clipboard_len = len;
    return true;
}

bool platform_clipboard_read(Buf *text)
{
    buf_add(text, clipboard, clipboard_len);
    return true;
}
