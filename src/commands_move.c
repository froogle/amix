// Movement commands.
#include "commands.h"

static Range put_cursor(Range r, long pos)
{
    return range_put_cursor(current_text(), r, pos, is_extending());
}

static long cursor_of(Range r)
{
    return range_cursor(current_text(), r);
}

static Range left(Range r)
{
    long pos = cursor_of(r);
    for (long i = repeat_count(); i > 0 && pos > 0; i--)
        pos = text_prev(current_text(), pos);
    return put_cursor(r, pos);
}

static Range right(Range r)
{
    long pos = cursor_of(r);
    for (long i = repeat_count(); i > 0 && pos < text_len(current_text()); i--)
        pos = text_next(current_text(), pos);
    return put_cursor(r, pos);
}

void move_left(void)
{
    map_ranges(left);
}

void move_right(void)
{
    map_ranges(right);
}

// ---- Up and down

static Range vertically(Range r, Layout layout, long rows)
{
    Text *t = current_text();
    long cursor = cursor_of(r);
    Row row = row_at(t, layout, cursor);
    long column = r.column == NO_COLUMN ? row_column(t, layout, &row, cursor) : r.column;
    for (; rows > 0 && row_down(t, layout, &row); rows--) {
    }
    for (; rows < 0 && row_up(t, layout, &row); rows++) {
    }
    bool on_empty_last_line = row.start == text_len(t);
    if (is_extending() && on_empty_last_line)
        return r;
    Range moved = put_cursor(r, row_pos(t, layout, &row, column));
    moved.column = column;
    return moved;
}

static Range down(Range r)
{
    return vertically(r, view_layout(ed.view), repeat_count());
}

static Range up(Range r)
{
    return vertically(r, view_layout(ed.view), -repeat_count());
}

static Layout unwrapped(void)
{
    return (Layout){0, ed.settings.tab_width};
}

static Range line_down(Range r)
{
    return vertically(r, unwrapped(), repeat_count());
}

static Range line_up(Range r)
{
    return vertically(r, unwrapped(), -repeat_count());
}

void move_down(void)
{
    map_ranges(down);
}

void move_up(void)
{
    map_ranges(up);
}

void move_line_down(void)
{
    map_ranges(line_down);
}

void move_line_up(void)
{
    map_ranges(line_up);
}

// ---- Words

static Range by_word(Range r, WordTarget target, bool big)
{
    Range word = motion_word(current_text(), r, target, big, repeat_count());
    return is_extending() ? put_cursor(r, cursor_of(word)) : word;
}

#define WORD_COMMAND(name, target, big)             \
    static Range name##_range(Range r)              \
    {                                               \
        return by_word(r, target, big);             \
    }                                               \
    void name(void)                                 \
    {                                               \
        map_ranges(name##_range);                   \
    }

WORD_COMMAND(next_word_start, WORD_START_NEXT, false)
WORD_COMMAND(next_word_end, WORD_END_NEXT, false)
WORD_COMMAND(prev_word_start, WORD_START_PREV, false)
WORD_COMMAND(next_big_word_start, WORD_START_NEXT, true)
WORD_COMMAND(next_big_word_end, WORD_END_NEXT, true)
WORD_COMMAND(prev_big_word_start, WORD_START_PREV, true)

// ---- Finding a character

static Range find_char(Range r)
{
    long cursor = cursor_of(r);
    long found = motion_find(current_text(), cursor, ed.last_find, repeat_count());
    if (found < 0)
        return r;
    Range from = is_extending() ? r : range_make(cursor, cursor);
    return range_put_cursor(current_text(), from, found, true);
}

static void find_typed_char(int key)
{
    if (key == KEY_ENTER)
        key = '\n';
    if (key > 255)
        return;
    ed.last_find.wanted = key;
    map_ranges(find_char);
}

static void ask_for_char(bool forward, bool onto)
{
    ed.last_find = (FindChar){0, forward, onto};
    ed.on_key = find_typed_char;
}

void find_next_char(void)
{
    ask_for_char(true, true);
}

void find_prev_char(void)
{
    ask_for_char(false, true);
}

void till_next_char(void)
{
    ask_for_char(true, false);
}

void till_prev_char(void)
{
    ask_for_char(false, false);
}

void repeat_last_find(void)
{
    if (ed.last_find.wanted)
        map_ranges(find_char);
}

// ---- Within a line

static long cursor_line(Range r)
{
    return text_line_of(current_text(), cursor_of(r));
}

static Range line_start(Range r)
{
    return put_cursor(r, text_line_start(current_text(), cursor_line(r)));
}

static Range line_end(Range r)
{
    long line = cursor_line(r);
    long start = text_line_start(current_text(), line);
    long last = text_prev(current_text(), text_line_end(current_text(), line));
    return put_cursor(r, last > start ? last : start);
}

static Range line_first_nonblank(Range r)
{
    return put_cursor(r, first_nonblank(current_text(), cursor_line(r)));
}

static Range line_column(Range r)
{
    Row row = row_at(current_text(), unwrapped(), cursor_of(r));
    return put_cursor(r, row_pos(current_text(), unwrapped(), &row, repeat_count() - 1));
}

void goto_line_start(void)
{
    map_ranges(line_start);
}

void goto_line_end(void)
{
    map_ranges(line_end);
}

void goto_first_nonblank(void)
{
    map_ranges(line_first_nonblank);
}

void goto_column(void)
{
    map_ranges(line_column);
}

// ---- Around the file

static void put_every_cursor(long pos)
{
    Selection *selection = &ed.view->selection;
    for (long i = 0; i < selection->count; i++)
        selection->ranges[i] = put_cursor(selection->ranges[i], pos);
    selection_tidy(selection, current_text());
}

void goto_line(void)
{
    if (ed.count == 0)
        return;
    long line = ed.count - 1, last = last_real_line(current_text());
    put_every_cursor(text_line_start(current_text(), line < last ? line : last));
}

void goto_file_start(void)
{
    if (ed.count > 0)
        goto_line();
    else
        put_every_cursor(0);
}

void goto_last_line(void)
{
    put_every_cursor(text_line_start(current_text(), last_real_line(current_text())));
}

// ---- Around the window

// The row `rows` below the top one, or the last there is.
static Row row_in_window(int rows)
{
    Row row = row_at(current_text(), view_layout(ed.view), ed.view->top);
    for (; rows > 0 && row_down(current_text(), view_layout(ed.view), &row); rows--) {
    }
    return row;
}

static int window_margin(void)
{
    int most = (ed.view->height - 1) / 2;
    return ed.settings.scrolloff < most ? ed.settings.scrolloff : most;
}

void goto_window_top(void)
{
    put_every_cursor(row_in_window(window_margin() + repeat_count() - 1).start);
}

void goto_window_center(void)
{
    put_every_cursor(row_in_window((ed.view->height - 1) / 2).start);
}

void goto_window_bottom(void)
{
    put_every_cursor(row_in_window(ed.view->height - 1 - window_margin() - (repeat_count() - 1)).start);
}

static void scroll_view(long rows)
{
    Row top = row_at(current_text(), view_layout(ed.view), ed.view->top);
    for (; rows > 0 && row_down(current_text(), view_layout(ed.view), &top); rows--) {
    }
    for (; rows < 0 && row_up(current_text(), view_layout(ed.view), &top); rows++) {
    }
    ed.view->top = top.start;
}

// Move the window and take the cursor along.
static void scroll_with_cursor(long rows)
{
    scroll_view(rows);
    ed.count = rows < 0 ? -rows : rows;
    map_ranges(rows < 0 ? up : down);
}

void page_up(void)
{
    scroll_with_cursor(-repeat_count() * ed.view->height);
}

void page_down(void)
{
    scroll_with_cursor(repeat_count() * ed.view->height);
}

void half_page_up(void)
{
    scroll_with_cursor(-repeat_count() * (ed.view->height / 2));
}

void half_page_down(void)
{
    scroll_with_cursor(repeat_count() * (ed.view->height / 2));
}
