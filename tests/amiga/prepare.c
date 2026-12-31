// prepare <disk> [format]: make a disk ready for the tests of files.
#include <dos/dosextens.h>
#include <proto/dos.h>

int main(int argc, char **argv)
{
    if (argc < 2)
        return 20;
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
