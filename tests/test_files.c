// Opening and saving files. Everything happens in build/files.
#include <stdio.h>
#include <string.h>

#include "buffers.h"
#include "disk.h"
#include "failing.h"
#include "files.h"
#include "splits.h"
#include "picker.h"
#include "typing.h"

#define FOLDER "build/files"

static void put_file(const char *path, const char *data, long len)
{
    FILE *file = fopen(path, "wb");
    fwrite(data, 1, len, file);
    fclose(file);
}

static bool file_holds(const char *path, const char *data, long len)
{
    static char got[1000];
    FILE *file = fopen(path, "rb");
    if (!file)
        return false;
    long got_len = fread(got, 1, sizeof got, file);
    fclose(file);
    return got_len == len && memcmp(got, data, len) == 0;
}

static void start(void)
{
    disk_empty_folder(FOLDER);
    editor_init(80, 25);
}

static void open_and_show(const char *path)
{
    Document *doc = open_document(path);
    check(doc != NULL);
    if (doc)
        show_document(doc);
}

static void files_come_back_byte_for_byte(void)
{
    static const char odd[] = "one\r\ntwo\nthree\rfour\0five\xe9\xff\r\n\r\n\n\tno end";
    start();
    put_file(FOLDER "/odd.txt", odd, sizeof odd - 1);
    open_and_show(FOLDER "/odd.txt");
    check(save_document(ed.view->doc, NULL, false));
    check(file_holds(FOLDER "/odd.txt", odd, sizeof odd - 1));
    check_text(buf_string(&ed.status), "'build/files/odd.txt' written, 6L 38B");
    check(disk_count_files(FOLDER) == 1);
    editor_free();
}

static void a_new_file(void)
{
    start();
    open_and_show(FOLDER "/new.c");
    check(ed.view->doc->language == &language_c);
    check(!document_is_modified(ed.view->doc));
    press("ihello<esc>");
    check(document_is_modified(ed.view->doc));
    check(save_document(ed.view->doc, NULL, false));
    check(file_holds(FOLDER "/new.c", "hello", 5));
    check(!document_is_modified(ed.view->doc));
    check(disk_count_files(FOLDER) == 1);
    editor_free();
}

static void a_big_file(void)
{
    static char big[600 * 1024];
    for (long i = 0; i < (long)sizeof big; i++)
        big[i] = i % 37 == 36 ? '\n' : 'a' + i % 26;
    start();
    put_file(FOLDER "/big", big, sizeof big);
    open_and_show(FOLDER "/big");
    check(text_len(current_text()) == sizeof big);
    check(text_line_count(current_text()) == (long)sizeof big / 37 + 1);
    // Too big for memory: a message, and nothing left behind.
    remove_document(open_document(FOLDER "/none"));
    show_document(add_document("", 0));
    remove(FOLDER "/big"); // a floppy has no room for both
    put_file(FOLDER "/other", big, sizeof big);
    for (long nth = 1; nth < 8; nth++) {
        show_status("%s", "");
        mem_fail_at = nth;
        Document *doc = open_document(FOLDER "/other");
        bool failed = mem_fail_at == 0;
        mem_fail_at = 0;
        check(failed ? !doc && ed.status_is_error : doc != NULL);
        if (doc)
            remove_document(doc);
    }
    editor_free();
}

static void one_file_with_three_names(void)
{
    start();
    put_file(FOLDER "/a", "text", 4);
    bool linked = disk_link(FOLDER "/a", FOLDER "/b");
    Document *doc = open_document(FOLDER "/a");
    char roundabout[60];
    snprintf(roundabout, sizeof roundabout, "%s%sfiles/a", FOLDER, disk_up);
    check(doc && open_document(roundabout) == doc);
    check(!linked || open_document(FOLDER "/b") == doc);
    Document *unsaved = open_document(FOLDER "/not-yet");
    check(unsaved && unsaved != doc && open_document(FOLDER "/not-yet") == unsaved);
    // Saving goes through the link to the real file.
    show_document(doc);
    press("d");
    check(save_document(doc, NULL, false));
    check(file_holds(FOLDER "/a", "ext", 3) && (!linked || file_holds(FOLDER "/b", "ext", 3)));
    editor_free();
}

static void check_cannot_open(const char *path, const char *why, int line)
{
    show_status("%s", "");
    check_that(!open_document(path), "it opened", __FILE__, line);
    check_that(ed.status_is_error && strstr(buf_string(&ed.status), why), "it says why", __FILE__, line);
}

static void opening_several(void)
{
    start();
    put_file(FOLDER "/a", "first", 5);
    put_file(FOLDER "/b", "second", 6);
    char *names[] = {FOLDER "/a", FOLDER "/b", FOLDER};
    editor_open_files(names, 2);
    check(text_at(current_text(), 0) == 'f' && ed.view->doc->next && !ed.view->doc->next->next);
    check_text(buf_string(&ed.status), "Loaded 2 files.");
    editor_open_files(names + 1, 2);
    check(text_at(current_text(), 0) == 's' && picker.is_open); // on what is in the folder
    editor_free();
}

static void what_cannot_be_opened(void)
{
    start();
    check_cannot_open(FOLDER, "is a folder", __LINE__);
    check_cannot_open(FOLDER "/no/such/folder", "", __LINE__);
    put_file(FOLDER "/secret", "x", 1);
    platform_read_fails = true;
    check_cannot_open(FOLDER "/secret", "made to fail", __LINE__);
    platform_read_fails = false;
    if (disk_protect(FOLDER "/secret", CANNOT_READ))
        check_cannot_open(FOLDER "/secret", "", __LINE__);
    check(ed.documents && !ed.documents->next);
    editor_free();
}

static void crlf_files_stay_that_way(void)
{
    start();
    put_file(FOLDER "/dos.txt", "a\r\nb\r\n", 6);
    open_and_show(FOLDER "/dos.txt");
    press("onew<esc>");
    check(save_document(ed.view->doc, NULL, false));
    check(file_holds(FOLDER "/dos.txt", "a\r\nnew\r\nb\r\n", 11));
    editor_free();
}

static void a_folder_is_never_replaced(void)
{
    start();
    disk_empty_folder(FOLDER "/inside");
    press("ix<esc>");
    check(!save_document(ed.view->doc, FOLDER "/inside", true));
    check(strstr(buf_string(&ed.status), "is a folder") != NULL);
    check(disk_count_files(FOLDER) == 1);
    remove(FOLDER "/inside");
    editor_free();
}

static void no_temporary_name_left(void)
{
    start();
    for (int i = 0; i < 100; i++) {
        char name[40];
        snprintf(name, sizeof name, FOLDER "/amix-new-%d", i);
        put_file(name, "", 0);
    }
    press("ix<esc>");
    check(!save_document(ed.view->doc, FOLDER "/a", false));
    check_text(buf_string(&ed.status), "Not saved: every name from amix-new-0 to 99 is taken here");
    disk_empty_folder(FOLDER);
    editor_free();
}

static void changed_by_someone_else(void)
{
    start();
    put_file(FOLDER "/a", "mine", 4);
    open_and_show(FOLDER "/a");
    put_file(FOLDER "/a", "theirs", 6);
    press("d");
    check(!save_document(ed.view->doc, NULL, false));
    check(strstr(buf_string(&ed.status), "modified by an external process") != NULL);
    check(file_holds(FOLDER "/a", "theirs", 6));
    check(save_document(ed.view->doc, NULL, true));
    check(file_holds(FOLDER "/a", "ine", 3));
    check(save_document(ed.view->doc, NULL, false));
    editor_free();
}

static void saving_under_another_name(void)
{
    start();
    check(!save_document(ed.view->doc, NULL, false));
    check_text(buf_string(&ed.status), "cannot write a buffer without a filename");
    put_file(FOLDER "/taken", "taken", 5);
    press("ipass<esc>");
    check(!save_document(ed.view->doc, FOLDER "/taken", false));
    check(file_holds(FOLDER "/taken", "taken", 5));
    check(save_document(ed.view->doc, FOLDER "/mine.py", false));
    check(ed.view->doc->language == &language_python);
    // The indent is worked out again, from the text.
    press("uix<ret>  y<ret>  z<esc>");
    check(save_document(ed.view->doc, FOLDER "/two.py", false) && ed.view->doc->indent_width == 2);
    Document *taken = open_document(FOLDER "/taken");
    check(taken && !save_document(ed.view->doc, FOLDER "/taken", true));
    editor_free();
}

static void protected_files(void)
{
    start();
    put_file(FOLDER "/a", "keep", 4);
    disk_protect(FOLDER "/a", CANNOT_WRITE);
    open_and_show(FOLDER "/a");
    press("d");
    check(!save_document(ed.view->doc, NULL, true));
    check(file_holds(FOLDER "/a", "keep", 4));
    disk_protect(FOLDER "/a", UNUSUAL);
    check(save_document(ed.view->doc, NULL, true));
    check(disk_is_unusual(FOLDER "/a"));
    editor_free();
}

// Whatever goes wrong, the old text or the new is whole under the file's own
// name, or the message says where it is.
static void every_step_of_saving_failing(void)
{
    for (long nth = 1; nth < 12; nth++) {
        start();
        put_file(FOLDER "/a", "old text", 8);
        open_and_show(FOLDER "/a");
        press("d");
        platform_fail_at = nth;
        bool saved = save_document(ed.view->doc, NULL, false);
        bool failed = platform_fail_at == 0;
        platform_fail_at = 0;
        check(file_holds(FOLDER "/a", saved ? "ld text" : "old text", saved ? 7 : 8));
        check(document_is_modified(ed.view->doc) == !saved);
        check(ed.status_is_error == failed);
        // Only the last step, throwing the old file away, can leave one behind.
        check(disk_count_files(FOLDER) == (failed && saved ? 2 : 1));
        editor_free();
    }
}

// The disk stops working halfway, so the old file can't be put back either.
static void saving_to_a_dying_disk(void)
{
    start();
    put_file(FOLDER "/a", "old text", 8);
    open_and_show(FOLDER "/a");
    press("d");
    platform_fail_at = 6; // the new file taking the name
    platform_fail_count = 10;
    check(!save_document(ed.view->doc, NULL, false));
    platform_fail_at = 0;
    platform_fail_count = 1;
    check(strstr(buf_string(&ed.status), "/amix-old-0 and the new text is in ") != NULL);
    check(file_holds(FOLDER "/amix-old-0", "old text", 8) && file_holds(FOLDER "/amix-new-0", "ld text", 7));
    // Saving again works, and leaves those two alone.
    check(save_document(ed.view->doc, NULL, false));
    check(file_holds(FOLDER "/a", "ld text", 7) && disk_count_files(FOLDER) == 3);
    editor_free();
}

static void check_indent(const char *text, bool tabs, int width)
{
    start();
    put_file(FOLDER "/a.py", text, strlen(text));
    open_and_show(FOLDER "/a.py");
    check(ed.view->doc->indent_with_tabs == tabs && ed.view->doc->indent_width == width);
    editor_free();
}

static void indent_is_worked_out(void)
{
    check_indent("", false, 4);
    check_indent("a\n  b\n  c\nd\n  e\n", false, 2);
    check_indent("a\n\tb\n\t\tc\n", true, 4);
    check_indent("a\n   b\n\n      c\n", false, 3);
    check_indent("a\n  b\nc\n    d\n", false, 4); // no clear winner
    check_indent("a\n         b\n", false, 9);
    check_indent("a\n                b\n", false, 16);
    check_indent("a\n                 b\n", false, 4);
    check_indent("a\n\tb\nc\n  d\n", true, 4);        // tabs count double
    check_indent("a\n b\nc\n d\ne\n  f\ng\n  h\n", false, 2); // single spaces count half
    check_indent("a\n  b\n\tc\nd\n  e\n", false, 2);   // not a step from spaces to tabs
    check_indent("   \n   \n", false, 4);
}

static void languages_by_name(void)
{
    check(language_for("Work:src/main.c") == &language_c);
    check(language_for("a.C") == &language_cpp);
    check(language_for("a.h") == &language_cpp);
    check(language_for("a.b.py") == &language_python);
    check(language_for("MAIN.CPP") == &language_cpp);
    check(language_for("Test.Py") == &language_python);
    check(language_for("startup.s") == &language_m68k);
    check(language_for("Intro.ASM") == &language_m68k);
    check(language_for("exec/types.i") == &language_m68k);
    check(language_for("c") == &language_text);
    check(language_for("a.cc ") == &language_text);
    check(language_for("notes.txt") == &language_text);
}

void tests(void)
{
    files_come_back_byte_for_byte();
    a_new_file();
    a_big_file();
    one_file_with_three_names();
    opening_several();
    what_cannot_be_opened();
    crlf_files_stay_that_way();
    a_folder_is_never_replaced();
    no_temporary_name_left();
    changed_by_someone_else();
    saving_under_another_name();
    protected_files();
    every_step_of_saving_failing();
    saving_to_a_dying_disk();
    indent_is_worked_out();
    languages_by_name();
}
