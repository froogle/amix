// Putting the grid on screen: as little drawing as possible, in pens the
// screen has.
#include <stdlib.h>
#include <string.h>

#include "pens.h"
#include "screen.h"
#include "theme.h"
#include "typing.h"

// A screen made of cells, that does what the Amiga's would.
static Grid shown, next, screen;
static long cells_drawn, scrolls;

static Cell *on_screen(int x, int y)
{
    check(x >= 0 && y >= 0 && x < screen.width && y < screen.height);
    return &screen.cells[y * screen.width + x];
}

static void scroll(Area area, int rows)
{
    scrolls++;
    for (int i = 0; i < area.height; i++) {
        int y = rows > 0 ? i : area.height - 1 - i;
        bool there = y + rows >= 0 && y + rows < area.height;
        for (int x = area.x; x < area.x + area.width; x++)
            *on_screen(x, area.y + y) = there ? *on_screen(x, area.y + y + rows) : (Cell){.c = '?'};
    }
}

static void text(int x, int y, const char *text, int len, Cell style)
{
    cells_drawn += len;
    for (int i = 0; i < len; i++)
        *on_screen(x + i, y) = (Cell){text[i], style.fg, style.bg, style.mods};
    // Bold letters spill onto the next cell.
    if (style.mods & BOLD && x + len < screen.width)
        on_screen(x + len, y)->c = '?';
}

static void blank(int x, int y, int len, Cell style)
{
    for (int i = 0; i < len; i++)
        *on_screen(x + i, y) = (Cell){' ', style.fg, style.bg, style.mods};
}

static const Painter painter = {scroll, text, blank};

static void update(void)
{
    cells_drawn = scrolls = 0;
    render(&next);
    screen_update(&shown, &next, &painter);
    check(memcmp(screen.cells, next.cells, (long)next.width * next.height * sizeof *next.cells) == 0);
}

static void set_size(int width, int height)
{
    editor_resize(width, height);
    check(grid_resize(&shown, width, height) && grid_resize(&next, width, height) && grid_resize(&screen, width, height));
}

static void open_lines_of_text(int count)
{
    Buf lines = {0};
    for (int i = 0; i < count; i++)
        buf_printf(&lines, "%*sline %d of the text\n", (int)pick(4), "", i);
    open_marked(buf_string(&lines));
    buf_free(&lines);
    ed.settings.line_numbers = LINE_NUMBERS_RELATIVE;
    set_size(60, 30);
}

static void stop(void)
{
    close_editor();
    grid_free(&shown);
    grid_free(&next);
    grid_free(&screen);
}

static void only_what_changed_is_drawn(void)
{
    open_lines_of_text(100);
    update();
    update();
    check(cells_drawn == 0 && scrolls == 0);
    press("l");
    update();
    check(cells_drawn < 20);
    // Scrolling by a line, whichever way the lines are numbered.
    ed.settings.scrolloff = 999;
    press("30j");
    update();
    press("j");
    update();
    check(scrolls == 1 && cells_drawn < 150);
    press("k");
    update();
    check(scrolls == 1 && cells_drawn < 150);
    ed.settings.line_numbers = LINE_NUMBERS_ABSOLUTE;
    update();
    press("4j");
    update();
    check(scrolls == 1 && cells_drawn < 120);
    press("ge");
    update();
    stop();
}

// The lines below a new one near the bottom are right already.
static void a_new_line_near_the_bottom(void)
{
    open_lines_of_text(100);
    ed.settings.line_numbers = LINE_NUMBERS_ABSOLUTE;
    press("40ji");
    update();
    press("<ret>");
    update();
    check(scrolls == 1);
    check(cells_drawn < 100);
    stop();
}

static void any_keys_give_the_right_screen(void)
{
    static const char *const keys[] = {
        "j", "k", "5j", "7k", "<C-d>", "<C-u>", "<C-f>", "<C-b>", "gg", "ge", "x", "d", "u", "yp", "ofresh<esc>", "%", ";",
        "<C-w>v", "<C-w>s", "<C-w>w", "<C-w>q", "C", ",", "w", "v", "J", ">",
    };
    open_lines_of_text(60);
    theme.styles[UI_SELECTION_PRIMARY].mods = BOLD;
    for (int i = 0; i < 600; i++) {
        press(keys[pick(sizeof keys / sizeof *keys)]);
        if (i % 50 == 49) {
            ed.settings.soft_wrap = pick(2);
            ed.settings.line_numbers = pick(3);
            set_size(1 + pick(70), 2 + pick(30));
        }
        update();
    }
    stop();
}

static void growing_without_memory(void)
{
    Grid grid = {0};
    check(grid_resize(&grid, 20, 10));
    mem_fail_at = 1;
    check(!grid_resize(&grid, 30, 10) && grid.width == 20 && grid.height == 10);
    mem_fail_at = 1;
    check(grid_resize(&grid, 10, 20)); // there is room for that already
    mem_fail_at = 0;
    grid_free(&grid);
}

// ---- Pens

static const long workbench[] = {0xaaaaaa, 0x000000, 0xffffff, 0x6688bb, 0xee4444, 0x55dd55, 0x0044dd, 0xee9e00};

static int shown_bg(const Pens *pens, StyleName name)
{
    int color = theme.styles[name].bg ? theme.styles[name].bg : theme.styles[UI_TEXT].fg;
    return pens->pen[color];
}

static void few_pens_stay_readable(void)
{
    theme_use_default();
    for (int count = 2; count <= 8; count *= 2) {
        Pens pens = {0};
        choose_pens(workbench, count, &pens);
        for (int fg = 1; fg <= theme.color_count; fg++) {
            check(pens.pen[fg] < count);
            for (int bg = 1; bg <= theme.color_count; bg++)
                check(text_pen(&pens, fg, bg) != pens.pen[bg] && text_pen(&pens, fg, bg) < count);
        }
        // Selected text is black on Workbench's blue: grey can hardly be read there.
        if (count == 4)
            check(text_pen(&pens, theme.styles[UI_TEXT].fg, theme.styles[UI_SELECTION].bg) == 1);
        int background = pens.pen[theme.styles[UI_TEXT].bg], selected = shown_bg(&pens, UI_SELECTION_PRIMARY);
        check(selected != background);
        for (StyleName cursor = UI_CURSOR; cursor <= UI_CURSOR_PRIMARY_INSERT; cursor++) {
            check(shown_bg(&pens, cursor) != background);
            check(count == 2 || shown_bg(&pens, cursor) != selected);
        }
    }
}

static void enough_pens_give_every_color(void)
{
    theme_use_default();
    long screen_colors[256];
    Pens pens = {0};
    for (int i = 0; i < 256; i++)
        screen_colors[i] = i < 100 ? 0x010101 * i : theme.colors[1 + (255 - i) % theme.color_count];
    choose_pens(screen_colors, 256, &pens);
    for (int i = 1; i <= theme.color_count; i++)
        check(screen_colors[pens.pen[i]] == theme.colors[i]);
}

void tests(void)
{
    only_what_changed_is_drawn();
    a_new_line_near_the_bottom();
    any_keys_give_the_right_screen();
    growing_without_memory();
    few_pens_stay_readable();
    enough_pens_give_every_color();
}
