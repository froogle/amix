// What the mouse does.
#include "commands.h"
#include "prompt.h"
#include "splits.h"

// Nowhere while something is typed at the bottom or put back later: that may
// move the cursor.
static Split *split_at(int x, int y)
{
    if (prompt.is_open || ed.on_escape)
        return NULL;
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

// Where the button was pressed or the mouse last dragged to.
static int last_x, last_y;

static Range primary_reaching(long pos)
{
    return range_put_cursor(current_text(), selection_primary(&ed.view->selection), pos, true);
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
    last_x = x;
    last_y = y;
    if (!split || x < split->view->x + gutter_width(split->view))
        return;
    focus_split(split);
    long pos = pos_at(ed.view, x, y);
    if (add) {
        add_cursor(pos);
    } else {
        Selection after = {0};
        selection_add(&after, is_extending() ? primary_reaching(pos) : range_make(pos, pos));
        set_selection(&after);
    }
    ed.fresh_indent = false;
    scroll_to_cursor(ed.view);
}

bool editor_drag(int x, int y)
{
    // On the same character nothing changes, even when the press scrolled and
    // put other text there.
    bool moved = x != last_x || y != last_y;
    if (!moved || split_at(x, y) != ed.view->split)
        return false;
    last_x = x;
    last_y = y;
    Selection after = {0};
    if (!selection_copy(&after, &ed.view->selection)) {
        show_error("Out of memory");
        return true;
    }
    after.ranges[after.primary] = primary_reaching(pos_at(ed.view, x, y));
    set_selection(&after);
    scroll_to_cursor(ed.view);
    return true;
}

void editor_wheel(int x, int y, int steps)
{
    Split *split = split_at(x, y);
    if (!split)
        return;
    View *focused = ed.view;
    ed.view = split->view;
    scroll_rows((long)steps * ed.settings.scroll_lines);
    ed.view = focused;
}
