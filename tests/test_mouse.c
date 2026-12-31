// The mouse and the clipboard.
#include <string.h>

#include "buffers.h"
#include "platform.h"
#include "splits.h"
#include "typing.h"

static void pressing_and_dragging(void)
{
    open_marked("#[o|]#ne two\n\tthree\nend");
    editor_press(4, 0, false);
    check_text(marked_text(), "one #[t|]#wo\n\tthree\nend");
    editor_drag(1, 1);
    check_text(marked_text(), "one #[two\n\t|]#three\nend");
    editor_drag(1, 0);
    check_text(marked_text(), "o#[|ne t]#wo\n\tthree\nend");
    editor_press(30, 0, false); // past the end of the row
    check_text(marked_text(), "one two#[\n|]#\tthree\nend");
    editor_press(1, 9, false); // below the text
    check_text(marked_text(), "one two\n\tthree\ne#[n|]#d");
    editor_press(0, 0, true);
    check_text(marked_text(), "#[o|]#ne two\n\tthree\ne#(n|)#d");
    editor_press(2, 10, false); // the status line
    check_text(marked_text(), "#[o|]#ne two\n\tthree\ne#(n|)#d");
    editor_press(500, 500, false);
    editor_press(-3, -3, false);
    editor_drag(-3, -3);
    check_text(marked_text(), "#[o|]#ne two\n\tthree\ne#(n|)#d");
    press("v");
    editor_press(2, 0, false);
    check_text(marked_text(), "#[one|]# two\n\tthree\nend");
    close_editor();
}

static void typing_where_the_mouse_went(void)
{
    open_marked("#[a|]#b\ncd");
    press("i");
    editor_press(1, 1, false);
    press("x<esc>u");
    check_text(marked_text(), "ab\nc#[d|]#");
    close_editor();
}

static void with_line_numbers_and_wrapping(void)
{
    open_marked("#[a|]# word that wraps around and around at the edge");
    ed.settings.line_numbers = LINE_NUMBERS_ABSOLUTE;
    editor_press(3, 0, false); // on the line number
    check(range_cursor(current_text(), selection_primary(&ed.view->selection)) == 0);
    editor_press(7, 0, false);
    check(range_cursor(current_text(), selection_primary(&ed.view->selection)) == 2);
    ed.settings.soft_wrap = true;
    editor_press(9, 1, false);
    check(text_at(current_text(), range_cursor(current_text(), selection_primary(&ed.view->selection))) == 'o');
    close_editor();
}

static void in_another_split(void)
{
    open_marked("#[a|]#\nb\nc");
    editor_resize(81, 25);
    press("<C-w>v");
    View *right = ed.view;
    editor_press(0, 2, false);
    check(ed.view != right);
    check_text(marked_text(), "a\nb\n#[c|]#");
    editor_drag(50, 0); // out of the split it began in
    check_text(marked_text(), "a\nb\n#[c|]#");
    close_editor();
}

static void the_wheel(void)
{
    open_marked("#[1|]#\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22");
    ed.settings.scrolloff = 0;
    editor_wheel(0, 0, 3);
    check_text(marked_text(), "1\n2\n3\n#[4|]#\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20\n21\n22");
    editor_wheel(0, 0, -30);
    check(ed.view->top == 0);
    editor_resize(81, 12);
    press("<C-w>v");
    View *right = ed.view;
    editor_wheel(0, 0, 3); // the split under the pointer
    check(ed.view == right && right->top == 0 && first_split()->view->top > 0);
    close_editor();
}

static void the_clipboard(void)
{
    check_keys("#[one|]# #(two|)#", " y", "#[one|]# #(two|)#");
    Buf text = {0};
    check(platform_clipboard_read(&text));
    check_text(buf_string(&text), "one\ntwo");
    buf_free(&text);
    // Each selection gets its own back.
    check_keys("#[one|]# #(two|)#", " y P", "#[one|]#one #(two|)#two");
    check_keys("#[one|]# #(two|)#", " Y p", "one#[one|]# two#(one|)#");
    check_keys("#[one|]# #(two|)#", "\"*y\"*p", "one#[one|]# two#(two|)#");
    // Another program copies something.
    open_marked("#[a|]#b");
    press(" y");
    platform_clipboard_write("new", 3);
    press(" R");
    check_text(marked_text(), "#[new|]#b");
    close_editor();
}

void tests(void)
{
    pressing_and_dragging();
    typing_where_the_mouse_went();
    with_line_numbers_and_wrapping();
    in_another_split();
    the_wheel();
    the_clipboard();
}
