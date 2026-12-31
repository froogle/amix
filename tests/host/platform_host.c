// The platform on Linux, for tests.
#include "platform_host.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

long platform_fail_at;
long platform_fail_count = 1;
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

// Counts one step of saving, and says whether it is the one to fail.
static bool made_to_fail(void)
{
    if (platform_fail_at <= 0)
        return false;
    if (platform_fail_at > 1) {
        platform_fail_at--;
        return false;
    }
    if (--platform_fail_count == 0) {
        platform_fail_at = 0;
        platform_fail_count = 1;
    }
    failed("made to fail");
    return true;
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

bool platform_name_beside(const char *path, const char *name, Buf *result)
{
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
    if (made_to_fail())
        return NULL;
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
    if (made_to_fail()) {
        fwrite(from, 1, len / 2, (FILE *)file);
        return false;
    }
    return worked(fwrite(from, 1, len, (FILE *)file) == (size_t)len);
}

bool platform_close(PlatformFile *file)
{
    bool closed = fclose((FILE *)file) == 0;
    return worked(closed) && !made_to_fail();
}

bool platform_rename(const char *from, const char *to)
{
    return !made_to_fail() && worked(rename(from, to) == 0);
}

bool platform_delete(const char *path)
{
    return !made_to_fail() && worked(unlink(path) == 0);
}

bool platform_copy_details(const char *from, const char *to)
{
    struct stat st;
    return !made_to_fail() && worked(stat(from, &st) == 0 && chmod(to, st.st_mode) == 0);
}
