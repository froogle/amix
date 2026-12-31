#include "render.h"

#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "buffers.h"
#include "completion.h"
#include "editor.h"
#include "hints.h"
#include "labels.h"
#include "output.h"
#include "picker.h"
#include "prompt.h"
#include "splits.h"
#include "theme.h"

#define WRAP_MARK 0xbb     // two small arrows to the right
#define UNPRINTABLE 0xb7   // a dot in the middle

bool grid_resize(Grid *grid, int width, int height)
{
    long count = (long)width * height;
    if (count > grid->room) {
        Cell *cells = mem_get(count * sizeof *cells);
        if (!cells)
            return false;
        mem_free(grid->cells);
        grid->cells = cells;
        grid->room = count;
    }
    grid->width = width;
    grid->height = height;
    memset(grid->cells, 0, count * sizeof *grid->cells);
    return true;
}

void grid_free(Grid *grid)
{
    mem_free(grid->cells);
    *grid = (Grid){0};
}

// ---- Putting characters in the grid

static Style plain(void)
{
    return theme.styles[UI_TEXT];
}

static Style styled(StyleName name)
{
    return style_over(plain(), theme.styles[name]);
}

static bool is_unprintable(int c)
{
    return c < ' ' || (c >= 0x7f && c < 0xa0);
}

static Cell cell_of(int c, Style style)
{
    bool reversed = style.mods & REVERSED;
    return (Cell){
        .c = is_unprintable(c) ? UNPRINTABLE : c,
        .fg = reversed ? style.bg : style.fg,
        .bg = reversed ? style.fg : style.bg,
        .mods = style.mods & ~REVERSED,
    };
}

static void put(Grid *grid, int x, int y, int c, Style style)
{
    if (x < 0 || y < 0 || x >= grid->width || y >= grid->height)
        return;
    grid->cells[(long)y * grid->width + x] = cell_of(c, style);
}

// Write as much as fits before `end`, and return where it stopped.
static int put_text(Grid *grid, int x, int y, int end, const char *text, Style style)
{
    for (; *text && x < end; text++)
        put(grid, x++, y, (unsigned char)*text, style);
    return x;
}

static void fill(Grid *grid, int x, int y, int end, Style style)
{
    if (y < 0 || y >= grid->height)
        return;
    if (end > grid->width)
        end = grid->width;
    Cell *row = grid->cells + (long)y * grid->width;
    Cell blank = cell_of(' ', style);
    for (; x < end; x++)
        row[x] = blank;
}

// ---- Selections

// Steps through the selections as the text is drawn, in rising order.
typedef struct {
    const View *view;
    bool shown;      // only the view with the keyboard shows its selections, and the preview its line
    long i;
    long cursor;     // of selection i
    long until;      // the last answer of mark_at holds up to here
} Marks;

static void find_cursor(Marks *marks)
{
    const Selection *s = &marks->view->selection;
    if (marks->view == preview_view())
        marks->cursor = -1;
    else if (marks->i < s->count)
        marks->cursor = range_cursor(&marks->view->doc->text, s->ranges[marks->i]);
}

static bool is_behind(Range r, long pos)
{
    return range_to(r) < pos || (range_to(r) == pos && range_from(r) < pos);
}

static Marks marks_from(const View *view, long pos)
{
    bool is_marked_preview = view == preview_view() && preview_has_mark();
    Marks marks = {.view = view, .shown = view == ed.view || is_marked_preview};
    long low = 0, high = view->selection.count;
    while (low < high) {
        long middle = low + (high - low) / 2;
        if (is_behind(view->selection.ranges[middle], pos))
            low = middle + 1;
        else
            high = middle;
    }
    marks.i = low;
    find_cursor(&marks);
    return marks;
}

typedef enum { UNMARKED, SELECTED, CURSOR } Mark;

static Mark mark_at(Marks *marks, long pos)
{
    const Selection *s = &marks->view->selection;
    marks->until = LONG_MAX;
    if (!marks->shown)
        return UNMARKED;
    while (marks->i < s->count && is_behind(s->ranges[marks->i], pos)) {
        marks->i++;
        find_cursor(marks);
    }
    if (marks->i == s->count)
        return UNMARKED;
    Range r = s->ranges[marks->i];
    if (range_from(r) > pos) {
        marks->until = range_from(r);
        return UNMARKED;
    }
    if (pos == marks->cursor) {
        marks->until = pos + 1;
        return CURSOR;
    }
    marks->until = pos < marks->cursor ? marks->cursor : range_to(r);
    return SELECTED;
}

static Style marked_style(const Marks *marks, Mark mark, Style style)
{
    bool primary = marks->i == marks->view->selection.primary;
    if (mark == UNMARKED)
        return style;
    style = style_over(style, theme.styles[primary ? UI_SELECTION_PRIMARY : UI_SELECTION]);
    if (mark == CURSOR)
        style = style_over(style, theme.styles[(primary ? UI_CURSOR_PRIMARY : UI_CURSOR) + ed.mode]);
    return style;
}

// ---- A row of text

// Draw up to the first tab, and say how many that was. The first `hidden` are
// left of the screen. Kept small and by itself: it runs for every letter.
static long __attribute__((noinline)) draw_letters(Cell *to, long hidden, const unsigned char *letters, long len, Cell style)
{
    long i = 0;
    for (; i < len && letters[i] != '\t'; i++) {
        int c = letters[i];
        if (i < hidden)
            continue;
        to[i] = style;
        to[i].c = is_unprintable(c) ? UNPRINTABLE : c;
    }
    return i;
}

// How a blank looks in each style of a program's text, with nothing selected.
// Only those that are needed are worked out, once for each drawing.
static Cell looks[STYLE_COUNT];
static bool is_look_known[STYLE_COUNT];

static WholeCell look_of(int style)
{
    if (!is_look_known[style]) {
        looks[style] = cell_of(' ', styled(style));
        is_look_known[style] = true;
    }
    return *(const WholeCell *)&looks[style];
}

// As draw_letters, with the colours of a program. A blank looks as what is
// before it, unless that is underlined, so that fewer pieces need drawing.
static long __attribute__((noinline)) draw_code(Cell *to, long hidden, const unsigned char *letters, long len, const unsigned char *styles)
{
    int style = -1;
    bool blanks_differ = true;
    WholeCell look = 0;
    long i = 0;
    for (; i < len && letters[i] != '\t'; i++) {
        unsigned char c = letters[i];
        if (styles[i] != style && (c != ' ' || blanks_differ)) {
            style = styles[i];
            look = look_of(style);
            blanks_differ = looks[style].mods & UNDERLINED;
        }
        if (i < hidden)
            continue;
        *(WholeCell *)&to[i] = look;
        to[i].c = is_unprintable(c) ? UNPRINTABLE : c;
    }
    return i;
}

static long count_alike(const unsigned char *styles, long len)
{
    long i = 1;
    while (i < len && styles[i] == styles[0])
        i++;
    return i;
}

// Draws whole stretches that look the same, as working that out for each
// character is slow on a 68000. `styles` has those of the line, or is NULL.
static void draw_row(Grid *grid, const View *view, const Row *row, int y, Marks *marks, const unsigned char *styles)
{
    const Text *t = &view->doc->text;
    if (y >= grid->height)
        return;
    bool is_long = text_line_is_long(t, row->line);
    int x0 = view->x + gutter_width(view);
    int end = view->x + view->width < grid->width ? view->x + view->width : grid->width;
    long left = shown_from(view, row->line);
    Cell *first = grid->cells + (long)y * grid->width + x0, *last = first + (end - x0);
    Cell *to = first - left + row->indent; // where the next character goes; may still be off to the left
    long pos = row->start;
    if (row->indent > 0)
        put(grid, x0 + row->indent - 2, y, WRAP_MARK, styled(UI_WRAP));
    if (is_long && left > 0) {
        pos = row->start + left < row->end ? row->start + left : row->end;
        to = first;
    }
    int tab_width = is_long ? 1 : view->doc->tab_width;
    long line_start = text_line_start(t, row->line);
    while (pos < row->end && to < last) {
        Mark mark = mark_at(marks, pos);
        Style style = styles ? styled(styles[pos - line_start]) : plain();
        Cell cell = cell_of(' ', marked_style(marks, mark, style));
        // On a tab, the cursor is only the first column of it.
        Cell rest_of_tab = mark == CURSOR ? cell_of(' ', marked_style(marks, SELECTED, style)) : cell;
        long len;
        const unsigned char *run = (const unsigned char *)text_run(t, pos, &len);
        long until = marks->until < row->end ? marks->until : row->end;
        if (len > until - pos)
            len = until - pos;
        if (len > last - to)
            len = last - to;
        bool is_code = styles && mark == UNMARKED;
        if (styles && !is_code)
            len = count_alike(styles + (pos - line_start), len);
        long letters = is_code ? draw_code(to, first - to, run, len, styles + (pos - line_start)) : draw_letters(to, first - to, run, len, cell);
        to += letters;
        pos += letters;
        if (letters == len)
            continue;
        // It stopped at a tab.
        pos++;
        int width = tab_width - (to - first + left) % tab_width;
        for (int i = 0; i < width; i++, to++)
            if (to >= first && to < last)
                *to = i == 0 ? cell : rest_of_tab;
    }
    // The line break, or the end of the file, shows when it is selected.
    if (row->last && pos == row->end && to >= first && to < last)
        *to = cell_of(' ', marked_style(marks, mark_at(marks, pos), plain()));
}

// ---- Line numbers

static bool has_a_cursor(const View *view, long line)
{
    const Text *t = &view->doc->text;
    const Selection *s = &view->selection;
    Marks marks = marks_from(view, text_line_start(t, line));
    for (long i = marks.i; i < s->count && range_from(s->ranges[i]) <= text_line_end(t, line); i++)
        if (text_line_of(t, range_cursor(t, s->ranges[i])) == line)
            return true;
    return false;
}

static void draw_line_number(Grid *grid, const View *view, long line, int y, long cursor_line)
{
    const Text *t = &view->doc->text;
    bool focused = view == ed.view;
    bool relative = ed.settings.line_numbers == LINE_NUMBERS_RELATIVE && focused && ed.mode != MODE_INSERT;
    int digits = gutter_width(view) - 2;
    bool past_the_end = text_line_start(t, line) == text_len(t);
    bool selected = focused && has_a_cursor(view, line);
    Style style = styled(selected ? UI_LINENR_SELECTED : UI_LINENR);
    int x = view->x + digits; // of the last digit
    if (past_the_end) {
        put(grid, x, y, '~', style);
        return;
    }
    long number = line + 1;
    if (relative && line != cursor_line)
        number = line > cursor_line ? line - cursor_line : cursor_line - line;
    for (; number > 0; number /= 10)
        put(grid, x--, y, '0' + number % 10, style);
}

// Over the text of this row, where any are.
static void draw_labels(Grid *grid, const View *view, const Row *row, int y)
{
    const Text *t = &view->doc->text;
    Layout layout = view_layout(view);
    // Reversed, unlike Helix, as with four colours it would look as the text does.
    Style style = styled(UI_LABEL);
    style.mods ^= REVERSED;
    int x0 = view->x + gutter_width(view), end = view->x + view->width;
    for (long i = 0; i < labels.count; i++) {
        long pos = range_from(labels.words[i]);
        for (int letter = 0; letter < 2; letter++, pos++) {
            if (pos < row->start || pos >= row->end)
                continue;
            long x = x0 + row_column(t, layout, row, pos) - shown_from(view, row->line);
            long number = letter == 0 ? i / LABEL_LETTERS : i % LABEL_LETTERS;
            if (x >= x0 && x < end)
                put(grid, x, y, 'a' + number, style);
        }
    }
}

// At most this much is done to have the colours right at once. When that isn't
// enough, they follow when no key is waiting.
#define COLOURED_AT_ONCE 1000

static void draw_text(Grid *grid, const View *view)
{
    const Text *t = &view->doc->text;
    Layout layout = view_layout(view);
    Row row = row_at(t, layout, view->top);
    Marks marks = marks_from(view, row.start);
    long cursor_line = text_line_of(t, range_cursor(t, selection_primary(&view->selection)));
    const unsigned char *styles = NULL;
    bool more = true;
    for (int i = 0; i < view->height && more; i++) {
        bool is_first = i == 0 || row.start == text_line_start(t, row.line);
        if (is_first)
            styles = highlight_line(view->doc, row.line);
        if (gutter_width(view) > 0 && is_first)
            draw_line_number(grid, view, row.line, view->y + i, cursor_line);
        draw_row(grid, view, &row, view->y + i, &marks, styles);
        if (view == ed.view && labels.count > 0)
            draw_labels(grid, view, &row, view->y + i);
        more = row_down(t, layout, &row);
    }
}

// ---- Status line and messages

static void draw_status_line(Grid *grid, const View *view)
{
    static const char *const modes[] = {" NOR ", " SEL ", " INS "};
    const Text *t = &view->doc->text;
    const Selection *s = &view->selection;
    bool focused = view == ed.view;
    int y = view->y + view->height, end = view->x + view->width;
    Style style = styled(focused ? UI_STATUSLINE : UI_STATUSLINE_INACTIVE);
    fill(grid, view->x, y, end, style);

    char right[80] = "";
    if (s->count == 1)
        strcpy(right, " 1 sel ");
    else
        snprintf(right, sizeof right, " %ld/%ld sels ", s->primary + 1, s->count);
    if (focused && ed.chosen_register)
        snprintf(right + strlen(right), sizeof right - strlen(right), " reg=%c ", ed.chosen_register);
    long cursor = range_cursor(t, selection_primary(s)), line = text_line_of(t, cursor);
    snprintf(right + strlen(right), sizeof right - strlen(right), " %ld:%ld ", line + 1, cursor - text_line_start(t, line) + 1);

    int x = put_text(grid, view->x, y, end, focused ? modes[ed.mode] : "     ", style);
    int right_at = end - (int)strlen(right);
    if (right_at > x)
        end = put_text(grid, right_at, y, end, right, style) - (int)strlen(right);
    x = put_text(grid, x + 1, y, end, document_name(view->doc), style);
    if (document_is_modified(view->doc))
        put_text(grid, x + 1, y, end, "[+]", style);
}

#define PENDING_WIDTH 15

static void draw_prompt(Grid *grid, int x, int y, int end)
{
    const Buf *line = &prompt.line;
    int start = put_text(grid, x, y, end, prompt.label, plain());
    int room = end - start;
    long first = prompt.cursor < room ? 0 : prompt.cursor - room + 1;
    for (long i = first; i <= line->len && i - first < room; i++) {
        int c = i < line->len ? (unsigned char)line->data[i] : ' ';
        put(grid, start + i - first, y, c, i == prompt.cursor ? styled(UI_CURSOR_PRIMARY_INSERT) : plain());
    }
}

static void draw_message_row(Grid *grid)
{
    int y = grid->height - 1, end = grid->width;
    if (prompt.is_open && !picker.is_open) {
        draw_prompt(grid, 0, y, end);
        return;
    }
    int x = put_text(grid, 0, y, end, buf_string(&ed.status), ed.status_is_error ? styled(UI_ERROR) : plain());
    if (x > end - PENDING_WIDTH)
        return;
    x = end - PENDING_WIDTH;
    if (ed.count > 0) {
        char count[12];
        snprintf(count, sizeof count, "%ld", ed.count);
        x = put_text(grid, x, y, end, count, plain());
    }
    put_text(grid, x, y, end, buf_string(&ed.pending), plain());
    if (ed.macro_register) {
        char recording[4] = {'[', ed.macro_register, ']', '\0'};
        put_text(grid, end - 3, y, end, recording, plain());
    }
}

// ---- The box with the keys that can follow

static int longer(int a, const char *text)
{
    int b = strlen(text);
    return a > b ? a : b;
}

static Style box_text_style(void)
{
    Style style = styled(UI_HINTS);
    int wanted = theme.styles[UI_HINTS_TEXT].fg;
    style.fg = wanted ? wanted : style.fg;
    return style;
}

// From corner to corner, edges and all.
static void draw_box(Grid *grid, int left, int top, int right, int bottom, Style style)
{
    for (int y = top; y <= bottom; y++) {
        bool is_edge = y == top || y == bottom;
        fill(grid, left, y, right, style);
        for (int x = left; is_edge && x < right; x++)
            put(grid, x, y, '-', style);
        put(grid, left, y, is_edge ? '+' : '|', style);
        put(grid, right, y, is_edge ? '+' : '|', style);
    }
}

// In the lower right corner, just above the status line. What doesn't fit on
// the left or at the bottom is left out.
static void draw_hints(Grid *grid)
{
    static Hints hints;
    if (!hints_exist() || ed.ticks_rested < TICKS_BEFORE_HINTS)
        return;
    hints_make(&hints);
    int keys_width = 0, help_width = 0;
    for (int i = 0; i < hints.count; i++) {
        keys_width = longer(keys_width, hints.rows[i].keys);
        help_width = longer(help_width, hints.rows[i].help);
    }
    int width = keys_width + 2 + help_width + 4, bottom = grid->height - 3;
    int left = grid->width > width ? grid->width - width : 0, right = grid->width - 1;
    int top = bottom - hints.count - 1;
    if (top < 0)
        top = 0;
    draw_box(grid, left, top, right, bottom, styled(UI_HINTS));
    for (int row = 0; row < hints.count && top + 1 + row < bottom; row++) {
        put_text(grid, left + 2, top + 1 + row, right, hints.rows[row].keys, box_text_style());
        put_text(grid, left + 2 + keys_width + 2, top + 1 + row, right, hints.rows[row].help, box_text_style());
    }
    put_text(grid, left + 1, top, right, hints.title, styled(UI_HINTS));
}

// ---- What a command said

// Above the status line, and at most half as high as the window. The first
// line may be scrolled off.
static void draw_output(Grid *grid)
{
    if (!output_is_open())
        return;
    long rows = output.count - output.first, most = grid->height / 2;
    bool is_whole = output.count <= most;
    if (rows > most)
        rows = most;
    int bottom = grid->height - 3, top = bottom - rows - 1, right = output.width + 3;
    if (right < 20)
        right = 20; // for the numbers at the top
    if (right >= grid->width)
        right = grid->width - 1;
    if (top < 0)
        return;
    draw_box(grid, 0, top, right, bottom, styled(UI_HINTS));
    const char *text = output.text.data + output.at, *end = output.text.data + output.text.len;
    for (int row = 0; row < rows; row++) {
        const char *line_end = memchr(text, '\n', end - text);
        for (int x = 2; x < right - 1 && text < end && *text != '\n'; text++)
            put(grid, x++, top + 1 + row, (unsigned char)*text, box_text_style());
        text = line_end ? line_end + 1 : end;
    }
    if (!is_whole) {
        char lines[40];
        snprintf(lines, sizeof lines, "%ld-%ld of %ld", output.first + 1, output.first + rows, output.count);
        put_text(grid, 1, top, right, lines, styled(UI_HINTS));
    }
}

// ---- What Tab offers

#define MOST_CHOICE_ROWS 10

// How much of the text goes on one row, broken at a blank if it has one.
static int row_length(const char *text, int width)
{
    int len = strlen(text);
    if (len <= width)
        return len;
    for (int end = width; end > 0; end--)
        if (text[end] == ' ')
            return end;
    return width;
}

static const char *next_row(const char *text, int width)
{
    text += row_length(text, width);
    return *text == ' ' ? text + 1 : text;
}

// In columns, down to the row above the prompt. Returns the highest row.
static int draw_choices(Grid *grid, const Completion *completion)
{
    int bottom = grid->height - 2, width = 0;
    for (int i = 0; i < completion->count; i++)
        width = longer(width, completion_name(i));
    width += 2;
    int columns = width < grid->width ? grid->width / width : 1;
    int rows = (completion->count + columns - 1) / columns;
    int most = bottom < MOST_CHOICE_ROWS ? bottom : MOST_CHOICE_ROWS;
    if (rows > most)
        rows = most;
    if (rows <= 0)
        return bottom + 1;
    int top = bottom - rows + 1, page = rows * columns;
    int first = completion->chosen > 0 ? completion->chosen / page * page : 0;
    for (int y = top; y <= bottom; y++)
        fill(grid, 0, y, grid->width, styled(UI_HINTS));
    for (int i = 0; i < page && first + i < completion->count; i++) {
        Style style = box_text_style();
        // Reversed, unlike Helix, so that four colours are enough to see it.
        if (first + i == completion->chosen)
            style.mods ^= REVERSED;
        put_text(grid, i / rows * width, top + i % rows, grid->width, completion_name(first + i), style);
    }
    return top;
}

static void draw_command_help(Grid *grid, const Completion *completion, int bottom)
{
    const TypedCommand *command = completion->command;
    const char *help = completion->force ? command->force_help : command->help;
    int width = grid->width - 4, rows = command->aliases ? 1 : 0;
    if (width < 10)
        return;
    for (const char *text = help; *text; text = next_row(text, width))
        rows++;
    int y = bottom - rows - 1;
    if (y < 0)
        return;
    draw_box(grid, 0, y, grid->width - 1, bottom, styled(UI_HINTS));
    for (const char *text = help; *text; text = next_row(text, width))
        put_text(grid, 2, ++y, 2 + row_length(text, width), text, box_text_style());
    if (command->aliases) {
        int x = put_text(grid, 2, ++y, 2 + width, "Aliases: ", box_text_style());
        put_text(grid, x, y, 2 + width, command->aliases, box_text_style());
    }
}

static void draw_completion(Grid *grid)
{
    Completion completion;
    if (!completion_shown(&completion))
        return;
    int top = draw_choices(grid, &completion);
    if (completion.command)
        draw_command_help(grid, &completion, top - 1);
}

// ---- A picker, which takes the whole window but the last row

// The name in as much room as there is. Of a path that is too long, the end is
// what matters.
static void put_name(Grid *grid, int x, int y, int end, const char *name, Style style)
{
    int too_long = (int)strlen(name) - (end - x);
    bool has_room = end - x > 3;
    if (too_long > 0 && has_room && picker.kind->shows_ends) {
        x = put_text(grid, x, y, end, "...", style);
        name += too_long + 3;
    }
    put_text(grid, x, y, end, name, style);
}

static void draw_picker_rows(Grid *grid, int top, int right)
{
    int rows = picker_rows();
    int name_end = 3 + picker.name_width;
    long first = picker.chosen / rows * rows;
    // The second column gets up to a third, however long the names are.
    int for_more = picker.more_width < right / 3 ? picker.more_width : right / 3;
    int widest = for_more > 0 ? right - for_more - 2 : right;
    if (name_end > widest)
        name_end = widest;
    for (long i = first; i < first + rows && i < picker.fitting; i++, top++) {
        PickerItem item = picker_item(i);
        Style style = plain();
        // Reversed, unlike Helix, so that four colours are enough to see it.
        if (i == picker.chosen) {
            style.mods ^= REVERSED;
            fill(grid, 1, top, right, style);
            put(grid, 1, top, '>', style);
        }
        put_name(grid, 3, top, name_end, item.name, style);
        put_text(grid, name_end + 2, top, right, item.more, style);
    }
}

static void draw_picker_list(Grid *grid, int right)
{
    char count[40];
    int bottom = grid->height - 2;
    draw_box(grid, 0, 0, right, bottom, plain());
    snprintf(count, sizeof count, "%ld/%ld%s", picker.fitting, picker.count, picker_is_looking() ? "..." : "");
    int count_at = right - 1 - (int)strlen(count);
    put_text(grid, count_at, 1, right, count, plain());
    draw_prompt(grid, 2, 1, count_at - 1);
    for (int x = 1; x < right; x++)
        put(grid, x, 2, '-', plain());
    if (picker.heading)
        put_name(grid, 3, 3, right, picker.heading, styled(UI_LINENR));
    draw_picker_rows(grid, picker.heading ? 4 : 3, right);
}

static void draw_preview(Grid *grid, int left)
{
    View *view = preview_view();
    int right = grid->width - 1, bottom = grid->height - 2;
    draw_box(grid, left, 0, right, bottom, plain());
    put_text(grid, left + 2, 1, right, preview_note(), plain());
    if (!view)
        return;
    view->x = left + 2;
    view->y = 1;
    view->width = right - view->x;
    view->height = bottom - 1;
    const Text *t = &view->doc->text;
    long line = preview_has_mark() ? text_line_of(t, range_from(view->selection.ranges[0])) - view->height / 2 : 0;
    view->top = text_line_start(t, line > 0 ? line : 0);
    if (text_first_stale(&view->doc->text) <= last_line_shown(view))
        highlight_work(view->doc, COLOURED_AT_ONCE);
    draw_text(grid, view);
}

static void draw_picker(Grid *grid)
{
    int left = picker_shows_preview() ? grid->width / 2 : grid->width;
    draw_picker_list(grid, left - 1);
    if (left < grid->width)
        draw_preview(grid, left);
}

static void draw_splits(Grid *grid)
{
    // For all of them first, as one may show the same text as another.
    for (Split *split = first_split(); split; split = next_split(split))
        if (text_first_stale(&split->view->doc->text) <= last_line_shown(split->view))
            highlight_work(split->view->doc, COLOURED_AT_ONCE);
    for (Split *split = first_split(); split; split = next_split(split)) {
        const View *view = split->view;
        draw_text(grid, view);
        draw_status_line(grid, view);
        for (int y = view->y; y <= view->y + view->height; y++)
            put(grid, view->x + view->width, y, '|', styled(UI_WINDOW));
    }
}

void render(Grid *grid)
{
    memset(is_look_known, 0, sizeof is_look_known);
    for (int y = 0; y < grid->height; y++)
        fill(grid, 0, y, grid->width, plain());
    if (picker.is_open) {
        draw_picker(grid);
    } else {
        draw_splits(grid);
        draw_output(grid);
    }
    draw_hints(grid);
    draw_completion(grid);
    // Last, so that a window too small for everything still shows messages.
    fill(grid, 0, grid->height - 1, grid->width, plain());
    draw_message_row(grid);
}
