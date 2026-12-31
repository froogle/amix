// Searching, picking selections by a pattern, and the line it is typed on.
#include <string.h>

#include "buffers.h"
#include "failing.h"
#include "prompt.h"
#include "registers.h"
#include "render.h"
#include "splits.h"
#include "typing.h"

static void check_message(const char *before, const char *keys, const char *message, int line)
{
    open_marked(before);
    press(keys);
    check_same(buf_string(&ed.status), message, __FILE__, line);
    close_editor();
}
#define check_says(before, keys, message) check_message(before, keys, message, __LINE__)

static void searching(void)
{
    check_keys("#[a|]#b ab ab", "/ab<ret>", "ab #[ab|]# ab");
    check_keys("#[a|]#b ab ab", "/ab<ret>n", "ab ab #[ab|]#");
    check_keys("#[a|]#b ab ab", "/ab<ret>nn", "#[ab|]# ab ab");
    check_keys("#[a|]#b ab ab ab", "/ab<ret>2n", "ab ab ab #[ab|]#");
    check_keys("#[a|]#b ab ab", "/ab<ret>N", "#[ab|]# ab ab");
    check_keys("ab ab a#[b|]#", "?ab<ret>", "ab #[ab|]# ab");
    check_keys("#[a|]#b ab ab", "?ab<ret>", "ab ab #[ab|]#");
    check_keys("ab\nab a#[b|]#", "?ab<ret>nN", "ab\n#[ab|]# ab");
    check_keys("#[a|]#bc", "/x<ret>", "#[a|]#bc");
    check_keys("#[|a]#b ab", "/ab<ret>", "ab #[|ab]#");
    check_keys("#[|]#", "/a<ret>?a<ret>nN", "#[|]#");
    check_says("#[a|]# a", "/a<ret>n", "Wrapped around document");
    check_says("#[a|]# a", "/a<ret>", "");
    check_says("#[a|]#", "/x<ret>", "No more matches");
    check_says("#[a|]#", "/x<ret>n", "No more matches");
    check_says("#[a|]#", "n", "");
}

static void backward_over_lines(void)
{
    // What crosses lines is found another way than what doesn't.
    check_keys("a\nb a\nb #[c|]#", "?a\\nb<ret>", "a\nb #[a\nb|]# c");
    check_keys("a\nb a\nb #[c|]#", "?a\\nb<ret>nn", "a\nb #[a\nb|]# c");
    check_keys("aa aa\nc\n\n#[c|]#", "?a+<ret>", "aa #[aa|]#\nc\n\nc");
    check_keys("a\r\nb\r\n#[c|]#", "?$<ret>", "a\r\nb#[\r\n|]#c");
}

static void small_and_capital(void)
{
    check_keys("#[x|]# AB Ab ab", "/ab<ret>", "x #[AB|]# Ab ab");
    check_keys("#[x|]# AB Ab ab", "/Ab<ret>", "x AB #[Ab|]# ab");
    check_keys("#[x|]# \xe9 \xc9", "/\xc9<ret>", "x \xe9 #[\xc9|]#");
}

static void several_selections(void)
{
    check_keys("#(a|)# #[a|]# b", "/b<ret>", "#(a|)# a #[b|]#");
    check_keys("#[a|]# b b", "v/b<ret>", "#(a|)# #[b|]# b");
    check_keys("#[a|]# b b", "v/b<ret>n", "#(a|)# #(b|)# #[b|]#");
}

static void searching_for_the_selection(void)
{
    check_keys("#[a|]#b a ab", "*n", "ab #[a|]# ab");
    check_keys("#[ab|]# abc ab", "*n", "ab abc #[ab|]#");
    check_keys("#[ab|]# abc ab", "<A-*>n", "ab #[ab|]#c ab");
    check_keys("#[a.b|]# acb a.b", "*n", "a.b acb #[a.b|]#");
    check_keys("#[a|]# #(b|)# b", "*,n", "a #[b|]# b");
    check_keys("#[a+b|]# aab a+b", "*n", "a+b aab #[a+b|]#");
    check_keys("a#[b|]# ab b", "*n", "ab a#[b|]# b");
    check_keys("#[a|]#b ab a", "*n", "ab #[a|]#b a");
    check_keys("#[a|]# x a", "/x<ret>gg\"a*n", "a x #[a|]#");
    check_says("#[a|]# #(b|)# #(b|)#", "*", "register '/' set to '\\ba\\b|\\bb\\b'");
    check_keys("#[ab|]# x ab", "\"a*/x<ret>\"an", "ab x #[ab|]#");
    // n goes on with the register that was used last.
    check_keys("#[a|]#b x ab", "/x<ret>\"a/ab<ret>n", "#[ab|]# x ab");
    Buf big = {0};
    for (int i = 0; i < 5000; i++)
        buf_add_char(&big, 'a');
    open_marked(buf_string(&big));
    press("%*");
    check_text(buf_string(&ed.status), "Too much is selected to search for");
    close_editor();
    buf_free(&big);
}

static void selecting(void)
{
    check_keys("#[ab ab|]# ab", "sab<ret>", "#[ab|]# #(ab|)# ab");
    check_keys("#[a|]#b\ncd", "%s^<ret>", "#[a|]#b\n#(c|)#d");
    check_keys("#[ab|]# ab", "sb$<ret>", "#[ab|]# ab");
    check_keys("#[ab|]#\ncd", "s$<ret>", "#[ab|]#\ncd");
    check_says("#[ab|]#", "sx<ret>", "nothing selected");
    check_keys("#[a b  c|]#", "S <ret>", "#[a|]# #(b|)# #( |)##(c|)#");
    check_keys("#[a, b|]##(, c|)#", "S, <ret>", "#[a|]#, #(b|)##(,|)# #(c|)#");
    check_keys("#[ab|]# #(cd|)# #(ae|)#", "Ka<ret>", "#[ab|]# cd #(ae|)#");
    check_keys("#[ab|]# #(cd|)# #(ae|)#", "<A-K>a<ret>", "ab #[cd|]# ae");
    check_says("#[ab|]#", "Kx<ret>", "no selections remaining");
    check_keys("#[ab|]#", "Kx<ret>", "#[ab|]#");
}

static void bad_patterns(void)
{
    check_says("#[a|]#b", "/(b<ret>", "Bad pattern: a ) is missing");
    check_says("#[a|]#b", "/(b<ret>n", "Bad pattern: a ) is missing");
    check_keys("#[a|]#b", "/(b<ret>", "#[a|]#b");
}

static void editing_the_line(void)
{
    static const struct {
        const char *keys, *line;
    } cases[] = {
        {"ab<left>c", "acb"},
        {"ab<C-b><C-b>c<C-f>d", "cadb"},
        {"ab<C-a>c<C-e>d", "cabd"},
        {"ab<home>c<end>d", "cabd"},
        {"abc<left><backspace>", "ac"},
        {"ab<C-h><C-h><C-h>c", "c"},
        {"ab<home><del>", "b"},
        {"ab<C-d>", "ab"},
        {"ab cd ef<A-b>x", "ab cd xef"},
        {"ab cd ef<A-b><A-b><A-f>x", "ab cd xef"},
        {"ab cd <C-w>x", "ab x"},
        {"ab/cd<C-w>x", "ab/x"},
        {"ab:cd<home><A-f>x", "ab:xcd"},
        {"ab cd<home><A-d>", "cd"},
        {"ab cd<left><C-u>", "d"},
        {"ab cd<left><C-k>", "ab c"},
        {"x<C-s>", "xword"},
        {"x<C-r>a", "xreg"},
        {"x<C-r>b", "x"},
        {"x<C-r><esc>y", "xy"},
        {"12<A-x>", "12"},
        {"\xe9", "\xe9"},
    };
    for (unsigned i = 0; i < sizeof cases / sizeof *cases; i++) {
        open_marked("#[reg|]# word");
        press("\"ay/word<ret>/");
        press(cases[i].keys);
        check(prompt.is_open);
        check_text(buf_string(&prompt.line), cases[i].line);
        close_editor();
    }
}

static void no_word_under_the_cursor(void)
{
    open_marked("a#[ |]#b");
    press("/<C-s>x");
    check_text(buf_string(&prompt.line), "x");
    close_editor();
}

static void lines_entered_before(void)
{
    check_keys("#[x|]# a b", "/a<ret>/b<ret>gg/<up><up><ret>", "x #[a|]# b");
    check_keys("#[x|]# a b", "/a<ret>/b<ret>gg/<up><up><up><down><ret>", "x a #[b|]#");
    check_keys("#[x|]# a b", "/a<ret>/b<ret>gg/<down><ret>", "x #[a|]# b");
    // Nothing typed is the last one again.
    check_keys("#[x|]# a b", "/a<ret>/b<ret>gg/<ret>", "x a #[b|]#");
    check_keys("#[x|]# a", "/<ret>", "#[x|]# a");
    // The same again isn't kept twice.
    check_keys("#[x|]# a b", "/a<ret>/b<ret>/b<ret>gg/<up><up><ret>", "x #[a|]# b");
    open_marked("#[a|]#");
    char search[] = "/a0<ret>";
    for (int i = 0; i < 60; i++) {
        search[2] = '0' + i;
        press(search);
    }
    long len;
    check(values_count(register_get('/')) == 50);
    check(values_get(register_get('/'), 0, &len)[1] == '0' + 59);
    close_editor();
}

// ---- While it is being typed

static void live_preview(void)
{
    check_keys("#[x|]# a b", "/b", "x a #[b|]#");
    check_keys("#[x|]# a b", "/b<backspace>", "#[x|]# a b");
    check_keys("#[x|]# a b", "/a<backspace>b", "x a #[b|]#");
    check_keys("#[x|]# ab a", "/ab<backspace><esc>", "#[x|]# ab a");
    check_keys("#[x|]# ab", "/ab<C-c>", "#[x|]# ab");
    check_keys("#[x|]# ab", "/ab(", "#[x|]# ab");
    check_keys("#[x a|]#b", "sa|x", "#[x|]# #(a|)#b");
    check_keys("#[x a|]#b", "sy", "#[x a|]#b");
}

static void keep_working(void)
{
    while (editor_has_work())
        editor_work();
}

static void start_big(void)
{
    Buf text = {0};
    for (int i = 0; i < 20000; i++)
        buf_add_string(&text, "some words that go on and on\n");
    buf_add_string(&text, "needle");
    editor_init(40, 12);
    show_document(add_document(buf_string(&text), text.len));
    keep_working();
    buf_free(&text);
}

static bool found_the_needle(void)
{
    return range_from(selection_primary(&ed.view->selection)) == text_len(current_text()) - 6;
}

static void a_big_text(void)
{
    start_big();
    // The first piece is done at once, the rest when no key waits.
    press("/needl");
    check(editor_has_work() && !found_the_needle());
    long pieces = 0;
    for (; editor_has_work(); pieces++)
        check(editor_work() == !editor_has_work());
    check(pieces > 20 && found_the_needle());
    // In the middle, as it was out of sight.
    check(text_line_of(current_text(), ed.view->top) == 20000 - 4);
    // A key in between starts it again, and Enter finishes it.
    press("<esc>");
    check(range_from(selection_primary(&ed.view->selection)) == 0 && ed.view->top == 0);
    press("/nee");
    editor_work();
    press("dle");
    check(!found_the_needle());
    press("<ret>");
    check(found_the_needle() && !editor_has_work());
    // Esc drops a search that is still going on.
    press("gg/x+y<esc>");
    check(!editor_has_work());
    press("%s.");
    keep_working();
    check(ed.view->selection.count == 1);
    press("<ret>");
    check_text(buf_string(&ed.status), "Too many selections");
    check(ed.view->selection.count == 1);
    close_editor();
}

static void stopping_a_long_search(void)
{
    static const char *const keys[] = {"/needl.<ret>", "%s needle<ret>", "n"};
    for (int i = 0; i < 3; i++) {
        start_big();
        press("/needle<ret>gg");
        platform_escape_after = 5;
        press(keys[i]);
        // The Esc is used up, so it does nothing else.
        check(platform_escape_after == 0 && !platform_escape_waits);
        check(!found_the_needle() && !editor_has_work());
        check_text(buf_string(&ed.status), "Search stopped");
        close_editor();
    }
}

static void scrolling(void)
{
    Buf text = {0};
    for (int i = 0; i < 100; i++)
        buf_printf(&text, "%d\n", i);
    editor_init(40, 12);
    show_document(add_document(buf_string(&text), text.len));
    ed.settings.scrolloff = 0;
    press("/50<ret>");
    check(text_line_of(current_text(), ed.view->top) == 50 - 4);
    press("/5[1-4]<ret>");
    check(text_line_of(current_text(), ed.view->top) == 50 - 4); // still in sight
    close_editor();
    buf_free(&text);
}

static void escape_puts_the_view_back(void)
{
    Buf text = {0};
    for (int i = 0; i < 200; i++)
        buf_printf(&text, "%d\n", i);
    editor_init(40, 42);
    show_document(add_document(buf_string(&text), text.len));
    press("100gg");
    long top = ed.view->top;
    press("/190");
    check(ed.view->top != top);
    press("<esc>");
    check(ed.view->top == top);
    close_editor();
    buf_free(&text);
}

static void a_huge_count(void)
{
    check_keys("#[x|]# a a a", "/a<ret>99999n", "x #[a|]# a a");
    check_keys("#[x|]# a a a", "/a<ret>99999N", "x #[a|]# a a");
    check_keys("#[x|]# a a a", "/a<ret>v99998n", "x #(a|)# #(a|)# #[a|]#");
}

static void other_things_meanwhile(void)
{
    open_marked("#[a|]#b\nab ab");
    press("/ab");
    check(editor_takes_alt('b') && !editor_takes_alt('s'));
    // The mouse waits.
    editor_press(0, 1, false);
    check(!editor_drag(1, 1));
    check_text(marked_text(), "ab\n#[ab|]# ab");
    // Closing the window doesn't.
    editor_close();
    check(!prompt.is_open && ed.quit);
    close_editor();
}

static void in_a_macro(void)
{
    check_keys("#[x|]# a a a", "Q/a<ret>rb<esc>Qqq", "x b b #[b|]#");
}

static void no_memory(void)
{
    for (long n = 1;; n++) {
        open_marked("#[x|]# ab ab");
        mem_fail_at = n;
        press("%sab<ret>*n");
        bool failed = mem_fail_at == 0;
        mem_fail_at = 0;
        check(ed.view->selection.count >= 1);
        close_editor();
        if (!failed)
            break;
    }
}

// ---- What it looks like

static void check_bottom(const char *keys, const char *want, int cursor_at, int line)
{
    static Grid grid;
    char got[21];
    editor_init(20, 5);
    grid_resize(&grid, 20, 5);
    press(keys);
    render(&grid);
    const Cell *row = grid.cells + 4 * 20;
    for (int x = 0; x < 20; x++)
        got[x] = row[x].c;
    got[20] = '\0';
    check_same(got, want, __FILE__, line);
    for (int x = 0; x < 20; x++)
        check((row[x].bg != row[19 - cursor_at].bg) == (x == cursor_at));
    grid_free(&grid);
    editor_free();
}

static void the_line_on_screen(void)
{
    check_bottom("/ab", "search:ab           ", 9, __LINE__);
    check_bottom("sab<left>", "select:ab           ", 8, __LINE__);
    check_bottom("/abcdefghijklmnopqrs", "search:hijklmnopqrs ", 19, __LINE__);
    check_bottom("/abcdefghijklmnopqrs<home>", "search:abcdefghijklm", 7, __LINE__);
}

void tests(void)
{
    searching();
    backward_over_lines();
    small_and_capital();
    several_selections();
    searching_for_the_selection();
    selecting();
    bad_patterns();
    editing_the_line();
    no_word_under_the_cursor();
    lines_entered_before();
    live_preview();
    a_big_text();
    stopping_a_long_search();
    scrolling();
    escape_puts_the_view_back();
    a_huge_count();
    other_things_meanwhile();
    in_a_macro();
    no_memory();
    the_line_on_screen();
}
