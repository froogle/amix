// What the mouse does.
#include "commands.h"
#include "splits.h"

static Split *split_at(int x, int y)
{
    for (Split *split = first_split(); split; split = next_split(split)) {
        const View *view = split->view;
        bool inside = x >= view->x && x < view->x + view->width && y >= view->y && y < view->y + view->height;
        if (inside)
            return split;
    }
    return NULL;
}

// The character shown there. Past the end of a row, or of the text, it is the last one.
static long pos_at(const View *view, int x, int y)
{
    const Text *t = &view->doc->text;
    Layout layout = view_layout(view);
    Row row = row_at(t, layout, view->top);
    for (int below = y - view->y; below > 0 && row_down(t, layout, &row); below--) {
    }
    int column = x - view->x - gutter_width(view);
    return row_pos(t, layout, &row, (column > 0 ? column : 0) + shown_from(view, row.line));
}

static void put_primary_cursor(long pos)
{
    Selection after = {0};
    selection_add(&after, range_put_cursor(current_text(), selection_primary(&ed.view->selection), pos, true));
    set_selection(&after);
}

static void add_cursor(long pos)
{
    Selection after = {0};
    if (!selection_copy(&after, &ed.view->selection)) {
        show_error("Out of memory");
        return;
    }
    selection_add(&after, range_make(pos, pos));
    after.primary = after.count - 1;
    set_selection(&after);
}

void editor_press(int x, int y, bool add)
{
    Split *split = split_at(x, y);
    if (!split || x < split->view->x + gutter_width(split->view))
        return;
    focus_split(split);
    long pos = pos_at(ed.view, x, y);
    if (add) {
        add_cursor(pos);
    } else if (is_extending()) {
        put_primary_cursor(pos);
    } else {
        Selection after = {0};
        selection_add(&after, range_make(pos, pos));
        set_selection(&after);
    }
    ed.fresh_indent = false;
    scroll_to_cursor(ed.view);
}

void editor_drag(int x, int y)
{
    if (split_at(x, y) != ed.view->split)
        return;
    put_primary_cursor(pos_at(ed.view, x, y));
    scroll_to_cursor(ed.view);
}

void editor_wheel(int x, int y, int rows)
{
    Split *split = split_at(x, y);
    if (!split)
        return;
    View *focused = ed.view;
    ed.view = split->view;
    scroll_rows(rows);
    ed.view = focused;
}
