#include "wrap.h"

// Wrapping walks the line from its start, so very long lines stay on one row.
#define MAX_WRAPPED_LINE 10000
// A word up to this long moves to the next row whole.
#define MAX_WORD 20
// Wrapped rows keep the line's indent, unless it is deeper than this.
#define MAX_INDENT 40
#define MARKER_WIDTH 2

static bool is_blank(int c)
{
    return c == ' ' || c == '\t';
}

static int char_width(int c, long column, int tab_width)
{
    return c == '\t' ? tab_width - column % tab_width : 1;
}

static int line_indent(const Text *t, Layout layout, long line)
{
    long column = 0;
    for (long pos = text_line_start(t, line); is_blank(text_at(t, pos)); pos++)
        column += char_width(text_at(t, pos), column, layout.tab_width);
    bool too_deep = column > MAX_INDENT || column + MARKER_WIDTH > layout.width / 2;
    return MARKER_WIDTH + (too_deep ? 0 : column);
}

// Work out where a row that begins at row->start ends.
static void measure(const Text *t, Layout layout, Row *row)
{
    long line_end = text_line_end(t, row->line);
    row->end = line_end;
    row->last = true;
    bool wraps = layout.width > 0 && line_end - text_line_start(t, row->line) <= MAX_WRAPPED_LINE;
    if (!wraps)
        return;

    long column = row->indent;
    long word_start = row->start;
    // The last column is kept free, so the cursor fits after the last character.
    long limit = layout.width > MARKER_WIDTH + 2 ? layout.width - 1 : MARKER_WIDTH + 2;
    for (long pos = row->start; pos < line_end; pos++) {
        int c = text_at(t, pos);
        column += char_width(c, column, layout.tab_width);
        if (column > limit && pos > row->start) {
            bool whole_word = word_start > row->start && pos - word_start <= MAX_WORD;
            row->end = whole_word ? word_start : pos;
            row->last = false;
            return;
        }
        if (is_blank(c))
            word_start = pos + 1;
    }
}

static Row first_row(const Text *t, Layout layout, long line)
{
    Row row = {.line = line, .start = text_line_start(t, line)};
    measure(t, layout, &row);
    return row;
}

static Row row_after(const Text *t, Layout layout, Row row)
{
    row.start = row.end;
    row.indent = line_indent(t, layout, row.line);
    measure(t, layout, &row);
    return row;
}

Row row_at(const Text *t, Layout layout, long pos)
{
    Row row = first_row(t, layout, text_line_of(t, pos));
    while (!row.last && pos >= row.end)
        row = row_after(t, layout, row);
    return row;
}

bool row_down(const Text *t, Layout layout, Row *row)
{
    if (!row->last) {
        *row = row_after(t, layout, *row);
        return true;
    }
    if (row->line + 1 >= text_line_count(t))
        return false;
    *row = first_row(t, layout, row->line + 1);
    return true;
}

bool row_up(const Text *t, Layout layout, Row *row)
{
    if (row->start == 0)
        return false;
    *row = row_at(t, layout, text_prev(t, row->start));
    return true;
}

long row_column(Text *t, Layout layout, const Row *row, long pos)
{
    if (row->start == text_line_start(t, row->line))
        return text_column(t, pos, layout.tab_width);
    long column = row->indent;
    for (long i = row->start; i < pos; i++)
        column += char_width(text_at(t, i), column, layout.tab_width);
    return column;
}

long row_pos(const Text *t, Layout layout, const Row *row, long column)
{
    long at = row->indent;
    long pos = row->start;
    long last = row->last ? row->end : text_prev(t, row->end);
    while (pos < last) {
        at += char_width(text_at(t, pos), at, layout.tab_width);
        if (at > column)
            break;
        pos = text_next(t, pos);
    }
    return pos;
}
