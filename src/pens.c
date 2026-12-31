#include "pens.h"

#include <stdbool.h>

// How different two colours look. The eye sees green best.
static long distance(long a, long b)
{
    long red = (a >> 16 & 255) - (b >> 16 & 255);
    long green = (a >> 8 & 255) - (b >> 8 & 255);
    long blue = (a & 255) - (b & 255);
    return 2 * red * red + 4 * green * green + 3 * blue * blue;
}

typedef struct {
    int pens[3];
    int count;
} Taken;

static bool is_taken(const Taken *taken, int pen)
{
    for (int i = 0; i < taken->count; i++)
        if (taken->pens[i] == pen)
            return true;
    return false;
}

// The nearest pen that isn't taken, or -1 when all are.
static int nearest(const long *screen, int count, long color, const Taken *taken)
{
    int best = -1;
    long best_distance = 0;
    for (int pen = 0; pen < count; pen++) {
        if (is_taken(taken, pen))
            continue;
        long d = distance(screen[pen], color);
        if (best < 0 || d < best_distance) {
            best = pen;
            best_distance = d;
        }
    }
    return best;
}

void choose_pens(const long *screen, int count, Pens *result)
{
    unsigned char *pens = result->pen;
    Taken taken = {.count = 0};
    for (int i = 1; i <= theme.color_count; i++)
        pens[i] = nearest(screen, count, theme.colors[i], &taken);

    // The background, text, selection and cursor must all differ. With too
    // few pens for that, the first ones in this list matter most.
    int background = theme.styles[UI_TEXT].bg, text = theme.styles[UI_TEXT].fg;
    const StyleName over_text[] = {
        UI_SELECTION, UI_SELECTION_PRIMARY,
        UI_CURSOR, UI_CURSOR_SELECT, UI_CURSOR_INSERT,
        UI_CURSOR_PRIMARY, UI_CURSOR_PRIMARY_SELECT, UI_CURSOR_PRIMARY_INSERT,
    };
    taken = (Taken){{pens[background]}, 1};
    if (is_taken(&taken, pens[text]))
        pens[text] = nearest(screen, count, theme.colors[text], &taken);
    for (unsigned i = 0; i < sizeof over_text / sizeof *over_text; i++) {
        int color = theme.styles[over_text[i]].bg;
        bool is_cursor = over_text[i] >= UI_CURSOR;
        taken = (Taken){{pens[background], is_cursor ? pens[theme.styles[UI_SELECTION_PRIMARY].bg] : pens[text]}, 2};
        if (color == 0 || color == background || !is_taken(&taken, pens[color]))
            continue;
        int pen = nearest(screen, count, theme.colors[color], &taken);
        pens[color] = pen >= 0 ? pen : pens[text];
    }
    for (int i = 1; i <= theme.color_count; i++)
        result->looks[i] = screen[pens[i]];
}

static int brightness(long color)
{
    return ((color >> 16 & 255) * 2 + (color >> 8 & 255) * 5 + (color & 255)) >> 3;
}

static int contrast(long a, long b)
{
    int difference = brightness(a) - brightness(b);
    return difference < 0 ? -difference : difference;
}

int text_pen(const Pens *pens, int fg, int bg)
{
    int background = theme.styles[UI_TEXT].bg, text = theme.styles[UI_TEXT].fg;
    long behind = pens->looks[bg];
    bool same = pens->pen[fg] == pens->pen[bg];
    bool faded = contrast(pens->looks[fg], behind) * 2 < contrast(theme.colors[fg], theme.colors[bg]);
    if (!same && !faded)
        return pens->pen[fg];
    bool text_is_clearer = contrast(pens->looks[text], behind) > contrast(pens->looks[background], behind);
    return pens->pen[text_is_clearer ? text : background];
}
