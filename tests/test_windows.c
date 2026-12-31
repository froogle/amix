// Splits and buffers.
#include <string.h>

#include "buffers.h"
#include "splits.h"
#include "typing.h"

// Where each split is, in reading order, the one with the keyboard starred.
static const char *layout(void)
{
    static Buf text;
    buf_clear(&text);
    for (Split *split = first_split(); split; split = next_split(split)) {
        const View *view = split->view;
        buf_printf(&text, "%s%d,%d %dx%d", text.len ? " " : "", view->x, view->y, view->width, view->height);
        if (view == ed.view)
            buf_add_char(&text, '*');
    }
    return buf_string(&text);
}

static void check_layout(const char *keys, const char *want, int line)
{
    editor_init(81, 25);
    press(keys);
    check_same(layout(), want, __FILE__, line);
    editor_free();
}
#define check_splits(keys, want) check_layout((keys), (want), __LINE__)

static void splitting(void)
{
    check_splits("", "0,0 81x23*");
    check_splits("<C-w>v", "0,0 40x23 41,0 40x23*");
    check_splits("<C-w>s", "0,0 81x11 0,12 81x11*");
    check_splits(" wv", "0,0 40x23 41,0 40x23*");
    check_splits("<C-w>v<C-w>v", "0,0 26x23 27,0 26x23 54,0 27x23*");
    check_splits("<C-w>v<C-w>s", "0,0 40x23 41,0 40x11 41,12 40x11*");
    check_splits("<C-w>v<C-w>s<C-w>t", "0,0 40x23 41,0 20x23 62,0 19x23*");
    check_splits("<C-w>t", "0,0 81x23*");
    // Only as many as there is room for.
    check_splits("<C-w>v<C-w>v<C-w>v<C-w>v<C-w>v<C-w>v<C-w>v", "0,0 10x23 11,0 10x23 22,0 10x23 33,0 10x23 44,0 10x23 55,0 10x23 66,0 15x23*");
    check_splits("<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s<C-w>s", "0,0 81x1 0,2 81x1 0,4 81x1 0,6 81x1 0,8 81x1 0,10 81x1 0,12 81x1 0,14 81x1 0,16 81x1 0,18 81x1 0,20 81x1 0,22 81x1*");
}

static void moving_between_splits(void)
{
    check_splits("<C-w>v<C-w>h", "0,0 40x23* 41,0 40x23");
    check_splits("<C-w>v<C-w>h<C-w>h", "0,0 40x23* 41,0 40x23");
    check_splits("<C-w>v<C-w>w", "0,0 40x23* 41,0 40x23");
    check_splits("<C-w>s<C-w>v<C-w>k", "0,0 81x11* 0,12 40x11 41,12 40x11");
    check_splits("<C-w>s<C-w>v<C-w>k<C-w>v<C-w>j", "0,0 40x11 41,0 40x11 0,12 40x11 41,12 40x11*");
    check_splits("<C-w>s<C-w>v<C-w>k<C-w>v<C-w>h<C-w>j", "0,0 40x11 41,0 40x11 0,12 40x11* 41,12 40x11");
    check_splits("<C-w>v<C-w>h<C-w>l", "0,0 40x23 41,0 40x23*");
    check_splits("<C-w>v<C-w>ns", "0,0 40x23 41,0 40x11 41,12 40x11*");
}

static void closing_splits(void)
{
    check_splits("<C-w>v<C-w>q", "0,0 81x23*");
    check_splits("<C-w>v<C-w>s<C-w>q", "0,0 40x23 41,0 40x23*");
    check_splits("<C-w>v<C-w>s<C-w>h<C-w>q", "0,0 81x11 0,12 81x11*");
    check_splits("<C-w>v<C-w>s<C-w>v<C-w>o", "0,0 81x23*");
}

static void quitting(void)
{
    editor_init(80, 25);
    press("<C-w>v<C-w>q");
    check(!ed.quit);
    press("ix<esc><C-w>q");
    check(!ed.quit);
    check_text(buf_string(&ed.status), "1 unsaved buffer remaining: [scratch]");
    press("u<C-w>q");
    check(ed.quit);
    // With nothing unsaved here, it shows the buffer that is.
    ed.quit = false;
    add_document("two", 3);
    press("ix<esc>gn<C-w>q");
    check(!ed.quit && ed.view->doc == ed.documents);
    check_text(buf_string(&ed.status), "1 unsaved buffer remaining: [scratch]");
    editor_free();
}

static void one_buffer_in_two_splits(void)
{
    open_marked("a\nb\n#[c|]#");
    editor_resize(80, 25);
    press("<C-w>v");
    check_text(marked_text(), "a\nb\n#[c|]#");
    press("ggox<esc><C-w>w");
    check_text(marked_text(), "a\nx\nb\n#[c|]#");
    press("<C-w>qix<esc>");
    check_text(marked_text(), "a\nxx#[|\n]#b\nc");
    close_editor();
}

// Three splits, each with its own buffer: "one" on the left, "two" above "three".
static void open_three(void)
{
    open_marked("#[o|]#ne");
    add_document("two", 3);
    add_document("three", 5);
    editor_resize(81, 25);
    press("<C-w>vgn<C-w>sgn");
}

// The first letter of each split's text, the one with the keyboard starred.
static void check_swap(const char *keys, const char *want, int line)
{
    static Buf text;
    open_three();
    press(keys);
    buf_clear(&text);
    for (Split *split = first_split(); split; split = next_split(split)) {
        check(split->view->split == split);
        buf_printf(&text, "%c%s", text_at(&split->view->doc->text, 1), split->view == ed.view ? "*" : "");
    }
    check_same(buf_string(&text), want, __FILE__, line);
    close_editor();
}
#define check_swapped(keys, want) check_swap((keys), (want), __LINE__)

static void swapping_splits(void)
{
    check_swapped("", "nwh*");
    check_swapped("<C-w>K", "nh*w");
    check_swapped("<C-w>k<C-w>J", "nhw*");
    check_swapped("<C-w>H", "h*wn");
    check_swapped("<C-w>h<C-w>L", "wn*h");
    check_swapped("<C-w>J<C-w>L", "nwh*"); // nothing there
}

static void a_new_split_remembers(void)
{
    open_marked("#[o|]#ne");
    add_document("two", 3);
    editor_resize(81, 25);
    press("iX<esc>gn<C-w>vga");
    check_text(marked_text(), "#[X|]#one");
    press("ga<C-w>sgm");
    check_text(marked_text(), "#[X|]#one");
    close_editor();

    // It shows the same rows and columns.
    open_marked("a\na\na\na\na\na\na\na\na\na\na\na\na\na\na\n123456789 123456789 123456789 12345#[6|]#");
    editor_resize(24, 12);
    press("hl");
    View *old = ed.view;
    long top = old->top, left = old->left;
    check(top > 0 && left > 0);
    press("<C-w>s");
    check(ed.view != old && ed.view->left == left);
    close_editor();
}

static void select_mode_and_splits(void)
{
    open_marked("#[a|]#");
    editor_resize(81, 25);
    press("v<C-w>w");
    check(ed.mode == MODE_SELECT); // there is no other split
    press("<C-w>vv<C-w>w");
    check(ed.mode == MODE_NORMAL);
    close_editor();
}

static int count_documents(void)
{
    int count = 0;
    for (const Document *doc = ed.documents; doc; doc = doc->next)
        count++;
    return count;
}

static void going_between_buffers(void)
{
    open_marked("on#[e|]#");
    check(count_documents() == 1); // the empty one it started with is gone
    Document *two = add_document("two", 3);
    add_document("three", 5);
    press("gn");
    check_text(marked_text(), "#[t|]#wo");
    press("ll2gn");
    check_text(marked_text(), "on#[e|]#");
    press("ga");
    check_text(marked_text(), "tw#[o|]#");
    press("gpgp");
    check_text(marked_text(), "#[t|]#hree");
    press("2gp2gp2gp");
    check_text(marked_text(), "#[t|]#hree");
    press("2gp");
    check_text(marked_text(), "on#[e|]#");
    press("gp");
    press("gm");
    check_text(buf_string(&ed.status), "no last modified buffer");
    press("dgpdgm");
    check_text(marked_text(), "#[h|]#ree");
    remove_document(two);
    press("v");
    press("gm");
    check_text(buf_string(&ed.status), "no last modified buffer");
    press("gn");
    check(ed.mode == MODE_NORMAL);
    check_text(marked_text(), "on#[e|]#");
    close_editor();
}

// Only a buffer without a name, text or history is thrown away when left.
static void which_buffers_are_dropped(void)
{
    open_marked("#[a|]#");
    editor_resize(81, 25);
    Document *named = add_document("", 0);
    buf_add_string(&named->path, "name");
    press("gngn");
    check(count_documents() == 2);
    add_document("", 0);
    press("gpix<esc>dgn");
    check(count_documents() == 3);
    press("<C-w>nv<C-w>vgn"); // the scratch buffer is still in the other split
    check(count_documents() == 4);
    close_editor();
}

static void names_in_the_current_folder(void)
{
    editor_init(80, 25);
    static const char *const cases[][3] = {{"Work:", "Work:a", "a"}, {"Work:src", "Work:src/a", "a"}, {"Work:src", "Work:srcs", "Work:srcs"}, {"Work:", "Work:", "Work:"}};
    for (int i = 0; i < 4; i++) {
        buf_clear(&ed.folder);
        buf_add_string(&ed.folder, cases[i][0]);
        buf_clear(&ed.view->doc->path);
        buf_add_string(&ed.view->doc->path, cases[i][1]);
        buf_string(&ed.view->doc->path);
        check_text(document_name(ed.view->doc), cases[i][2]);
    }
    editor_free();
}

static void new_scratch_buffers(void)
{
    open_marked("#[a|]#");
    editor_resize(80, 25);
    press("<C-w>nv");
    check_text(marked_text(), "#[|]#");
    check(count_documents() == 2);
    press("gn");
    check(count_documents() == 1); // it was never used
    close_editor();
}

static void jumping_back(void)
{
    check_keys("#[a|]#\nb\nc\nd", "gej<C-o>", "#[a|]#\nb\nc\nd");
    check_keys("#[a|]#\nb\nc\nd", "<C-o><C-i>", "#[a|]#\nb\nc\nd");
    check_keys("#[a|]#\nb\nc\nd", "2G4G<C-o>", "a\n#[b|]#\nc\nd");
    check_keys("#[a|]#\nb\nc\nd", "2G4G2<C-o>", "#[a|]#\nb\nc\nd");
    check_keys("#[a|]#\nb\nc\nd", "2G4G3<C-o>", "a\nb\nc\n#[d|]#");
    check_keys("#[a|]#\nb\nc\nd", "2G4G2<C-o><tab>", "a\n#[b|]#\nc\nd");
    check_keys("#[a|]#\nb\nc\nd", "2G4G<C-o><C-o>2<C-i>", "a\nb\nc\n#[d|]#");
    // A jump from the middle forgets those that were after it.
    check_keys("#[a|]#\nb\nc\nd", "2G4G<C-o>gg<C-i>", "#[a|]#\nb\nc\nd");
    // The same place isn't kept twice, and the one we are at is skipped.
    check_keys("#[a|]#\nb\nc\nd", "2G<C-s><C-s>4G<C-o><C-o>", "#[a|]#\nb\nc\nd");
    check_keys("#[a|]#\nb\nc\nd", "2G<C-s><C-o>", "#[a|]#\nb\nc\nd");
    check_keys("#[a|]#\nb\nc\nd", "2G4G<C-o><C-w>v<C-i>", "a\nb\nc\n#[d|]#");
    check_keys("#[a|]#\nb\nc\nd", "/d<ret><C-o>", "#[a|]#\nb\nc\nd");
    // Several selections come back, and they move with the text.
    check_keys("#[a|]#\nb\nc", "C<C-s>,geggOx<esc>3<C-o>", "x\n#(a|)#\n#[b|]#\nc");
    // It keeps the last 30.
    open_marked("#[1|]#\n2\n3\n4\n");
    for (int i = 0; i < 40; i++)
        press(i % 2 ? "2G" : "3G");
    press("4G");
    for (int i = 0; i < 40; i++)
        press("<C-o>");
    check(ed.view->split->jumps.count == MAX_JUMPS && ed.view->split->jumps.at == 0);
    close_editor();
    open_marked("#[1|]#\n2\n3\n4\n5");
    for (int i = 0; i < 40; i++)
        press(i % 2 ? "2G" : "3G");
    press("4G5G2<C-o>");
    check_text(marked_text(), "1\n#[2|]#\n3\n4\n5");
    close_editor();
}

static void jumping_to_another_buffer(void)
{
    open_marked("#[a|]#");
    add_document("b", 1);
    press("gn<C-o>");
    check_text(marked_text(), "#[a|]#");
    press("ob<esc>gg2G<C-w>nv<C-o>");
    check_text(marked_text(), "#[|]#");
    close_editor();
    open_marked("a\n#[b|]#");
    add_document("two\nlines", 9);
    editor_resize(80, 25);
    press("gnj<C-o>");
    check_text(marked_text(), "a\n#[b|]#");
    press("<C-i>");
    check_text(marked_text(), "two\n#[l|]#ines");
    // A new split goes back to the same places, and then has its own.
    press("<C-w>v<C-o>");
    check_text(marked_text(), "a\n#[b|]#");
    press("<C-w>w");
    check_text(marked_text(), "two\n#[l|]#ines");
    press("<C-w>x");
    // Places in a buffer that is gone are forgotten.
    remove_document(ed.documents == ed.view->doc ? ed.documents->next : ed.documents);
    press("<C-w>o<C-o>");
    check(ed.view->split->jumps.count <= 1);
    close_editor();
}

static void when_memory_runs_out(void)
{
    static const char *const keys[] = {"<C-w>v", "<C-w>nv", "gn"};
    for (int i = 0; i < 3; i++)
        for (long nth = 1; nth < 12; nth++) {
            editor_init(80, 25);
            press("ix<esc>");
            add_document("b", 1);
            mem_fail_at = nth;
            press(keys[i]);
            bool failed = mem_fail_at == 0;
            mem_fail_at = 0;
            int splits = 0;
            for (Split *split = first_split(); split; split = next_split(split))
                splits++;
            check(!failed || ed.status_is_error);
            // When only the place we came from is lost, the rest still happens.
            check(!failed || (splits == 1 && count_documents() == 2) || (splits == 2 && count_documents() == 3));
            press("<C-w>o");
            editor_free();
        }
    for (long nth = 1; nth < 12; nth++) {
        mem_fail_at = nth;
        editor_init(80, 25);
        mem_fail_at = 0;
        editor_free();
    }
}

void tests(void)
{
    splitting();
    moving_between_splits();
    closing_splits();
    quitting();
    one_buffer_in_two_splits();
    going_between_buffers();
    new_scratch_buffers();
    swapping_splits();
    a_new_split_remembers();
    select_mode_and_splits();
    which_buffers_are_dropped();
    names_in_the_current_folder();
    jumping_back();
    jumping_to_another_buffer();
    when_memory_runs_out();
}
