// Picking files, buffers and such from a list. Everything happens in
// build/files, which is the current folder while it runs. amix's lists take the
// whole window, and it puts the files of a folder before the folders in it.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buffers.h"
#include "disk.h"
#include "failing.h"
#include "picker.h"
#include "prompt.h"
#include "render.h"
#include "splits.h"
#include "theme.h"
#include "typing.h"

#define FOLDER "build/files"

static const char *const made[] = {"a.txt", "a.txt.info", "b.c", "packed.lha", ".hidden", "sub/c.py", "sub/domain.c", "sub/main.c", "sub/deep/main.h", "sub/deep/zero"};

static void start_with(int width, int height)
{
    static const char *const folders[] = {FOLDER, FOLDER "/sub", FOLDER "/sub/deep", FOLDER "/void"};
    for (int i = 0; i < 4; i++)
        disk_empty_folder(folders[i]);
    platform_change_folder(FOLDER);
    for (unsigned i = 0; i < sizeof made / sizeof *made; i++)
        put_text(made[i], "x = 1\n");
    put_text("a.txt", "one two\nthree\nfour\n");
    put_text("b.c", "int main;\n");
    FILE *file = fopen("sub/deep/zero", "wb");
    fwrite("ab\0c", 1, 4, file);
    fclose(file);
    editor_init(width, height);
    ed.settings.line_numbers = LINE_NUMBERS_NONE;
}

static void start(void)
{
    start_with(80, 14);
}

static void stop(void)
{
    editor_free();
    for (unsigned i = 0; i < sizeof made / sizeof *made; i++)
        remove(made[i]);
    remove("sub/deep");
    remove("sub");
    platform_restore_folder();
}

static void rest(void)
{
    while (editor_wants_ticks())
        editor_tick();
    while (editor_has_work())
        editor_work();
    while (editor_wants_ticks())
        editor_tick();
    while (editor_has_work())
        editor_work();
}

// What is listed, with | between and the chosen one in [].
static const char *listed(void)
{
    static Buf names;
    buf_clear(&names);
    for (long i = 0; picker.is_open && i < picker.fitting; i++) {
        PickerItem item = picker_item(i);
        buf_printf(&names, i == picker.chosen ? "%s[%s%s%s]" : "%s%s%s%s", i ? "|" : "", item.name, *item.more ? " " : "", item.more);
    }
    return buf_string(&names);
}

static void check_lists(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    rest();
    check_same(listed(), want, __FILE__, line);
    stop();
}
#define lists(keys, want) check_lists((keys), (want), __LINE__)

static void listing_files(void)
{
    // No icons, packed or hidden files.
    lists("<space>f", "[a.txt]|b.c|sub/c.py|sub/domain.c|sub/main.c|sub/deep/main.h|sub/deep/zero");
    lists("<space>F", "[a.txt]|b.c|sub/c.py|sub/domain.c|sub/main.c|sub/deep/main.h|sub/deep/zero");
    // The start of a word goes first, then inside, then the letters.
    lists("<space>fmain", "[sub/main.c]|sub/deep/main.h|sub/domain.c");
    lists("<space>fbc", "[b.c]|sub/c.py|sub/domain.c|sub/main.c");
    lists("<space>fMAIN .H", "[sub/deep/main.h]");
    lists("<space>f.h main ", "[sub/deep/main.h]");
    lists("<space>fmain<backspace><backspace><backspace><backspace>b.", "[b.c]|sub/c.py|sub/domain.c|sub/main.c|sub/deep/main.h");
    lists("<space>fnosuch", "");
    lists(":o sub<ret>", "[c.py]|domain.c|main.c|deep/main.h|deep/zero");
    lists(":o sub/deep/<ret>", "[main.h]|zero");
    lists(":o void<ret>", "");
}

static void moving(void)
{
    start();
    press("<space>f");
    rest();
    press("<down><C-n><tab>");
    check(picker.chosen == 3);
    press("<C-u>");
    press("<up>");
    check(picker.chosen == 6);
    press("<down>");
    check(picker.chosen == 0);
    press("<C-p><C-p><S-tab>");
    check(picker.chosen == 4);
    press("<home>");
    check(picker.chosen == 0);
    press("<end>");
    check(picker.chosen == 6);
    press("m");
    check(picker.chosen == 0);
    // By the page, no further than the ends.
    press("<backspace>");
    editor_resize(80, 8);
    check(picker_rows() == 3);
    press("<C-d>");
    check(picker.chosen == 3);
    press("<pagedown><C-d><C-d>");
    check(picker.chosen == 6);
    press("<C-u>");
    check(picker.chosen == 3);
    press("<pageup><C-u>");
    check(picker.chosen == 0);
    stop();
}

static void check_picks(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    check_that(!picker.is_open && !prompt.is_open, "it is closed", __FILE__, line);
    check_same(document_name(ed.view->doc), want, __FILE__, line);
    stop();
}
#define picks(keys, want) check_picks((keys), (want), __LINE__)

static void picking(void)
{
    // Keys that come before anything was found wait for it.
    picks("<space>f<ret>", "a.txt");
    picks("<space>fmain.h<ret>", "sub/deep/main.h");
    picks(":o sub<ret>dom<ret>", "sub/domain.c");
    picks("<space>fnosuch<ret>", "[scratch]");
    picks("<space>f<esc>", "[scratch]");
    picks("<space>f<C-c>", "[scratch]");
    platform_escape_waits = true; // so Enter doesn't wait
    picks("<space>fzero<ret>", "[scratch]");
    platform_escape_waits = false;
    picks("<space>fb.c<esc><space>'<ret>", "b.c");
    start();
    press("<space>'");
    check(!picker.is_open);
    check_text(buf_string(&ed.status), "no last picker");
    press(":o a.txt<ret><space>fb.c<C-s>");
    check_text(document_name(ed.view->doc), "b.c");
    check(first_split() != ed.view->split && !ed.view->split->parent->side_by_side);
    press("<space>fc.py<C-v>");
    check_text(document_name(ed.view->doc), "sub/c.py");
    check(ed.view->split->parent->side_by_side);
    // It stays open for more.
    press("<space>f<A-ret>");
    check(picker.is_open);
    check_text(document_name(ed.view->doc), "a.txt");
    rest();
    press("<down><A-ret><esc>");
    check_text(document_name(ed.view->doc), "b.c");
    // As it was, with the one that was chosen.
    press("<space>f");
    rest();
    press("main<down><esc>j<space>'");
    check_text(buf_string(&prompt.line), "main");
    check_text(listed(), "sub/main.c|[sub/deep/main.h]|sub/domain.c");
    press("<esc>");
    // Nothing goes on once it is closed, but it can be taken up again.
    press("<space>f");
    editor_work();
    press("<esc>");
    check(!picker_has_work());
    press("<space>'");
    rest();
    check_text(listed(), "[a.txt]|b.c|sub/c.py|sub/domain.c|sub/main.c|sub/deep/main.h|sub/deep/zero");
    // The close gadget closes it too.
    editor_close();
    check(!picker.is_open);
    stop();
}

static void letting_go(void)
{
    // At whatever moment it is closed, the folder can go, and it lists all of
    // it once when it goes on.
    for (int pieces = 0; pieces < 40; pieces++) {
        start();
        press("<space>f");
        for (int i = 0; i < pieces && picker_has_work(); i++)
            picker_work();
        press("<esc>");
        check(platform_rename("sub/deep", "moved") && platform_rename("moved", "sub/deep"));
        press("<space>'");
        rest();
        check_text(listed(), "[a.txt]|b.c|sub/c.py|sub/domain.c|sub/main.c|sub/deep/main.h|sub/deep/zero");
        stop();
    }
}

static void typing_ahead(void)
{
    // Keys that come before the list is there, or is back, wait for it.
    picks("<space>e<end><up><ret>", "b.c");
    picks("<space>e<end><up><esc><space>'<ret>", "b.c");
    picks("<space>e<end><up><esc><space>'<esc><space>'<ret>", "b.c");
    picks("<space>e<end><up><esc><space>'<down><up><ret>", "b.c");
    start();
    put_text("b.c", "int a(void)\n{\n}\n\nint b(void)\n{\n}\n");
    press(":o b.c<ret><space>s");
    rest();
    press("<down><esc><space>'<ret>");
    check_text(marked_text(), "int a(void)\n{\n}\n\n#[|int b(void)]#\n{\n}\n");
    stop();
}

static void changing_folder(void)
{
    // The names stay those of the folder that was listed.
    start();
    press("<space>f");
    rest();
    press("<esc>:cd sub<ret><space>'a.txt<ret>");
    check_text(marked_text(), "#[o|]#ne two\nthree\nfour\n");
    stop();
    start();
    press("<space>f<esc>:cd sub<ret><space>'");
    rest();
    check_text(listed(), "[a.txt]|b.c|sub/c.py|sub/domain.c|sub/main.c|sub/deep/main.h|sub/deep/zero");
    stop();
}

static void round_in_circles(void)
{
    start();
    if (disk_link("sub", "sub/deep/again")) {
        press("<space>f");
        rest();
        check_text(listed(), "[a.txt]|b.c|sub/c.py|sub/domain.c|sub/main.c|sub/deep/main.h|sub/deep/zero");
        press("<esc>");
        remove("sub/deep/again");
    }
    stop();
}

static void exploring(void)
{
    lists("<space>e", "[../]|sub/|void/|.hidden|a.txt|b.c|packed.lha");
    lists("<space>esub<ret>", "[../]|deep/|c.py|domain.c|main.c");
    lists("<space>esub<ret>deep<ret>", "[../]|main.h|zero");
    lists("<space>esub<ret>deep<ret><ret>", "[../]|deep/|c.py|domain.c|main.c");
    lists(":o sub/c.py<ret><space>E", "[../]|deep/|c.py|domain.c|main.c");
    lists("<space>E", "[../]|sub/|void/|.hidden|a.txt|b.c|packed.lha");
    lists("<space>evoid<ret>", "[../]");
    // One that is gone by then.
    start();
    press("<space>e");
    rest();
    remove("void");
    press("void<A-ret>");
    check(!picker.is_open && ed.status_is_error);
    stop();
    picks("<space>esub<ret>dom<ret>", "sub/domain.c");
    // Up to the disk itself, and no further.
    start();
    press("<space>e");
    rest();
    int steps = 0;
    for (; picker.fitting > 0 && picker_item(0).name[0] == '.' && picker_item(0).name[1] == '.' && steps < 100; steps++) {
        press("<ret>");
        rest();
    }
    check(steps > 0 && steps < 100 && picker.is_open);
    stop();
}

static void buffers(void)
{
    start();
    press("ihello<esc><space>b");
    check_text(listed(), "[[scratch] +*]");
    press("<esc>:o a.txt<ret><space>b");
    check_text(listed(), "[a.txt *]|[scratch] +");
    // Going to another split is using its buffer.
    press("<esc><C-w>v:o b.c<ret><C-w>h<space>b");
    check_text(listed(), "[a.txt *]|b.c|[scratch] +");
    stop();
    start();
    press(":o a.txt<ret>:o b.c<ret>:o sub/c.py<ret>ix<esc><space>b");
    check_text(listed(), "[sub/c.py +*]|b.c|a.txt");
    press("<down><down><ret>");
    check_text(document_name(ed.view->doc), "a.txt");
    press("<space>b");
    check_text(listed(), "[a.txt *]|sub/c.py +|b.c");
    press("b.c<ret>:n<ret><space>b");
    check_text(listed(), "[[scratch] *]|b.c|a.txt|sub/c.py +");
    // The buffer it was opened from may go while it stays open.
    press("a.t<A-ret>");
    check_text(listed(), "[a.txt *]");
    press("<backspace><backspace><backspace>");
    check_text(listed(), "[a.txt *]|b.c|sub/c.py +");
    stop();
    // Those that were never shown come last.
    static char *names[] = {"a.txt", "b.c", "sub/c.py"};
    start();
    editor_open_files(names, 3);
    press("<space>b");
    check_text(listed(), "[a.txt *]|b.c|sub/c.py");
    stop();
    static char *folder[] = {"sub"};
    start();
    editor_open_files(folder, 1);
    rest();
    check_text(listed(), "[c.py]|domain.c|main.c|deep/main.h|deep/zero");
    stop();
}

// ---- What a pattern finds in all files

// What a pattern finds with this text in a.txt.
static void check_finds(const char *text, const char *pattern, const char *want, int line)
{
    start();
    put_text("a.txt", text);
    press("<space>/");
    press(pattern);
    rest();
    check_same(listed(), want, __FILE__, line);
    stop();
}
#define finds(text, pattern, want) check_finds((text), (pattern), (want), __LINE__)

static void searching(void)
{
    finds("one\ntwo\no o\n", "o", "[a.txt:1]|a.txt:2|a.txt:3");
    finds("", "x", "[sub/c.py:1]|sub/domain.c:1|sub/main.c:1|sub/deep/main.h:1");
    finds("", "nosuch", "");
    finds("ab", "ab", "[a.txt:1]"); // and not in `zero`, which is no text
    finds("Ab\nab\n", "Ab", "[a.txt:1]");
    finds("Ab\nab\n", "ab", "[a.txt:1]|a.txt:2");
    // A match stays in its line, whatever the pattern takes.
    finds("q\n\n\nq q\n", "q\\s+", "[a.txt:4]");
    finds("q\n\nq", "^$", "[a.txt:2]");
    finds("q\r\nend\r\n\r\nend", "end$", "[a.txt:2]|a.txt:4");
    finds("q\r\nend\r\n\r\nend", "d\\s*$", "[a.txt:2]|a.txt:4");
}

static void searching_long_files(void)
{
    // Lines go on over the pieces that are read.
    static char text[70000];
    int len = 0;
    for (int i = 1; i <= 3000; i++)
        len += sprintf(text + len, i % 1000 == 0 || i == 1 ? "mark %d\n" : "line %d\n", i);
    finds(text, "mark", "[a.txt:1]|a.txt:1000|a.txt:2000|a.txt:3000");
    memset(text, 'a', 60000);
    strcpy(text + 60000, "mark\nmark\n");
    memcpy(text + 10, "mark", 4);
    finds(text, "mark", "[a.txt:1]|a.txt:2");
    // While nothing is found, there is nothing to draw.
    start();
    put_text("a.txt", text);
    press("<space>/nosuch");
    while (editor_wants_ticks())
        editor_tick();
    int pieces = 0, drawn = 0;
    for (; picker_has_work(); pieces++)
        drawn += picker_work();
    check(pieces > 20 && drawn == 1);
    stop();
}

static void searching_step_by_step(void)
{
    start();
    // What is in a buffer counts, not what is on disk.
    press(":o a.txt<ret>inew <esc><space>/new|four");
    rest();
    check_text(listed(), "[a.txt:1]|a.txt:3");
    press("<esc>");
    // A pattern that isn't right yet.
    press("<space>/(x");
    rest();
    check(picker.fitting == 0 && ed.status_is_error);
    press(")");
    rest();
    check_text(listed(), "[sub/c.py:1]|sub/domain.c:1|sub/main.c:1|sub/deep/main.h:1");
    // Another one starts anew.
    press("<backspace><backspace><backspace>int");
    rest();
    check_text(listed(), "[b.c:1]");
    press("<backspace><backspace><backspace>");
    rest();
    check_text(listed(), "");
    press("<esc>");
    stop();
    // Enter goes to the line, all of it. C-o goes back.
    start();
    press("<space>/three<ret>");
    check_text(document_name(ed.view->doc), "a.txt");
    check_text(marked_text(), "one two\n#[three\n|]#four\n");
    press("ghn");
    check_text(marked_text(), "one two\n#[three|]#\nfour\n");
    // With nothing typed it looks for the last one.
    press("gg<space>/<ret>");
    rest();
    check_text(listed(), "[a.txt:2]");
    press("<ret>");
    check_text(marked_text(), "one two\n#[three\n|]#four\n");
    press("<C-o>");
    check_text(marked_text(), "#[o|]#ne two\nthree\nfour\n");
    press("<space>/int<C-v>");
    check_text(document_name(ed.view->doc), "b.c");
    check(ed.view->split->parent->side_by_side);
    // In the same file too, a pick ends select mode.
    press(":o a.txt<ret>ggv<space>/four<ret>k");
    check_text(marked_text(), "one two\nthre#[e|]#\nfour\n");
    // A link to a disk that isn't there is no reason to ask for it.
    if (disk_dead_link("sub/link")) {
        press("<space>/four");
        rest();
        check_text(listed(), "[a.txt:3]");
        press("<esc>");
        remove("sub/link");
    }
    // They are found again from another folder.
    press("<space>/four");
    rest();
    press("<esc>:cd sub<ret><space>'<ret>");
    check_text(marked_text(), "one two\nthree\n#[four\n|]#");
    stop();
}

static void pausing_a_search(void)
{
    // Closed at whatever moment, it lets go of the disk, and finds each once.
    bool was_done = false;
    for (int pieces = 0; !was_done && pieces < 200; pieces++) {
        start();
        press("<space>/x|o");
        while (editor_wants_ticks())
            editor_tick();
        for (int i = 0; i < pieces && picker_has_work(); i++)
            picker_work();
        was_done = !picker_has_work();
        press("<esc>");
        check(platform_rename("sub/deep", "moved") && platform_rename("moved", "sub/deep"));
        check(platform_rename("a.txt", "moved") && platform_rename("moved", "a.txt"));
        press("<space>'");
        rest();
        check_text(listed(), "[a.txt:1]|a.txt:3|sub/c.py:1|sub/domain.c:1|sub/main.c:1|sub/deep/main.h:1");
        stop();
    }
    check(was_done);
}

// ---- Symbols, jumps and commands

static void check_symbols(const char *name, const char *text, const char *want, int line)
{
    start();
    put_text(name, text);
    press(":o ");
    press(name);
    press("<ret><space>s");
    rest();
    check_same(listed(), want, __FILE__, line);
    stop();
}
#define symbols(name, text, want) check_symbols((name), (text), (want), __LINE__)

static void picking_symbols(void)
{
    symbols("b.c", "int main(void)\n{\n}\n", "[int main(void)]");
    symbols("b.c", "\nstruct a {\n    int b;\n};\n\nint c(int d,\n      int e)\n{\n    return 1;\n}\n", "[struct a]|int c(int d, int e)");
    symbols("b.c", "typedef struct {\n    int b;\n} Name;\n", "[struct Name]");
    symbols("b.c", "int x;\n", "");
    symbols("sub/c.py", "class A:\n    def b(self):\n        def c():\n            pass\n\ndef d():\n    pass\n", "[class A:]|def b(self):|def c():|def d():");
    start();
    press("<space>f<esc><space>s");
    check(!picker.is_open && ed.status_is_error);
    press(":set-language m68k<ret><space>s");
    check(!picker.is_open && ed.status_is_error);
    press("<space>'"); // the last one is still there
    check(picker.is_open);
    press("<esc>");
    put_text("b.c", "int a(void)\n{\n}\n\nint b(void)\n{\n}\n");
    press(":o b.c<ret><space>sint b<ret>");
    check_text(marked_text(), "int a(void)\n{\n}\n\n#[|int b(void)]#\n{\n}\n");
    press("<C-o>");
    check_text(marked_text(), "#[i|]#nt a(void)\n{\n}\n\nint b(void)\n{\n}\n");
    // They are listed anew, as the text may be another.
    press("x3d<space>'<C-u>");
    rest();
    check_text(listed(), "[int b(void)]");
    stop();
}

static void symbols_with_little_memory(void)
{
    // All are listed, or it says that they aren't.
    for (long nth = 1; nth < 40; nth++) {
        start();
        put_text("b.c", "/*\n*/ int a(void)\n{\n}\n\nint b(void)\n{\n}\n");
        press(":o b.c<ret>");
        mem_fail_at = nth;
        press("<space>s");
        rest();
        mem_fail_at = 0;
        check((picker.is_open && picker.fitting == 2) || ed.status_is_error);
        stop();
    }
}

static void picking_jumps(void)
{
    start();
    press("<space>j");
    check_text(listed(), "");
    press("<esc>:o a.txt<ret>w<C-s>j<C-s>:o b.c<ret><space>j");
    check_text(listed(), "[a.txt:2 e]|a.txt:1 one ");
    press("<down><ret>");
    check_text(marked_text(), "#[one |]#two\nthree\nfour\n");
    press("<C-o>");
    check_text(document_name(ed.view->doc), "b.c");
    stop();
    start();
    press(":o a.txt<ret>w<C-s>gev<space>j<ret>l");
    check_text(marked_text(), "one #[t|]#wo\nthree\nfour\n");
    press("<C-o>");
    check_text(marked_text(), "one two\nthree\n#[f|]#our\n");
    stop();
    // The one that is picked may be the oldest of a full list.
    start();
    press(":o a.txt<ret>");
    for (int i = 0; i < 40; i++)
        press(i % 2 ? "ggw<C-s>" : "ge<C-s>");
    press(":o b.c<ret><space>j<end><ret>");
    check_text(document_name(ed.view->doc), "a.txt");
    stop();
}

static void picking_commands(void)
{
    start();
    press(":o a.txt<ret><space>?");
    check(picker.count > 200);
    press("goto last line");
    PickerItem item = picker_item(0);
    check_text(item.name, "Goto last line");
    check_text(item.more, "ge");
    press("<ret>");
    check_text(marked_text(), "one two\nthree\n#[f|]#our\n");
    press("<space>?open file picker");
    check_text(picker_item(0).more, "<space>f <space>F");
    press("<ret>");
    rest();
    check(picker.is_open && picker.fitting == 7);
    press("<esc><space>?insert at start of line<ret>x<esc>");
    check_text(marked_text(), "one two\nthree\nx#[f|]#our\n");
    // Those that are typed run, or wait for their words.
    press("<space>?:new<ret>");
    check_text(document_name(ed.view->doc), "[scratch]");
    press("<space>?:goto<ret>");
    check(prompt.is_open);
    check_text(buf_string(&prompt.line), "goto ");
    press("<esc>");
    stop();
}

static Grid grid;

static void draw(void)
{
    grid_resize(&grid, ed.width, ed.height);
    render(&grid);
}

static void check_row(int y, const char *want, int line)
{
    char row[200];
    int len = 0;
    for (int x = 0; x < grid.width; x++) {
        row[x] = grid.cells[y * grid.width + x].c;
        if (row[x] != ' ')
            len = x + 1;
    }
    row[len] = '\0';
    check_same(row, want, __FILE__, line);
}
#define row_is(y, want) check_row((y), (want), __LINE__)

static bool is_reversed(int x, int y)
{
    return grid.cells[y * grid.width + x].bg == theme.styles[UI_TEXT].fg;
}

static void drawing(void)
{
    start();
    press("<space>f");
    draw();
    row_is(1, "|                               0/0... ||                                      |");
    rest();
    draw();
    row_is(0, "+--------------------------------------++--------------------------------------+");
    row_is(1, "|                                  7/7 || one two                              |");
    row_is(2, "|--------------------------------------|| three                                |");
    row_is(3, "|> a.txt                               || four                                 |");
    row_is(4, "|  b.c                                 ||                                      |");
    row_is(12, "+--------------------------------------++--------------------------------------+");
    check(is_reversed(5, 3) && is_reversed(38, 3) && !is_reversed(5, 4) && !is_reversed(39, 3) && !is_reversed(42, 1));
    press("zero");
    rest();
    draw();
    row_is(1, "| zero                             1/7 || No text                              |");
    press("<C-t>");
    draw();
    row_is(3, "|> sub/deep/zero                                                               |");
    // It stays without until the next C-t.
    press("<esc><space>f<C-t>");
    rest();
    draw();
    row_is(1, "|                                  7/7 || one two                              |");
    // No room for both.
    editor_resize(71, 9);
    draw();
    row_is(3, "|> a.txt                                                              |");
    row_is(7, "+---------------------------------------------------------------------+");
    press("<C-d>");
    draw();
    row_is(3, "|> sub/main.c                                                         |");
    editor_resize(80, 9);
    rest();
    draw();
    row_is(1, "|                                  7/7 || x = 1                                |");
    editor_resize(14, 9);
    press("<end>");
    draw();
    row_is(4, "|  .../main.h|");
    row_is(5, "|> ...ep/zero|");
    // Too small for anything, and it still draws.
    for (int width = 1; width < 12; width++)
        for (int height = 2; height < 9; height++) {
            editor_resize(width, height);
            draw();
        }
    stop();
    // The buffer picker shows where its cursor is.
    start();
    press(":o a.txt<ret>jj<space>b");
    draw();
    row_is(3, "|> a.txt  *                            || four                                 |");
    check(is_reversed(5, 3));
    check(grid.cells[3 * grid.width + 42].bg != grid.cells[2 * grid.width + 42].bg);
    press("<esc><space>esub<ret>");
    draw();
    check(strstr(picker.heading, "sub/"));
    row_is(4, "|> ../                                 ||                                      |");
    stop();
    grid_free(&grid);
}

static void big_files(void)
{
    start();
    // Only the first of it is read.
    FILE *file = fopen("a.txt", "wb");
    for (int i = 0; i < 20000; i++)
        fprintf(file, "line %d of many\n", i);
    fclose(file);
    press("<space>f");
    rest();
    const View *view = preview_view();
    check(view && text_len(&view->doc->text) >= 4096 && text_len(&view->doc->text) <= 16384);
    // It isn't read for one that is gone past before a rest.
    press("<down><down>");
    check(!preview_view());
    platform_read_fails = true;
    rest();
    platform_read_fails = false;
    check(!preview_view());
    check_text(preview_note(), "It can't be read");
    stop();
}

// Looks for more until the list has so many of them.
static void work_until(long count)
{
    while (picker.count < count && picker_has_work())
        picker_work();
}

static void better_ones_come_later(void)
{
    start();
    put_text("aomain", "worse\n");
    put_text("bomain", "worse\n");
    put_text("sub/main.c", "better\n");
    // The one that was chosen stays that.
    press("<space>f");
    work_until(4);
    press("main<down>");
    check_text(listed(), "aomain|[bomain]");
    rest();
    check_text(listed(), "sub/main.c|sub/deep/main.h|aomain|[bomain]|sub/domain.c");
    // One that takes the first place is shown beside it, though the rest was over.
    press("<esc><space>f");
    work_until(4);
    press("main");
    while (editor_wants_ticks())
        editor_tick();
    while (picker_has_work())
        picker_work();
    rest();
    check(preview_view() && text_at(&preview_view()->doc->text, 0) == 'b');
    stop();
    remove(FOLDER "/aomain");
    remove(FOLDER "/bomain");
}

static void many_files(void)
{
    char name[40];
    start();
    for (int i = 0; i < 400; i++) {
        sprintf(name, "sub/f%03d", (i * 7) % 400);
        put_text(name, "");
    }
    press("<space>f");
    int drawn = 0;
    while (picker_has_work())
        drawn += picker_work();
    // It isn't drawn for each piece.
    check(drawn > 2 && drawn < 20);
    check(picker.count == 407 && strcmp(picker_item(100).name, "sub/f096") == 0);
    // The one that was chosen stays that while better ones are found.
    press("0<down><down><down>");
    PickerItem chosen = picker_item(picker.chosen);
    rest();
    check_text(picker_item(picker.chosen).name, chosen.name);
    // After a key, the next one that fits is drawn.
    press("<esc><space>f");
    work_until(300);
    press("f39");
    long before = picker.fitting;
    bool was_drawn = false;
    while (picker.fitting == before)
        was_drawn = picker_work();
    check(before < picker_rows() && was_drawn);
    // It comes back to the same place, however far down.
    press("<esc><space>esub<ret>");
    rest();
    press("<end><up><A-ret>");
    rest();
    check_text(picker_item(picker.chosen).name, "f399");
    press("<esc><space>'");
    rest();
    check_text(picker_item(picker.chosen).name, "f399");
    press("<esc>");
    for (int i = 0; i < 400; i++) {
        sprintf(name, "sub/f%03d", i);
        remove(name);
    }
    stop();
}

static void little_memory(void)
{
    static const char *const keys[] = {"<space>f", "<space>fmain", "<space>e", "<space>esub<ret>", ":o a.txt<ret><space>b", "<space>fmain.h<ret>",
        "<space>/x|o", "<space>/x<ret>", ":o b.c<ret><space>s", ":o a.txt<ret><space>j<ret>", "<space>?"};
    for (unsigned i = 0; i < sizeof keys / sizeof *keys; i++)
        for (long nth = 1; nth < 60; nth++) {
            start();
            mem_fail_at = nth;
            press(keys[i]);
            rest();
            mem_fail_at = 0;
            press("<esc><esc><space>f");
            rest();
            check(picker.count == 7);
            stop();
        }
}

void tests(void)
{
    listing_files();
    moving();
    picking();
    letting_go();
    typing_ahead();
    changing_folder();
    round_in_circles();
    exploring();
    buffers();
    searching();
    searching_long_files();
    searching_step_by_step();
    pausing_a_search();
    picking_symbols();
    symbols_with_little_memory();
    picking_jumps();
    picking_commands();
    drawing();
    big_files();
    better_ones_come_later();
    many_files();
    little_memory();
}
