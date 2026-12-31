// Commands that shape selections without changing text.
#include "commands.h"

// Past the last character there is nothing to extend, so take that one.
static Range off_the_end(Range r)
{
    bool at_end = r.anchor == r.head && r.head == text_len(current_text());
    return at_end ? range_make(text_prev(current_text(), r.head), r.head) : r;
}

void enter_select_mode(void)
{
    if (ed.mode == MODE_SELECT) {
        ed.mode = MODE_NORMAL;
        return;
    }
    map_ranges(off_the_end);
    ed.mode = MODE_SELECT;
}

void exit_select_mode(void)
{
    ed.mode = MODE_NORMAL;
}

// ---- Whole lines

static Range select_line_below(Range r)
{
    Text *t = current_text();
    long first, last;
    range_lines(t, r, &first, &last);
    long from = text_line_start(t, first), to = text_line_start(t, last + 1);
    bool already = range_from(r) == from && range_to(r) == to;
    return range_make(from, text_line_start(t, last + repeat_count() + (already ? 1 : 0)));
}

static Range to_line_bounds(Range r)
{
    long first, last;
    range_lines(current_text(), r, &first, &last);
    return range_facing(text_line_start(current_text(), first), text_line_start(current_text(), last + 1), r);
}

static Range inside_line_bounds(Range r)
{
    Text *t = current_text();
    long first, last;
    range_lines(t, r, &first, &last);
    if (first == last)
        return r;
    long from = text_line_start(t, first), to = text_line_start(t, last + 1);
    if (from != range_from(r))
        from = text_line_start(t, first + 1);
    if (to != range_to(r))
        to = text_line_start(t, last);
    return range_facing(from, to, r);
}

void extend_line_below(void)
{
    map_ranges(select_line_below);
}

void extend_to_line_bounds(void)
{
    map_ranges(to_line_bounds);
}

void shrink_to_line_bounds(void)
{
    map_ranges(inside_line_bounds);
}

// ---- One range at a time

static Range collapse(Range r)
{
    long cursor = range_cursor(current_text(), r);
    return range_make(cursor, cursor);
}

static Range flip(Range r)
{
    return range_make(r.head, r.anchor);
}

static Range face_forward(Range r)
{
    return range_make(range_from(r), range_to(r));
}

void collapse_selection(void)
{
    map_ranges(collapse);
}

void flip_selections(void)
{
    map_ranges(flip);
}

void ensure_forward(void)
{
    map_ranges(face_forward);
}

void select_all(void)
{
    Selection all = {0};
    selection_add(&all, range_make(0, text_len(current_text())));
    set_selection(&all);
}

// ---- Which ranges there are

void keep_primary_selection(void)
{
    Selection *selection = &ed.view->selection;
    selection->ranges[0] = selection_primary(selection);
    selection->count = 1;
    selection->primary = 0;
}

void remove_primary_selection(void)
{
    Selection *selection = &ed.view->selection;
    if (selection->count == 1) {
        show_error("no selections remaining");
        return;
    }
    for (long i = selection->primary; i + 1 < selection->count; i++)
        selection->ranges[i] = selection->ranges[i + 1];
    selection->count--;
    if (selection->primary == selection->count)
        selection->primary--;
}

void rotate_selections_forward(void)
{
    Selection *selection = &ed.view->selection;
    selection->primary = (selection->primary + repeat_count()) % selection->count;
}

void rotate_selections_backward(void)
{
    Selection *selection = &ed.view->selection;
    long back = repeat_count() % selection->count;
    selection->primary = (selection->primary + selection->count - back) % selection->count;
}

typedef struct {
    long line, column;
} Place;

static Place place_of(long pos)
{
    return (Place){text_line_of(current_text(), pos), text_column(current_text(), pos, ed.view->doc->tab_width)};
}

// The character at a place, or -1 if that line doesn't exist or is too short.
static long pos_at(Place place)
{
    Text *t = current_text();
    if (place.line < 0 || place.line >= text_line_count(t))
        return -1;
    Layout layout = {0, ed.view->doc->tab_width};
    Row row = row_at(t, layout, text_line_start(t, place.line));
    long pos = row_pos(t, layout, &row, place.column);
    return row_column(t, layout, &row, pos) == place.column ? pos : -1;
}

// Add copies of r on the next lines that are long enough to hold it.
static void add_copies(Selection *to, Range r, int direction, bool is_primary)
{
    Text *t = current_text();
    long anchor_char = range_is_forward(r) ? r.anchor : text_prev(t, r.anchor);
    Place head = place_of(range_cursor(t, r)), anchor = place_of(anchor_char);
    long lines = head.line > anchor.line ? head.line - anchor.line : anchor.line - head.line;
    long step = (lines + 1) * direction;
    long wanted = repeat_count();
    while (wanted > 0 && !to->failed) {
        head.line += step;
        anchor.line += step;
        bool outside = head.line < 0 || anchor.line < 0 || head.line >= text_line_count(t) || anchor.line >= text_line_count(t);
        if (outside)
            return;
        long new_head = pos_at(head), new_anchor = pos_at(anchor);
        if (new_head < 0 || new_anchor < 0)
            continue;
        if (is_primary)
            to->primary = to->count;
        selection_add(to, range_put_cursor(t, range_make(new_anchor, new_anchor), new_head, true));
        wanted--;
    }
}

static void copy_selection(int direction)
{
    const Selection *selection = &ed.view->selection;
    Selection next = {0};
    for (long i = 0; i < selection->count && !next.failed; i++) {
        bool is_primary = i == selection->primary;
        if (is_primary)
            next.primary = next.count;
        selection_add(&next, selection->ranges[i]);
        add_copies(&next, selection->ranges[i], direction, is_primary);
    }
    set_selection(&next);
}

void copy_selection_below(void)
{
    copy_selection(1);
}

void copy_selection_above(void)
{
    copy_selection(-1);
}

void split_selection_on_newline(void)
{
    Text *t = current_text();
    const Selection *selection = &ed.view->selection;
    Selection next = {0};
    for (long i = 0; i < selection->count; i++) {
        long from = range_from(selection->ranges[i]), to = range_to(selection->ranges[i]);
        if (i == selection->primary)
            next.primary = next.count;
        if (from == to)
            selection_add(&next, selection->ranges[i]);
        while (from < to && !next.failed) {
            long line_end = text_line_end(t, text_line_of(t, from));
            selection_add(&next, range_make(from, line_end < to ? line_end : to));
            from = text_next(t, line_end);
        }
    }
    set_selection(&next);
}

void merge_selections(void)
{
    Selection *selection = &ed.view->selection;
    for (long i = 1; i < selection->count; i++)
        selection->ranges[0] = range_merge(selection->ranges[0], selection->ranges[i]);
    selection->count = 1;
    selection->primary = 0;
}

void merge_touching_selections(void)
{
    Selection *selection = &ed.view->selection;
    long kept = 0, primary = 0;
    for (long i = 1; i < selection->count; i++) {
        Range *last = &selection->ranges[kept], next = selection->ranges[i];
        if (range_to(*last) == range_from(next))
            *last = range_merge(*last, next);
        else
            selection->ranges[++kept] = next;
        if (i == selection->primary)
            primary = kept;
    }
    selection->count = kept + 1;
    selection->primary = primary;
}

static bool is_space(long pos)
{
    CharKind kind = char_kind(text_at(current_text(), pos));
    return kind == CHAR_BLANK || kind == CHAR_LINE_END;
}

void trim_selections(void)
{
    const Selection *selection = &ed.view->selection;
    Selection next = {0};
    bool primary_kept = false;
    for (long i = 0; i < selection->count; i++) {
        long from = range_from(selection->ranges[i]), to = range_to(selection->ranges[i]);
        while (from < to && is_space(from))
            from++;
        while (to > from && is_space(to - 1))
            to--;
        if (from == to)
            continue;
        if (i == selection->primary || !primary_kept)
            next.primary = next.count;
        primary_kept = primary_kept || i == selection->primary;
        selection_add(&next, range_facing(from, to, selection->ranges[i]));
    }
    if (next.count > 0) {
        set_selection(&next);
        return;
    }
    // Nothing but blanks was selected.
    selection_free(&next);
    collapse_selection();
    keep_primary_selection();
}
