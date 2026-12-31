// prepare <disk> [format]: make a disk ready for the tests of files.
// prepare assign <name> <folder>: as the Assign command, which isn't in the ROM.
#include <dos/dosextens.h>
#include <proto/dos.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc < 2)
        return 20;
    if (argc == 4 && strcmp(argv[1], "assign") == 0)
        return AssignLock(argv[2], Lock(argv[3], SHARED_LOCK)) ? 0 : 20;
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
