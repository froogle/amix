// Movement commands.
#include "commands.h"
#include "jumps.h"
#include "labels.h"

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
    return (Layout){0, ed.view->doc->tab_width};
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
    long found = motion_find(current_text(), cursor, ed.last_find, ed.last_motion_count);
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
    ed.last_find = ed.asked_find;
    ed.last_find.wanted = key;
    move_repeatably(find_char);
}

static void ask_for_char(bool forward, bool onto)
{
    ed.asked_find = (FindChar){0, forward, onto};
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

void repeat_last_motion(void)
{
    for (long n = repeat_count(); n > 0 && ed.last_motion; n--)
        map_ranges(ed.last_motion);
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
    long line = cursor_line(r), pos = first_nonblank(current_text(), line);
    bool all_blank = pos == text_line_end(current_text(), line);
    return all_blank ? r : put_cursor(r, pos);
}

static Range line_column(Range r)
{
    long line = cursor_line(r);
    long pos = text_line_start(current_text(), line), end = text_line_end(current_text(), line);
    for (long n = repeat_count() - 1; n > 0 && pos < end; n--)
        pos = text_next(current_text(), pos);
    return put_cursor(r, pos);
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

static void put_every_cursor(long pos, bool extend)
{
    Selection *selection = &ed.view->selection;
    for (long i = 0; i < selection->count; i++)
        selection->ranges[i] = range_put_cursor(current_text(), selection->ranges[i], pos, extend);
    selection_tidy(selection, current_text());
}

static void goto_counted_line(bool extend)
{
    long line = ed.count - 1, last = last_real_line(current_text());
    save_jump();
    put_every_cursor(text_line_start(current_text(), line < last ? line : last), extend);
}

void go_to_line_number(long number)
{
    ed.count = number > 0 ? number : 1;
    goto_counted_line(is_extending());
    ed.count = 0;
}

// As Helix, G doesn't extend.
void goto_line(void)
{
    if (ed.count > 0)
        goto_counted_line(false);
}

void goto_file_start(void)
{
    if (ed.count > 0) {
        goto_counted_line(is_extending());
        return;
    }
    save_jump();
    put_every_cursor(0, is_extending());
}

void goto_last_change(void)
{
    long pos = document_last_change(ed.view->doc);
    if (pos >= 0)
        put_every_cursor(pos, is_extending());
}

// ---- gw: going to a word by the two letters of its label

static int first_letter;

static void forget_labels(void)
{
    labels.count = 0;
}

static bool is_label_letter(int key)
{
    return key >= 'a' && key <= 'z';
}

static void take_second_letter(int key)
{
    long i = first_letter * LABEL_LETTERS + key - 'a';
    bool exists = is_label_letter(key) && i < labels.count;
    Range word = exists ? labels.words[i] : range_make(0, 0), old = selection_primary(&ed.view->selection);
    forget_labels();
    if (!exists)
        return;
    Selection next = {0};
    if (!is_extending())
        word = range_make(range_from(word), range_to(word));
    else if (range_is_forward(word))
        word.anchor = word.anchor < range_from(old) ? word.anchor : range_from(old);
    else
        word.anchor = word.anchor > range_to(old) ? word.anchor : range_to(old);
    selection_add(&next, word);
    set_selection(&next);
}

static void take_first_letter(int key)
{
    first_letter = key - 'a';
    if (!is_label_letter(key) || first_letter * LABEL_LETTERS >= labels.count) {
        forget_labels();
        return;
    }
    ed.on_key = take_second_letter;
    ed.on_escape = forget_labels;
}

void goto_word(void)
{
    const Text *t = current_text();
    long first = text_line_of(t, ed.view->top), below = first + ed.view->height;
    labels_find(t, cursor_of(selection_primary(&ed.view->selection)), text_line_start(t, first), text_line_start(t, below));
    if (labels.count == 0)
        return;
    ed.on_key = take_first_letter;
    ed.on_escape = forget_labels;
}

void goto_last_line(void)
{
    save_jump();
    put_every_cursor(text_line_start(current_text(), last_real_line(current_text())), is_extending());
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

// The last row there is, counted from the top of the window.
static int last_row_in_window(void)
{
    Row row = row_at(current_text(), view_layout(ed.view), ed.view->top);
    int count = 0;
    while (count < ed.view->height - 1 && row_down(current_text(), view_layout(ed.view), &row))
        count++;
    return count;
}

static void goto_window_row(long row)
{
    int highest, lowest, last = last_row_in_window();
    cursor_rows(ed.view, &highest, &lowest);
    if (row < highest)
        row = highest;
    if (row > last - highest)
        row = last - highest;
    put_every_cursor(row_in_window(row > 0 ? row : 0).start, is_extending());
}

void goto_window_top(void)
{
    int highest, lowest;
    cursor_rows(ed.view, &highest, &lowest);
    goto_window_row(highest + repeat_count() - 1);
}

void goto_window_center(void)
{
    goto_window_row(last_row_in_window() / 2);
}

void goto_window_bottom(void)
{
    int highest, lowest;
    cursor_rows(ed.view, &highest, &lowest);
    goto_window_row(last_row_in_window() - highest - (repeat_count() - 1));
}

// Scroll so that the cursor is this many rows from the top, if it may be there.
static void put_cursor_row_at(int row)
{
    Text *t = current_text();
    long cursor = cursor_of(selection_primary(&ed.view->selection));
    Row top = row_at(t, view_layout(ed.view), cursor);
    for (; row > 0 && row_up(t, view_layout(ed.view), &top); row--) {
    }
    ed.view->top = top.start;
}

void align_view_top(void)
{
    put_cursor_row_at(0);
}

void align_view_center(void)
{
    put_cursor_row_at(ed.view->height / 2);
}

void align_view_bottom(void)
{
    put_cursor_row_at(ed.view->height - 1);
}

// Scroll sideways so that the cursor is in the middle.
void align_view_middle(void)
{
    Text *t = current_text();
    long cursor = cursor_of(selection_primary(&ed.view->selection));
    Row row = row_at(t, view_layout(ed.view), cursor);
    long column = row_column(t, view_layout(ed.view), &row, cursor);
    int half = (ed.view->width - gutter_width(ed.view)) / 2;
    ed.view->left = column > half ? column - half : 0;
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

// Bring the primary cursor back inside the window after it has moved.
static void follow_window(void)
{
    Range *primary = &ed.view->selection.ranges[ed.view->selection.primary];
    int highest, lowest;
    cursor_rows(ed.view, &highest, &lowest);
    long cursor = cursor_of(*primary);
    lowest = ed.view->height - 1 - highest;
    Row first = row_in_window(highest), last = row_in_window(lowest);
    if (cursor < first.start)
        *primary = range_make(is_extending() ? primary->anchor : first.start, first.start);
    else if (cursor >= last.end && row_at(current_text(), view_layout(ed.view), cursor).start != last.start)
        *primary = range_make(is_extending() ? primary->anchor : last.start, last.start);
    selection_tidy(&ed.view->selection, current_text());
}

void scroll_rows(long rows)
{
    long top = ed.view->top;
    scroll_view(rows);
    if (ed.view->top != top)
        follow_window();
}

void scroll_up(void)
{
    scroll_rows(-repeat_count());
}

void scroll_down(void)
{
    scroll_rows(repeat_count());
}

void page_up(void)
{
    scroll_rows(-ed.view->height);
}

void page_down(void)
{
    scroll_rows(ed.view->height);
}

// Move the window and every cursor by the same number of rows.
static void half_page(int direction)
{
    int rows = ed.view->height / 2;
    scroll_view(direction * rows);
    ed.count = rows;
    map_ranges(direction < 0 ? up : down);
}

void half_page_up(void)
{
    half_page(-1);
}

void half_page_down(void)
{
    half_page(1);
}
