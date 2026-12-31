// Rows: how a line of text is laid out on screen, wrapped or not.
#ifndef WRAP_H
#define WRAP_H

#include <stdbool.h>

#include "text.h"

typedef struct {
    int width;     // columns for text, or 0 when lines don't wrap
    int tab_width;
} Layout;

typedef struct {
    long line;
    long start;    // first character of the row
    long end;      // where the next row starts, or the line's end if last
    bool last;     // the last row of its line
    int indent;    // columns before the first character, on a wrapped row
} Row;

// The row that holds pos.
Row row_at(const Text *t, Layout layout, long pos);
// Step to the row below or above. False at the end or start of the text.
bool row_down(const Text *t, Layout layout, Row *row);
bool row_up(const Text *t, Layout layout, Row *row);

long row_column(const Text *t, Layout layout, const Row *row, long pos);
// The character at a column, or the row's last one if it is shorter.
long row_pos(const Text *t, Layout layout, const Row *row, long column);

#endif
