#include "render.h"

#include <stdio.h>
#include <string.h>

#include "buffers.h"
#include "editor.h"
#include "splits.h"
#include "theme.h"

#define WRAP_MARK 0xbb     // two small arrows to the right
#define UNPRINTABLE 0xb7   // a dot in the middle

bool grid_resize(Grid *grid, int width, int height)
{
    Cell *cells = mem_get((long)width * height * sizeof *cells);
    if (!cells)
        return false;
    mem_free(grid->cells);
    memset(cells, 0, (long)width * height * sizeof *cells);
    *grid = (Grid){cells, width, height};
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

static void put(Grid *grid, int x, int y, int c, Style style)
{
    if (x < 0 || y < 0 || x >= grid->width || y >= grid->height)
        return;
    bool unprintable = c < ' ' || (c >= 0x7f && c < 0xa0);
    bool reversed = style.mods & REVERSED;
    grid->cells[(long)y * grid->width + x] = (Cell){
        .c = unprintable ? UNPRINTABLE : c,
        .fg = reversed ? style.bg : style.fg,
        .bg = reversed ? style.fg : style.bg,
        .mods = style.mods & ~REVERSED,
    };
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
    for (; x < end; x++)
        put(grid, x, y, ' ', style);
}

// ---- Selections

// Steps through the selections as the text is drawn, in rising order.
typedef struct {
    const View *view;
    bool shown;      // only the view with the keyboard shows its selections
    long i;
    long cursor;     // of selection i
} Marks;

static void find_cursor(Marks *marks)
{
    const Selection *s = &marks->view->selection;
    if (marks->i < s->count)
        marks->cursor = range_cursor(&marks->view->doc->text, s->ranges[marks->i]);
}

static bool is_behind(Range r, long pos)
{
    return range_to(r) < pos || (range_to(r) == pos && range_from(r) < pos);
}

static Marks marks_from(const View *view, long pos)
{
    Marks marks = {.view = view, .shown = view == ed.view};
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
    if (!marks->shown)
        return UNMARKED;
    while (marks->i < s->count && is_behind(s->ranges[marks->i], pos)) {
        marks->i++;
        find_cursor(marks);
    }
    if (marks->i == s->count || range_from(s->ranges[marks->i]) > pos)
        return UNMARKED;
    return pos == marks->cursor ? CURSOR : SELECTED;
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

static void draw_row(Grid *grid, const View *view, const Row *row, int y, Marks *marks)
{
    const Text *t = &view->doc->text;
    bool is_long = text_line_is_long(t, row->line);
    int x0 = view->x + gutter_width(view), end = view->x + view->width;
    long left = ed.settings.soft_wrap && !is_long ? 0 : view->left;
    long pos = row->start, column = row->indent;
    if (row->indent > 0)
        put(grid, x0 + row->indent - 2, y, WRAP_MARK, styled(UI_WRAP));
    if (is_long && left > 0) {
        pos = row->start + left < row->end ? row->start + left : row->end;
        column = left;
    }
    long shown_end = left + end - x0;
    for (; pos < row->end && column < shown_end; pos++) {
        int c = text_at(t, pos);
        Mark mark = mark_at(marks, pos);
        int width = c == '\t' && !is_long ? view->doc->tab_width - column % view->doc->tab_width : 1;
        for (int i = 0; i < width; i++, column++) {
            if (column < left || column >= shown_end)
                continue;
            // On a tab, the cursor is only the first column of it.
            Mark here = i > 0 && mark == CURSOR ? SELECTED : mark;
            put(grid, x0 + column - left, y, c == '\t' ? ' ' : c, marked_style(marks, here, plain()));
        }
    }
    // The line break, or the end of the file, shows when it is selected.
    if (row->last && pos == row->end && column >= left && column < shown_end)
        put(grid, x0 + column - left, y, ' ', marked_style(marks, mark_at(marks, pos), plain()));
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
    char number[16];
    bool focused = view == ed.view;
    bool relative = ed.settings.line_numbers == LINE_NUMBERS_RELATIVE && focused && ed.mode != MODE_INSERT;
    int digits = gutter_width(view) - 2;
    bool past_the_end = line > 0 && text_line_start(t, line) == text_len(t);
    if (past_the_end)
        snprintf(number, sizeof number, "%*s", digits, "~");
    else if (relative && line != cursor_line)
        snprintf(number, sizeof number, "%*ld", digits, line > cursor_line ? line - cursor_line : cursor_line - line);
    else
        snprintf(number, sizeof number, "%*ld", digits, line + 1);
    bool selected = focused && has_a_cursor(view, line);
    put_text(grid, view->x + 1, y, view->x + 1 + digits, number, styled(selected ? UI_LINENR_SELECTED : UI_LINENR));
}

static void draw_text(Grid *grid, const View *view)
{
    const Text *t = &view->doc->text;
    Layout layout = view_layout(view);
    Row row = row_at(t, layout, view->top);
    Marks marks = marks_from(view, row.start);
    long cursor_line = text_line_of(t, range_cursor(t, selection_primary(&view->selection)));
    bool more = true;
    for (int i = 0; i < view->height && more; i++) {
        bool first_of_line = row.start == text_line_start(t, row.line);
        if (gutter_width(view) > 0 && first_of_line)
            draw_line_number(grid, view, row.line, view->y + i, cursor_line);
        draw_row(grid, view, &row, view->y + i, &marks);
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

static void draw_message_row(Grid *grid)
{
    int y = grid->height - 1, end = grid->width;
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

void render(Grid *grid)
{
    for (int y = 0; y < grid->height; y++)
        fill(grid, 0, y, grid->width, plain());
    for (Split *split = first_split(); split; split = next_split(split)) {
        const View *view = split->view;
        draw_text(grid, view);
        draw_status_line(grid, view);
        for (int y = view->y; y <= view->y + view->height; y++)
            put(grid, view->x + view->width, y, '|', styled(UI_WINDOW));
    }
    // Last, so that a window too small for everything still shows messages.
    fill(grid, 0, grid->height - 1, grid->width, plain());
    draw_message_row(grid);
}
