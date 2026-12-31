#include "screen.h"

#include <string.h>

#include "editor.h"
#include "theme.h"

static bool same_cell(const Cell *a, const Cell *b)
{
    return *(const WholeCell *)a == *(const WholeCell *)b;
}

static Cell *cell_at(const Grid *grid, int x, int y)
{
    return grid->cells + (long)y * grid->width + x;
}

// ---- Scrolling
//
// Moving what is there costs far less than drawing it again.

#define MAX_ROWS 256

// Every fourth cell is enough: this only finds how far to scroll, and what is
// still wrong afterwards gets drawn.
static unsigned int hash_row(const Grid *grid, Area area, int y)
{
    const WholeCell *cell = (const WholeCell *)cell_at(grid, area.x, y);
    unsigned int hash = 0;
    for (int i = 0; i < area.width; i += 4)
        hash = (hash << 5 | hash >> 27) ^ cell[i];
    return hash;
}

// How many rows of the area would be right if it moved up by `rows`.
static int count_right(const unsigned int *shown, const unsigned int *next, int height, int rows)
{
    int right = 0;
    int first = rows < 0 ? -rows : 0, end = rows < 0 ? height : height - rows;
    for (int y = first; y < end; y++)
        right += next[y] == shown[y + rows];
    return right;
}

// How many cells from the start of the row are right already.
static int count_same(const Cell *was, const Cell *now, int width)
{
    int count = 0;
    while (count < width && same_cell(&was[count], &now[count]))
        count++;
    return count;
}

static int count_unchanged(const Grid *shown, const Grid *next, Area area)
{
    int count = 0;
    for (int y = area.y; y < area.y + area.height; y++)
        count += count_same(cell_at(shown, area.x, y), cell_at(next, area.x, y), area.width) == area.width;
    return count;
}

// Leaves out the rows at the top and bottom that are right where they are, such
// as those above a new line. The first `margin` cells may be anything: they are
// line numbers, which take little time to draw.
static Area only_what_moves(const Grid *shown, const Grid *next, Area area, int margin)
{
    Area text = {area.x + margin, area.y, area.width - margin, 1};
    for (int side = 0; side < 2; side++)
        while (area.height > 1) {
            text.y = side == 0 ? area.y : area.y + area.height - 1;
            if (count_unchanged(shown, next, text) == 0)
                break;
            area.y += side == 0;
            area.height--;
        }
    return area;
}

static bool scroll_area(Grid *shown, const Grid *next, Area area, int margin, const Painter *painter)
{
    static unsigned int shown_rows[MAX_ROWS], next_rows[MAX_ROWS];
    if (area.height > MAX_ROWS || area.width <= 0 || count_unchanged(shown, next, area) > area.height / 2)
        return false;
    for (int y = 0; y < area.height; y++) {
        shown_rows[y] = hash_row(shown, area, area.y + y);
        next_rows[y] = hash_row(next, area, area.y + y);
    }
    int best = 0, best_right = count_right(shown_rows, next_rows, area.height, 0);
    int worth_it = best_right + area.height / 3;
    for (int rows = 1; rows < area.height; rows++)
        for (int way = -1; way <= 1; way += 2) {
            int right = count_right(shown_rows, next_rows, area.height, rows * way);
            if (right > best_right) {
                best_right = right;
                best = rows * way;
            }
        }
    if (best == 0 || best_right <= worth_it)
        return false;

    area = only_what_moves(shown, next, area, margin);
    if (area.height <= (best > 0 ? best : -best))
        return false;
    painter->scroll(area, best);
    int step = best > 0 ? 1 : -1;
    int y = best > 0 ? 0 : area.height - 1;
    for (int left = area.height; left > 0; left--, y += step) {
        int from = y + best;
        Cell *row = cell_at(shown, area.x, area.y + y);
        if (from >= 0 && from < area.height)
            memcpy(row, cell_at(shown, area.x, area.y + from), area.width * sizeof *row);
        else
            memset(row, 0, area.width * sizeof *row);
    }
    return true;
}

// Only the view with the keyboard scrolls, apart from when the mouse is over another.
static void scroll_focused_view(Grid *shown, const Grid *next, const Painter *painter)
{
    const View *view = ed.view;
    bool fits = view->x + view->width <= next->width && view->y + view->height <= next->height;
    if (!fits)
        return;
    Area all = {view->x, view->y, view->width, view->height};
    int gutter = gutter_width(view);
    if (scroll_area(shown, next, all, gutter, painter))
        return;
    // Relative line numbers stay put while the text moves.
    Area text = {view->x + gutter, view->y, view->width - gutter, view->height};
    if (gutter > 0)
        scroll_area(shown, next, text, 0, painter);
}

// ---- Drawing what is left

// Starting another run costs more than drawing this many cells again.
#define WORTH_JOINING 4
#define WORTH_BLANKING 4

static bool same_style(const Cell *a, const Cell *b)
{
    return a->fg == b->fg && a->bg == b->bg && a->mods == b->mods;
}

static bool is_blank(const Cell *cell)
{
    return cell->c == ' ' && !(cell->mods & UNDERLINED);
}

static void draw_run(int x, int y, const Cell *cells, int len, const Painter *painter)
{
    static char text[256];
    int letters = len;
    while (letters > 0 && is_blank(&cells[letters - 1]))
        letters--;
    if (len - letters < WORTH_BLANKING)
        letters = len;
    for (int done = 0; done < letters;) {
        int count = letters - done < (int)sizeof text ? letters - done : (int)sizeof text;
        for (int i = 0; i < count; i++)
            text[i] = cells[done + i].c;
        painter->text(x + done, y, text, count, cells[0]);
        done += count;
    }
    if (len > letters)
        painter->blank(x + letters, y, len - letters, cells[0]);
}

static void update_row(Grid *shown, const Grid *next, int y, const Painter *painter)
{
    Cell *was = cell_at(shown, 0, y);
    const Cell *now = cell_at(next, 0, y);
    int width = next->width;
    for (int x = 0; (x += count_same(was + x, now + x, width - x)) < width;) {
        int end = x + 1;
        for (int at = end; at < width && at <= end + WORTH_JOINING && same_style(&now[at], &now[x]); at++)
            if (!same_cell(&was[at], &now[at]))
                end = at + 1;
        draw_run(x, y, now + x, end - x, painter);
        // Bold letters are a little wider, and spill onto what comes next.
        if (now[x].mods & BOLD && end < width)
            was[end] = (Cell){0};
        for (; x < end; x++)
            was[x] = now[x];
    }
}

void screen_update(Grid *shown, const Grid *next, const Painter *painter)
{
    scroll_focused_view(shown, next, painter);
    for (int y = 0; y < next->height; y++)
        update_row(shown, next, y, painter);
}
