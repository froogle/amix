// Colours and lettering for each part of the screen.
#ifndef THEME_H
#define THEME_H

enum { BOLD = 1, ITALIC = 2, UNDERLINED = 4, REVERSED = 8 };

// Colours are places in the theme's list. 0 leaves what is beneath.
typedef struct {
    unsigned char fg, bg, mods;
} Style;

typedef enum {
    UI_TEXT, // with the background; everything else goes over it
    UI_LINENR,
    UI_LINENR_SELECTED,
    UI_SELECTION,
    UI_SELECTION_PRIMARY,
    // One for each mode, in the order of Mode.
    UI_CURSOR,
    UI_CURSOR_SELECT,
    UI_CURSOR_INSERT,
    UI_CURSOR_PRIMARY,
    UI_CURSOR_PRIMARY_SELECT,
    UI_CURSOR_PRIMARY_INSERT,
    UI_STATUSLINE,
    UI_STATUSLINE_INACTIVE,
    UI_WINDOW,
    UI_WRAP,
    UI_ERROR,
    STYLE_COUNT
} StyleName;

#define MAX_COLORS 64

typedef struct {
    long colors[MAX_COLORS]; // 0xRRGGBB, from place 1 on
    int color_count;
    Style styles[STYLE_COUNT];
} Theme;

extern Theme theme;

void theme_use_default(void);
// `top` where it says something, `under` where it doesn't.
Style style_over(Style under, Style top);

#endif
