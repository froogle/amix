// What the screen shows.
#include <string.h>
#include <time.h>

#include "buffers.h"
#include "output.h"
#include "render.h"
#include "splits.h"
#include "theme.h"
#include "typing.h"

static Grid grid;

// The screen as text, without the blanks that end each row.
static const char *screen(void)
{
    static Buf text;
    buf_clear(&text);
    render(&grid);
    for (int y = 0; y < grid.height; y++) {
        const Cell *row = grid.cells + y * grid.width;
        int width = grid.width;
        while (width > 0 && row[width - 1].c == ' ')
            width--;
        for (int x = 0; x < width; x++)
            buf_add_char(&text, row[x].c);
        buf_add_char(&text, '\n');
    }
    return buf_string(&text);
}

static void start(const char *text, int width, int height)
{
    editor_init(width, height);
    grid_resize(&grid, width, height);
    if (*text)
        show_document(add_document(text, strlen(text)));
}

static void stop(void)
{
    grid_free(&grid);
    editor_free();
}

static void check_row(int y, const char *want, int line)
{
    static char got[200];
    const char *from = screen();
    for (; y > 0; y--)
        from = strchr(from, '\n') + 1;
    int len = strcspn(from, "\n");
    memcpy(got, from, len);
    got[len] = '\0';
    check_same(got, want, __FILE__, line);
}
#define check_screen_row(y, want) check_row((y), (want), __LINE__)

// Which style each cell of a row has: P primary selection, S another one,
// C the primary cursor, c another cursor, and . for plain text.
static void check_marks(int y, const char *want, int line)
{
    static char got[200];
    render(&grid);
    for (int x = 0; x < (int)strlen(want); x++) {
        Cell cell = grid.cells[y * grid.width + x];
        Style text = theme.styles[UI_TEXT];
        got[x] = cell.bg == theme.styles[UI_SELECTION_PRIMARY].bg ? 'P'
            : cell.bg == theme.styles[UI_SELECTION].bg            ? 'S'
            : cell.bg == theme.styles[UI_CURSOR_PRIMARY].bg       ? 'C'
            : cell.bg == theme.styles[UI_CURSOR].bg               ? 'c'
            : cell.bg == text.bg                                  ? '.'
                                                                  : '?';
        got[x + 1] = '\0';
    }
    check_same(got, want, __FILE__, line);
}
#define check_row_marks(y, want) check_marks((y), (want), __LINE__)

// Colours that can all be told apart.
static void use_test_colours(void)
{
    ed.settings.line_numbers = LINE_NUMBERS_NONE;
    theme.styles[UI_SELECTION_PRIMARY] = (Style){0, 40, 0};
    theme.styles[UI_SELECTION] = (Style){0, 41, 0};
    for (int mode = 0; mode < 3; mode++) {
        theme.styles[UI_CURSOR_PRIMARY + mode] = (Style){0, 42, 0};
        theme.styles[UI_CURSOR + mode] = (Style){0, 43, 0};
    }
}

static Cell style_at(int x, int y)
{
    render(&grid);
    return grid.cells[y * grid.width + x];
}

static void a_whole_screen(void)
{
    start("int a;\n\tb\n", 40, 7);
    check_text(screen(),
               "   1 int a;\n"
               "   2     b\n"
               "   ~\n"
               "\n"
               "\n"
               " NOR  [scratch]              1 sel  1:1\n"
               "\n");
    press("jlix");
    check_screen_row(1, "   2     xb");
    check_screen_row(5, " INS  [scratch] [+]          1 sel  2:3");
    stop();
}

static void an_empty_file(void)
{
    start("", 40, 5);
    check_screen_row(0, "   ~");
    check_screen_row(1, "");
    stop();
}

static void relative_numbers(void)
{
    start("a\nb\nc\nd\n", 40, 8);
    ed.settings.line_numbers = LINE_NUMBERS_RELATIVE;
    press("jj");
    check_screen_row(0, "   2 a");
    check_screen_row(1, "   1 b");
    check_screen_row(2, "   3 c");
    check_screen_row(3, "   1 d");
    press("i");
    check_screen_row(0, "   1 a");
    stop();
}

static void wide_numbers(void)
{
    start("a", 40, 5);
    press("yo<esc>999.");
    check_screen_row(1, " 1000");
    check_screen_row(2, "    ~");
    stop();
    // The empty line at the end doesn't count.
    char lines[1000];
    memset(lines, '\n', 999);
    lines[999] = '\0';
    start(lines, 40, 5);
    check_screen_row(1, "   2");
    stop();
}

static void soft_wrapping(void)
{
    start("  some words that go on and on\nnext", 22, 8);
    ed.settings.soft_wrap = true;
    check_screen_row(0, "   1   some words");
    check_screen_row(1, "       \xbb that go on");
    check_screen_row(2, "       \xbb and on");
    check_screen_row(3, "   2 next");
    check(style_at(7, 1).fg == theme.styles[UI_WRAP].fg);
    // A line that begins above the window still has its number.
    ed.view->top = 17;
    check_screen_row(0, "   1   \xbb that go on");
    stop();
}

static void sideways(void)
{
    start("0123456789012345678901234567890123456789\n\tab\n", 25, 5);
    press("gl");
    check_screen_row(0, "   1 567890123456789");
    check_screen_row(1, "   2");
    press("28h");
    check_screen_row(0, "   1 67890123456789012345");
    press("gh");
    check_screen_row(0, "   1 01234567890123456789");
    stop();
}

static clock_t time_to_draw(void)
{
    clock_t start = clock();
    for (int i = 0; i < 100; i++)
        render(&grid);
    return clock() - start;
}

static void a_very_long_line(void)
{
    static char line[500 * 1024];
    memset(line, 'x', sizeof line - 1);
    memcpy(line + 400000, "\there", 5);
    start(line, 40, 5);
    ed.settings.soft_wrap = true;
    ed.settings.line_numbers = LINE_NUMBERS_NONE;
    press("gl");
    check_screen_row(0, "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
    // Drawing the end of the line takes no longer than drawing its start.
    clock_t at_end = time_to_draw();
    ed.view->left = 0;
    check(at_end <= time_to_draw() * 20 + CLOCKS_PER_SEC / 10);
    ed.view->left = 399998;
    check_screen_row(0, "xx herexxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
    stop();
}

static void odd_characters(void)
{
    start("a\x01\x7f\x9f\xe9\r\nb", 40, 5);
    check_screen_row(0, "   1 a\xb7\xb7\xb7\xe9");
    stop();
}

static void selections(void)
{
    start("one two\n\tx\n\nend", 20, 7);
    use_test_colours();
    ed.settings.scrolloff = 0;
    check_row_marks(0, "C...................");
    press("e");
    check_row_marks(0, "PPC.................");
    press("gl");
    press("l");
    check_row_marks(0, ".......C............");
    press("jgh");
    check_row_marks(1, "CPPP................");
    press("%");
    check_row_marks(0, "PPPPPPPP............");
    check_row_marks(1, "PPPPPP..............");
    check_row_marks(2, "P...................");
    check_row_marks(3, "PPC.................");
    press("gel");
    press("ll");
    check_row_marks(3, "...C................");
    press("ggC<A-;>");
    check_row_marks(0, "c...................");
    check_row_marks(1, "CPPP.............");
    stop();
}

static void cursor_is_reversed_by_default(void)
{
    start("a", 40, 5);
    render(&grid);
    Cell cursor = grid.cells[5], beside = grid.cells[6];
    check(cursor.bg == beside.fg && cursor.fg == theme.styles[UI_SELECTION_PRIMARY].bg && cursor.mods == 0);
    stop();
}

static void styles_of_each_part(void)
{
    start("one\ntwo\nthree", 41, 6);
    ed.settings.line_numbers = LINE_NUMBERS_RELATIVE;
    for (int i = 1; i < STYLE_COUNT; i++)
        theme.styles[i] = (Style){.bg = 20 + i};
    theme.styles[UI_TEXT].mods = BOLD;
    press("Cv");
    check(style_at(5, 0).bg == 20 + UI_CURSOR_SELECT && style_at(5, 1).bg == 20 + UI_CURSOR_PRIMARY_SELECT);
    press("<esc>i");
    check(style_at(5, 0).bg == 20 + UI_CURSOR_INSERT && style_at(5, 1).bg == 20 + UI_CURSOR_PRIMARY_INSERT);
    check(style_at(6, 0).mods == BOLD);
    press("<esc>");
    check(style_at(5, 0).bg == 20 + UI_CURSOR && style_at(5, 1).bg == 20 + UI_CURSOR_PRIMARY);
    check(style_at(3, 1).bg == 20 + UI_LINENR_SELECTED && style_at(3, 2).bg == 20 + UI_LINENR);
    check_screen_row(4, " NOR  [scratch]            2/2 sels  2:1");
    press(",<C-w>vjgm");
    check(style_at(0, 5).bg == 20 + UI_ERROR);
    check(style_at(0, 4).bg == 20 + UI_STATUSLINE_INACTIVE && style_at(21, 4).bg == 20 + UI_STATUSLINE);
    // The split without the keyboard has no selections or relative numbers.
    check(style_at(5, 1).bg == theme.styles[UI_TEXT].bg && style_at(3, 1).bg == 20 + UI_LINENR);
    check_screen_row(0, "   1 one            |   1 two");
    stop();
}

static void split_screens(void)
{
    start("one\ntwo", 41, 6);
    press("<C-w>vj");
    check_text(screen(),
               "   1 one            |   1 one\n"
               "   2 two            |   2 two\n"
               "                    |\n"
               "                    |\n"
               "      [s 1 sel  1:1 | NOR  [s 1 sel  2:1\n"
               "\n");
    stop();
}

static void messages_and_waiting_keys(void)
{
    start("abc", 40, 5);
    press("ga");
    check_screen_row(4, "no last accessed buffer");
    press("12<C-w>");
    check_screen_row(4, "                         12<C-w>");
    press("<esc>f");
    check_screen_row(4, "                         f");
    press("<esc>\"a");
    check_screen_row(3, " NOR  [scratch]       1 sel  reg=a  1:1");
    check_screen_row(4, "");
    press("<esc>Q<esc>");
    check_screen_row(4, "                                     [@]");
    stop();
}

// However small the window gets, nothing is drawn outside it.
static void tiny_windows(void)
{
    start("some text\nhere", 80, 25);
    ed.settings.soft_wrap = true;
    press("<C-w>v<C-w>s");
    for (int width = 1; width < 30; width += 3)
        for (int height = 1; height < 9; height++) {
            check(grid_resize(&grid, width, height));
            editor_resize(width, height);
            press("wj<C-w>wkb");
            screen();
        }
    check(grid_resize(&grid, 80, 25));
    editor_resize(80, 25);
    check_screen_row(0, "   1 some text                          |   1 some text");
    stop();
}

// A letter for the colour of each character: k for the likes of int, s for
// strings, c for comments and . for plain text.
static void check_code(int y, const char *want, int line)
{
    static char got[200];
    render(&grid);
    for (int x = 0; x < (int)strlen(want); x++) {
        Cell cell = grid.cells[y * grid.width + x];
        got[x] = cell.fg == theme.styles[SYN_TYPE_BUILTIN].fg ? 'k'
            : cell.fg == theme.styles[SYN_STRING].fg          ? 's'
            : cell.fg == theme.styles[SYN_COMMENT].fg         ? 'c'
            : cell.fg == theme.styles[UI_TEXT].fg             ? '.'
                                                              : '?';
        got[x + 1] = '\0';
    }
    check_same(got, want, __FILE__, line);
}
#define check_code_row(y, want) check_code((y), (want), __LINE__)

static void colours_of_code(void)
{
    start("int\tx \"abc\"\n/* a long comment that goes round\n*/ int y", 20, 8);
    ed.settings.line_numbers = LINE_NUMBERS_NONE;
    ed.settings.soft_wrap = true;
    document_set_language(ed.view->doc, &language_c);
    render(&grid);
    theme.styles[SYN_TYPE_BUILTIN] = (Style){40, 0, 0};
    theme.styles[SYN_STRING] = (Style){41, 0, 0};
    theme.styles[SYN_COMMENT] = (Style){42, 0, 0};
    press("ll");
    // The cursor is on the t.
    check_code_row(0, "kk?...sssss........");
    check_code_row(1, "cccccccccccccc");
    check_code_row(2, "?.cccccccccccccc"); // the wrap mark comes first
    check_code_row(3, "ccckkkk.");
    // The selection goes over the colours without losing them.
    use_test_colours();
    press("ggx");
    check_row_marks(0, "PPPPPPPPPPPC");
    check_code_row(0, "kkk...sssss");
    stop();
}

// Shows what amix would, with the work done in small pieces.
static void work_and_draw(void)
{
    while (editor_has_work())
        if (editor_work())
            render(&grid);
}

// Two splits of a long program, after a comment was opened at its top.
static void start_two_splits(int height)
{
    Buf text = {0};
    for (int i = 0; i < 400; i++)
        buf_printf(&text, "int number = %d; // and a comment that makes it longer\n", i);
    start(buf_string(&text), 120, height);
    buf_free(&text);
    document_set_language(ed.view->doc, &language_c);
    press("<C-w>v");
    render(&grid);
    work_and_draw();
    press("ggi/*<esc>");
    render(&grid);
}

static void colours_in_two_splits(void)
{
    start_two_splits(24);
    work_and_draw();
    Grid fresh = {0};
    check(grid_resize(&fresh, 120, 24));
    render(&fresh);
    check(memcmp(fresh.cells, grid.cells, 120L * 24 * sizeof(Cell)) == 0);
    grid_free(&fresh);
    stop();

    // The window is right long before the end of the file is.
    start_two_splits(50);
    bool changed = false;
    while (editor_has_work() && !changed)
        changed = editor_work();
    check(changed && editor_has_work());
    stop();
}

// A link is underlined, but not the blank after it.
static void underlines_that_stop(void)
{
    start("// http://a.b c", 20, 8);
    ed.settings.line_numbers = LINE_NUMBERS_NONE;
    document_set_language(ed.view->doc, &language_c);
    render(&grid);
    check(grid.cells[4].mods & UNDERLINED);
    check(!(grid.cells[13].mods & UNDERLINED));
    stop();
}

// Colours far down wait until no key does, and then come by themselves.
static void colours_that_follow(void)
{
    Buf text = {0};
    for (int i = 0; i < 1000; i++)
        buf_add_string(&text, "int x;\n");
    start(buf_string(&text), 20, 8);
    ed.settings.line_numbers = LINE_NUMBERS_NONE;
    document_set_language(ed.view->doc, &language_c);
    theme.styles[SYN_TYPE_BUILTIN] = (Style){40, 0, 0};
    render(&grid);
    check(grid.cells[1].fg == 40);
    check(editor_has_work());
    check(!editor_work()); // that was further down
    press("ge");
    render(&grid);
    check(grid.cells[1].fg != 40);
    bool changed = false;
    while (editor_has_work())
        changed = editor_work();
    check(changed);
    render(&grid);
    check(grid.cells[1].fg == 40);
    buf_free(&text);
    stop();
}

static void which_keys_can_follow(void)
{
    start("one\ntwo\nthree\nfour\nfive\n", 45, 12);
    press("Z");
    check(editor_wants_ticks() && !editor_tick() && !editor_tick());
    check_screen_row(0, "   1 one");
    check(editor_tick() && !editor_wants_ticks());
    // It is cut off where the window ends.
    check_screen_row(0, "+View---------------------------------------+");
    check_screen_row(1, "| z, c            Align view center         |");
    check_screen_row(9, "+-------------------------------------------+");
    // The next key makes it go. Z itself stays.
    press("j");
    check_screen_row(1, "   3 three");
    check(editor_wants_ticks());
    press("<esc>");
    check(!editor_wants_ticks() && !editor_tick());
    stop();
    // At the right, just above the status line. A command can have one too.
    start("one\n", 60, 14);
    press("ms");
    for (int i = 0; i < TICKS_BEFORE_HINTS; i++)
        editor_tick();
    check_screen_row(5, "                            +Surround selections with------+");
    check_screen_row(6, "                            | ( or )  Parentheses          |");
    check_screen_row(11, "                            +------------------------------+");
    press("(");
    check_screen_row(5, "");
    stop();
    // One that waits for a key we know nothing of has none.
    start("one\n", 60, 14);
    press("f");
    check(!editor_wants_ticks());
    stop();
    // Any size.
    for (int width = 1; width < 50; width++)
        for (int height = 2; height < 12; height++) {
            start("one\n", width, height);
            press("mi");
            while (editor_wants_ticks())
                editor_tick();
            render(&grid);
            stop();
        }
}

static void what_tab_offers(void)
{
    start("one\n", 45, 14);
    press(":set-");
    check_screen_row(11, "");
    for (int i = 0; i < TICKS_BEFORE_HINTS; i++)
        editor_tick();
    check_screen_row(11, "");
    check_screen_row(12, "set-language   set-option     insert-output");
    check_screen_row(13, ":set-");
    press("<tab>");
    // What it does, in as many rows as that takes.
    check_screen_row(7, "+-------------------------------------------+");
    check_screen_row(8, "| Set the language of current buffer (show  |");
    check_screen_row(9, "| current language if no value specified).  |");
    check_screen_row(10, "| Aliases: lang                             |");
    check_screen_row(11, "+-------------------------------------------+");
    check_screen_row(12, "set-language   set-option     insert-output");
    check(style_at(0, 12).bg != style_at(15, 12).bg && style_at(0, 12).fg == style_at(15, 12).bg);
    press("<tab>");
    check(style_at(0, 12).bg != style_at(15, 12).bg && style_at(15, 12).fg == style_at(0, 12).bg);
    press("<esc>");
    check_screen_row(12, " NOR  [scratch]                   1 sel  1:1");
    stop();
    // Down the columns, ten rows at a time.
    start("one\n", 60, 24);
    press(":<tab>");
    check_screen_row(13, "quit                      buffer-previous");
    check_screen_row(22, "buffer-next               write-all!");
    for (int i = 0; i < 20; i++)
        press("<tab>");
    check_screen_row(13, "write-quit-all            vsplit-new");
    press("!");
    stop();
    // Any size.
    for (int width = 1; width < 50; width += 3)
        for (int height = 2; height < 20; height++) {
            start("one\n", width, height);
            press(":w<tab>");
            render(&grid);
            press("<C-u>");
            while (editor_wants_ticks())
                editor_tick();
            render(&grid);
            stop();
        }
}

static void what_a_command_said(void)
{
    start("one\n", 45, 12);
    output_show("first\n\tsecond\n", 14);
    check_screen_row(5, "");
    check_screen_row(6, "+-------------------+");
    check_screen_row(7, "| first             |");
    check_screen_row(8, "|         second    |");
    check_screen_row(9, "+-------------------+");
    check_screen_row(10, " NOR  [scratch]                   1 sel  1:1");
    // Half of the window at most, and it says which lines those are.
    output_show("a\nb\nc\nd\ne\nf\ng\nh\ni\n", 18);
    check_screen_row(2, "+1-6 of 9-----------+");
    check_screen_row(3, "| a                 |");
    press("<C-d>");
    check_screen_row(4, "+6-9 of 9-----------+");
    check_screen_row(5, "| f                 |");
    check_screen_row(8, "| i                 |");
    press("<esc>");
    check_screen_row(4, "");
    stop();
    for (int width = 1; width < 50; width += 3)
        for (int height = 2; height < 20; height++) {
            start("one\n", width, height);
            output_show("a long line of text that goes on\nb\nc\nd\ne\nf\n", 43);
            render(&grid);
            stop();
        }
}

static void labels_on_words(void)
{
    start("one a (two)\n\tthree\n", 40, 6);
    ed.settings.soft_wrap = true;
    press("gw");
    check_screen_row(0, "   1 one a (aao)");
    check_screen_row(1, "   2     abree");
    check(style_at(12, 0).bg == theme.styles[UI_LABEL].fg);
    press("ab");
    check_screen_row(1, "   2     three");
    press("gw");
    check_screen_row(0, "   1 abe a (aao)");
    press("<esc>");
    check_screen_row(0, "   1 one a (two)");
    stop();
    // Only in the split that has the keyboard.
    start("one two\n", 81, 6);
    press("<C-w>vgw");
    const char *top = screen(), *first = strstr(top, "aa");
    check(first && first < strchr(top, '\n'));
    check(first && !strstr(first + 1, "aa"));
    stop();
}

void tests(void)
{
    a_whole_screen();
    an_empty_file();
    relative_numbers();
    wide_numbers();
    soft_wrapping();
    sideways();
    a_very_long_line();
    odd_characters();
    selections();
    cursor_is_reversed_by_default();
    split_screens();
    styles_of_each_part();
    messages_and_waiting_keys();
    tiny_windows();
    colours_of_code();
    colours_that_follow();
    colours_in_two_splits();
    underlines_that_stop();
    which_keys_can_follow();
    what_tab_offers();
    what_a_command_said();
    labels_on_words();
}
