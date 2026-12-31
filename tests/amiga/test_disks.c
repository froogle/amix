// Saving when the disk is the problem. Runs with a floppy as the current folder.
#include <dos/dosextens.h>
#include <proto/dos.h>
#include <stdio.h>
#include <string.h>

#include "../disk.h"
#include "../typing.h"
#include "files.h"

#define FOLDER "build/disks"
#define LONGEST "a-name-of-thirty-letters-in-al" // as long as AmigaOS allows

static void start(void)
{
    disk_empty_folder(FOLDER);
    editor_init(80, 25);
}

static void put_file(const char *path, const char *text)
{
    BPTR file = Open(path, MODE_NEWFILE);
    Write(file, (APTR)text, strlen(text));
    Close(file);
}

static bool file_holds(const char *path, const char *text)
{
    static char got[100];
    memset(got, 0, sizeof got);
    BPTR file = Open(path, MODE_OLDFILE);
    if (!file)
        return false;
    Read(file, got, sizeof got - 1);
    Close(file);
    return strcmp(got, text) == 0;
}

static void open_and_change(const char *path)
{
    editor_open_files((char *[]){(char *)path}, 1);
    press("d");
}

static void check_not_saved(const char *path)
{
    check(!save_document(ed.view->doc, NULL, false));
    check(ed.status_is_error && strncmp(buf_string(&ed.status), "Not saved: ", 11) == 0);
    printf("%s\n", buf_string(&ed.status));
    check(file_holds(path, "old text"));
    check(document_is_modified(ed.view->doc));
}

static void a_full_disk(void)
{
    static char block[8192];
    start();
    put_file(FOLDER "/a", "old text");
    BPTR filler = Open(FOLDER "/filler", MODE_NEWFILE);
    while (Write(filler, block, sizeof block) == sizeof block) {
    }
    Close(filler);
    open_and_change(FOLDER "/a");
    press("yp20000.i<esc>"); // more than what may still be free
    for (int i = 0; i < 12; i++)
        press("%yp");
    check_not_saved(FOLDER "/a");
    check(disk_count_files(FOLDER) == 2);
    DeleteFile(FOLDER "/filler");
    check(save_document(ed.view->doc, NULL, false));
    check(disk_count_files(FOLDER) == 1);
    editor_free();
}

static void write_protect(bool on)
{
    struct DevProc *disk = GetDeviceProc("", NULL);
    DoPkt(disk->dvp_Port, ACTION_WRITE_PROTECT, on ? DOSTRUE : DOSFALSE, 0, 0, 0, 0);
    FreeDeviceProc(disk);
    Delay(20);
}

static void a_protected_disk(void)
{
    start();
    put_file(FOLDER "/a", "old text");
    write_protect(true);
    open_and_change(FOLDER "/a");
    check_not_saved(FOLDER "/a");
    write_protect(false);
    check(save_document(ed.view->doc, NULL, false) && file_holds(FOLDER "/a", "ld text"));
    editor_free();
}

static void a_disk_that_is_not_there(void)
{
    start();
    check(!open_document("NoSuchDisk:file") && ed.status_is_error);
    printf("%s\n", buf_string(&ed.status));
    press("ix<esc>");
    check(!save_document(ed.view->doc, "NoSuchDisk:file", true) && ed.status_is_error);
    editor_free();
}

static void long_names(void)
{
    start();
    put_file(FOLDER "/" LONGEST, "old text");
    open_and_change(FOLDER "/" LONGEST);
    check(save_document(ed.view->doc, NULL, false));
    check(file_holds(FOLDER "/" LONGEST, "ld text") && disk_count_files(FOLDER) == 1);
    editor_free();
}

// One file, whatever the capitals, before and after it exists.
static void capitals(void)
{
    start();
    Document *doc = open_document(FOLDER "/New");
    check(doc && open_document("BUILD/disks/nEW") == doc);
    put_file(FOLDER "/New", "x");
    check(open_document(FOLDER "/NEW") == doc);
    editor_free();
}

// This disk has soft links, and saving goes through one to the real file.
static void a_link(void)
{
    start();
    put_file(FOLDER "/real", "old text");
    check(disk_link(FOLDER "/real", FOLDER "/link"));
    open_and_change(FOLDER "/link");
    check(save_document(ed.view->doc, NULL, false));
    check(file_holds(FOLDER "/real", "ld text") && file_holds(FOLDER "/link", "ld text"));
    check(disk_count_files(FOLDER) == 2);
    editor_free();
}

void tests(void)
{
    a_full_disk();
    a_protected_disk();
    a_disk_that_is_not_there();
    long_names();
    capitals();
    a_link();
}
