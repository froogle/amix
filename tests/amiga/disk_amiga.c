#include "../disk.h"

#include <dos/dosextens.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <stdio.h>
#include <string.h>

const char disk_up[] = "//";

// The first file in the folder, or how many there are when `name` is NULL.
static int look_in(const char *path, char *name)
{
    int count = 0;
    BPTR lock = Lock(path, SHARED_LOCK);
    struct FileInfoBlock *info = AllocDosObject(DOS_FIB, NULL);
    if (lock && Examine(lock, info)) {
        while (ExNext(lock, info)) {
            count++;
            if (name) {
                sprintf(name, "%s/%s", path, info->fib_FileName);
                break;
            }
        }
    }
    FreeDosObject(DOS_FIB, info);
    UnLock(lock);
    return count;
}

void disk_empty_folder(const char *path)
{
    char name[200];
    // Errors come back to the test instead of asking for someone to answer.
    ((struct Process *)FindTask(NULL))->pr_WindowPtr = (APTR)-1;
    UnLock(CreateDir(path));
    while (look_in(path, name)) {
        SetProtection(name, 0);
        if (!DeleteFile(name))
            break;
    }
}

const char *disk_helper(void)
{
    return "SYS:helper";
}

int disk_count_files(const char *path)
{
    return look_in(path, NULL);
}

bool disk_link(const char *path, const char *link)
{
    char full[200];
    BPTR lock = Lock(path, SHARED_LOCK);
    bool named = NameFromLock(lock, full, sizeof full);
    UnLock(lock);
    if (!named || !MakeLink(link, (APTR)full, LINK_SOFT))
        return false;
    // Some disks make them and then can't follow them.
    lock = Lock(link, SHARED_LOCK);
    UnLock(lock);
    return lock;
}

// The bits of rwed say what is forbidden; the others what is set.
static const LONG bits[] = {0, FIBF_WRITE, FIBF_READ, FIBF_SCRIPT | FIBF_PURE};

bool disk_protect(const char *path, Protection protection)
{
    SetProtection(path, bits[protection]);
    if (protection == UNUSUAL)
        SetComment(path, "a comment");
    if (protection != CANNOT_READ)
        return true;
    BPTR file = Open(path, MODE_OLDFILE);
    if (file)
        Close(file);
    return !file;
}

bool disk_is_unusual(const char *path)
{
    BPTR lock = Lock(path, SHARED_LOCK);
    struct FileInfoBlock *info = AllocDosObject(DOS_FIB, NULL);
    bool same = lock && Examine(lock, info) && info->fib_Protection == bits[UNUSUAL] && strcmp(info->fib_Comment, "a comment") == 0;
    FreeDosObject(DOS_FIB, info);
    UnLock(lock);
    return same;
}

bool disk_dead_link(const char *link)
{
    return MakeLink(link, (APTR)"NoSuch:x", LINK_SOFT);
}
