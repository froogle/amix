// Files on AmigaOS, through dos.library.
#include "../platform.h"

#include <dos/dosextens.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/utility.h>
#include <string.h>

#include "platform_amiga.h"

#define MAX_NAME 512

static char problem[100];

const char *platform_problem(void)
{
    return problem;
}

bool failed_because(const char *why)
{
    strcpy(problem, why);
    return false;
}

bool failed_with(LONG error)
{
    if (error == ERROR_BUFFER_OVERFLOW || error == ERROR_LINE_TOO_LONG)
        strcpy(problem, "the name is too long");
    else if (!Fault(error, NULL, problem, sizeof problem) || !problem[0])
        strcpy(problem, "unknown disk error");
    return false;
}

static bool worked(bool ok)
{
    return ok || failed_with(IoErr());
}

static bool examine(BPTR lock, struct FileInfoBlock **info)
{
    *info = AllocDosObject(DOS_FIB, NULL);
    if (!*info)
        return failed_with(ERROR_NO_FREE_STORE);
    if (Examine(lock, *info))
        return true;
    failed_with(IoErr());
    FreeDosObject(DOS_FIB, *info);
    return false;
}

static bool examine_name(const char *path, struct FileInfoBlock **info)
{
    BPTR lock = Lock(path, SHARED_LOCK);
    if (!lock)
        return worked(false);
    bool ok = examine(lock, info);
    UnLock(lock);
    return ok;
}

const char *platform_settings_folder(void)
{
    return "ENVARC:amix/";
}

bool platform_file_info(const char *path, FileInfo *info)
{
    memset(info, 0, sizeof *info);
    struct FileInfoBlock *found;
    BPTR lock = Lock(path, SHARED_LOCK);
    if (!lock)
        return IoErr() == ERROR_OBJECT_NOT_FOUND || worked(false);
    bool ok = examine(lock, &found);
    UnLock(lock);
    if (!ok)
        return false;
    info->exists = true;
    info->is_folder = found->fib_DirEntryType > 0;
    // The old file is deleted once the new one is whole, so that must be allowed too.
    info->read_only = found->fib_Protection & (FIBF_WRITE | FIBF_DELETE);
    info->size = found->fib_Size;
    info->changed[0] = found->fib_Date.ds_Days;
    info->changed[1] = found->fib_Date.ds_Minute;
    info->changed[2] = found->fib_Date.ds_Tick;
    FreeDosObject(DOS_FIB, found);
    return true;
}

static bool name_of_lock(BPTR lock, char *name)
{
    return worked(NameFromLock(lock, name, MAX_NAME));
}

static bool finish_name(Buf *name)
{
    buf_string(name); // puts the zero after it
    return !name->failed || failed_with(ERROR_NO_FREE_STORE);
}

// The folder part of path, as "" when it is the current one.
static bool folder_of(const char *path, char *folder)
{
    long len = PathPart(path) - (STRPTR)path;
    if (len >= MAX_NAME)
        return failed_with(ERROR_LINE_TOO_LONG);
    memcpy(folder, path, len);
    folder[len] = '\0';
    return true;
}

bool platform_full_name(const char *path, Buf *name)
{
    char full[MAX_NAME], folder[MAX_NAME];
    BPTR lock = Lock(path, SHARED_LOCK);
    bool exists = lock;
    if (!exists && IoErr() != ERROR_OBJECT_NOT_FOUND)
        return worked(false);
    if (!exists) {
        if (!folder_of(path, folder))
            return false;
        lock = Lock(folder, SHARED_LOCK);
        if (!lock)
            return worked(false);
    }
    bool ok = name_of_lock(lock, full);
    UnLock(lock);
    if (!ok || (!exists && !worked(AddPart(full, FilePart(path), MAX_NAME))))
        return false;
    buf_add_string(name, full);
    return finish_name(name);
}

bool platform_same_file(const char *a, const char *b)
{
    if (Stricmp(a, b) == 0)
        return true;
    BPTR lock_a = Lock(a, SHARED_LOCK);
    BPTR lock_b = Lock(b, SHARED_LOCK);
    bool same = lock_a && lock_b && SameLock(lock_a, lock_b) == LOCK_SAME;
    UnLock(lock_a);
    UnLock(lock_b);
    return same;
}

bool platform_current_folder(Buf *name)
{
    char full[MAX_NAME];
    BPTR lock = Lock("", SHARED_LOCK);
    if (!lock)
        return worked(false);
    bool ok = name_of_lock(lock, full);
    UnLock(lock);
    if (!ok)
        return false;
    buf_add_string(name, full);
    return finish_name(name);
}

static BPTR first_folder;
static bool has_changed_folder;

bool platform_change_folder(const char *path)
{
    struct FileInfoBlock *info;
    BPTR lock = Lock(path, SHARED_LOCK);
    if (!lock)
        return worked(false);
    bool ok = examine(lock, &info);
    if (ok) {
        ok = info->fib_DirEntryType > 0 || failed_with(ERROR_OBJECT_WRONG_TYPE);
        FreeDosObject(DOS_FIB, info);
    }
    if (!ok) {
        UnLock(lock);
        return false;
    }
    BPTR old = CurrentDir(lock);
    if (has_changed_folder)
        UnLock(old);
    else
        first_folder = old;
    has_changed_folder = true;
    return true;
}

void platform_restore_folder(void)
{
    if (has_changed_folder)
        UnLock(CurrentDir(first_folder));
    has_changed_folder = false;
}

struct PlatformFolder {
    BPTR lock;
    struct FileInfoBlock *info;
};

static APTR window_for_questions;

void platform_ask_for_disks(bool asks)
{
    struct Process *process = (struct Process *)FindTask(NULL);
    if (!asks)
        window_for_questions = process->pr_WindowPtr;
    process->pr_WindowPtr = asks ? window_for_questions : (APTR)-1;
}

PlatformFolder *platform_folder_open(const char *path)
{
    platform_ask_for_disks(false);
    PlatformFolder *folder = mem_get(sizeof *folder);
    if (folder) {
        folder->info = NULL;
        folder->lock = Lock(path, SHARED_LOCK);
        bool ok = worked(folder->lock) && examine(folder->lock, &folder->info);
        if (ok)
            ok = folder->info->fib_DirEntryType > 0 || failed_with(ERROR_OBJECT_WRONG_TYPE);
        if (!ok) {
            platform_folder_close(folder);
            folder = NULL;
        }
    }
    platform_ask_for_disks(true);
    return folder;
}

const char *platform_folder_next(PlatformFolder *folder, bool *is_folder)
{
    platform_ask_for_disks(false);
    bool ok = ExNext(folder->lock, folder->info);
    if (ok)
        *is_folder = folder->info->fib_DirEntryType > 0;
    if (ok && folder->info->fib_DirEntryType == ST_SOFTLINK) {
        FileInfo target;
        BPTR here = CurrentDir(folder->lock);
        *is_folder = platform_file_info(folder->info->fib_FileName, &target) && target.is_folder;
        CurrentDir(here);
    }
    platform_ask_for_disks(true);
    return ok ? (const char *)folder->info->fib_FileName : NULL;
}

void platform_folder_close(PlatformFolder *folder)
{
    if (folder->info)
        FreeDosObject(DOS_FIB, folder->info);
    UnLock(folder->lock);
    mem_free(folder);
}

bool platform_name_beside(const char *path, const char *name, Buf *result)
{
    char full[MAX_NAME];
    if (!folder_of(path, full))
        return false;
    // Programs that come from other systems have #include "../a.h".
    for (; strncmp(name, "../", 3) == 0; name += 3)
        if (!worked(AddPart(full, "/", MAX_NAME)))
            return false;
    if (!worked(AddPart(full, name, MAX_NAME)))
        return false;
    buf_add_string(result, full);
    return finish_name(result);
}

static PlatformFile *opened(BPTR file)
{
    worked(file);
    return (PlatformFile *)file;
}

PlatformFile *platform_open(const char *path)
{
    return opened(Open(path, MODE_OLDFILE));
}

PlatformFile *platform_create(const char *path)
{
    return opened(Open(path, MODE_NEWFILE));
}

long platform_read(PlatformFile *file, void *to, long len)
{
    long got = Read((BPTR)file, to, len);
    worked(got >= 0);
    return got;
}

bool platform_write(PlatformFile *file, const void *from, long len)
{
    return worked(Write((BPTR)file, (APTR)from, len) == len);
}

bool platform_close(PlatformFile *file)
{
    return worked(Close((BPTR)file));
}

bool platform_rename(const char *from, const char *to)
{
    return worked(Rename(from, to));
}

bool platform_delete(const char *path)
{
    return worked(DeleteFile(path));
}

// Disks from other systems may not keep comments or all of the bits.
static bool worked_if_known(bool ok)
{
    return ok || IoErr() == ERROR_ACTION_NOT_KNOWN || worked(false);
}

bool platform_copy_details(const char *from, const char *to)
{
    struct FileInfoBlock *info;
    if (!examine_name(from, &info))
        return false;
    // Without the archive bit, a backup program knows that the file changed.
    LONG bits = info->fib_Protection & ~FIBF_ARCHIVE;
    bool ok = worked_if_known(SetProtection(to, bits));
    if (ok && info->fib_Comment[0])
        ok = worked_if_known(SetComment(to, info->fib_Comment));
    FreeDosObject(DOS_FIB, info);
    return ok;
}
