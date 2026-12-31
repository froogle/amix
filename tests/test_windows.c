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
    check_splits("<C-w>v<C-w>s<C-w>t", "0,0 40x23 41,0 19x23 61,0 20x23*");
    check_splits("<C-w>t", "0,0 81x23*");
    // Only as many as there is room for.
    check_splits("<C-w>v<C-w>v<C-w>v<C-w>v<C-w>v<C-w>v<C-w>v", "0,0 10x23 11,0 10x23 22,0 10x23 33,0 10x23 44,0 10x23 55,0 10x23 66,0 15x23*");
}

static void moving_between_splits(void)
{
    check_splits("<C-w>v<C-w>h", "0,0 40x23* 41,0 40x23");
    check_splits("<C-w>v<C-w>h<C-w>h", "0,0 40x23* 41,0 40x23");
    check_splits("<C-w>v<C-w>w", "0,0 40x23* 41,0 40x23");
    check_splits("<C-w>s<C-w>v<C-w>k", "0,0 81x11* 0,12 40x11 41,12 40x11");
    check_splits("<C-w>s<C-w>v<C-w>k<C-w>v<C-w>j", "0,0 40x11 41,0 40x11 0,12 40x11 41,12 40x11*");
    check_splits("<C-w>s<C-w>v<C-w>k<C-w>v<C-w>h<C-w>j", "0,0 40x11 41,0 40x11 0,12 40x11* 41,12 40x11");
    check_splits("<C-w>v<C-w>H", "0,0 40x23* 41,0 40x23");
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
            check(!failed || (splits == 1 && count_documents() == 2 && ed.status_is_error));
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
    when_memory_runs_out();
}
