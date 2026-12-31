// prepare <disk> [format]: make a disk ready for the tests of files.
// prepare assign <name> <folder>: as the Assign command, which isn't in the ROM.
// prepare shell <command> <output>: run it in a Shell of its own. Questions, as
// for a missing disk, are answered with Cancel.
#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc < 2)
        return 20;
    if (argc == 4 && strcmp(argv[1], "assign") == 0)
        return AssignLock(argv[2], Lock(argv[3], SHARED_LOCK)) ? 0 : 20;
    if (argc == 4 && strcmp(argv[1], "shell") == 0) {
        ((struct Process *)FindTask(NULL))->pr_WindowPtr = (APTR)-1;
        return SystemTags(argv[2], SYS_Output, Open(argv[3], MODE_NEWFILE), NP_WindowPtr, -1, TAG_END) ? 20 : 0;
    }
    if (argc > 2) {
        Inhibit(argv[1], DOSTRUE);
        Format(argv[1], "Test", ID_FFS_DISK);
        Inhibit(argv[1], DOSFALSE);
        Delay(50);
    }
    BPTR disk = Lock(argv[1], SHARED_LOCK);
    BPTR before = CurrentDir(disk);
    UnLock(CreateDir("build"));
    CurrentDir(before);
    UnLock(disk);
    return 0;
}
