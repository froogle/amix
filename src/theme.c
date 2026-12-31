#include "theme.h"

#include <string.h>

Theme theme;

#define NONE (-1)

// Helix's own default theme.
static const struct {
    StyleName name;
    long fg, bg;
    int mods;
} defaults[] = {
    {UI_TEXT, 0xa4a0e8, 0x3b224c, 0},
    {UI_LINENR, 0x5a5977, NONE, 0},
    {UI_LINENR_SELECTED, 0xdbbfef, NONE, 0},
    {UI_SELECTION, NONE, 0x540099, 0},
    {UI_SELECTION_PRIMARY, NONE, 0x540099, 0},
    {UI_CURSOR, NONE, NONE, REVERSED},
    {UI_CURSOR_SELECT, NONE, 0x6f44f0, 0},
    {UI_CURSOR_INSERT, NONE, 0xffffff, 0},
    {UI_CURSOR_PRIMARY, NONE, NONE, REVERSED},
    {UI_CURSOR_PRIMARY_SELECT, NONE, 0x6f44f0, 0},
    {UI_CURSOR_PRIMARY_INSERT, NONE, 0xffffff, 0},
    {UI_STATUSLINE, 0xdbbfef, 0x281733, 0},
    {UI_STATUSLINE_INACTIVE, 0xa4a0e8, 0x281733, 0},
    {UI_WINDOW, 0x452859, NONE, 0},
    {UI_WRAP, 0x5a5977, NONE, 0},
    {UI_ERROR, 0xf47868, NONE, 0},
};

// The colour's place in the list, adding it if it is new.
static int place_of(long color)
{
    if (color == NONE)
        return 0;
    for (int i = 1; i <= theme.color_count; i++)
        if (theme.colors[i] == color)
            return i;
    if (theme.color_count + 1 == MAX_COLORS)
        return 0;
    theme.colors[++theme.color_count] = color;
    return theme.color_count;
}

void theme_use_default(void)
{
    memset(&theme, 0, sizeof theme);
    for (unsigned i = 0; i < sizeof defaults / sizeof *defaults; i++)
        theme.styles[defaults[i].name] = (Style){place_of(defaults[i].fg), place_of(defaults[i].bg), defaults[i].mods};
}

Style style_over(Style under, Style top)
{
    return (Style){top.fg ? top.fg : under.fg, top.bg ? top.bg : under.bg, under.mods | top.mods};
}
