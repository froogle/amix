#include "window.h"

#include <graphics/gfxbase.h>
#include <graphics/gfxmacros.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>

#include "../app.h"
#include "../pens.h"
#include "../platform.h"
#include "../screen.h"

// A wide Workbench keeps some of its own room.
#define WIDEST 110
#define MAX_PENS 256

static struct Window *window;
static struct TextFont *font;
static struct TextFont *opened_font; // when the usual one won't do
static Grid shown, next;

// ---- Pens

static Pens pens;
static LONG shared[MAX_COLORS]; // pens to give back; -1 for none
static int shared_count;

static ULONG spread(long color, int shift)
{
    return (color >> shift & 255) * 0x01010101UL;
}

static void give_back_pens(void)
{
    for (int i = 1; i <= shared_count; i++)
        if (shared[i] >= 0)
            ReleasePen(window->WScreen->ViewPort.ColorMap, shared[i]);
    shared_count = 0;
}

void window_use_theme(void)
{
    give_back_pens();
    static ULONG table[MAX_PENS * 3];
    static long colors[MAX_PENS];
    struct ColorMap *map = window->WScreen->ViewPort.ColorMap;
    int depth = GetBitMapAttr(window->RPort->BitMap, BMA_DEPTH);
    int count = depth >= 8 ? MAX_PENS : 1 << depth;
    if (count > map->Count)
        count = map->Count;

    // Ask for each colour, so that the screen has it if there is a pen free.
    for (int i = 1; i <= theme.color_count; i++) {
        long color = theme.colors[i];
        shared[i] = ObtainBestPen(map, spread(color, 16), spread(color, 8), spread(color, 0), OBP_Precision, PRECISION_EXACT, TAG_DONE);
    }
    shared_count = theme.color_count;

    GetRGB32(map, 0, count, table);
    for (int i = 0; i < count; i++)
        colors[i] = (table[i * 3] >> 24) << 16 | (table[i * 3 + 1] >> 24) << 8 | table[i * 3 + 2] >> 24;
    choose_pens(colors, count, &pens);
}

// ---- Drawing

static int left_of(int x)
{
    return window->BorderLeft + x * font->tf_XSize;
}

static int top_of(int y)
{
    return window->BorderTop + y * font->tf_YSize;
}

static void scroll(Area area, int rows)
{
    int right = left_of(area.x + area.width) - 1, bottom = top_of(area.y + area.height) - 1;
    SetBPen(window->RPort, pens.pen[theme.styles[UI_TEXT].bg]);
    ScrollRaster(window->RPort, 0, rows * font->tf_YSize, left_of(area.x), top_of(area.y), right, bottom);
}

static void text(int x, int y, const char *text, int len, Cell style)
{
    struct RastPort *rp = window->RPort;
    // Italics are left upright: at eight pixels wide they can't be read.
    ULONG lettering = (style.mods & BOLD ? FSF_BOLD : 0) | (style.mods & UNDERLINED ? FSF_UNDERLINED : 0);
    SetSoftStyle(rp, lettering, FSF_BOLD | FSF_UNDERLINED);
    SetABPenDrMd(rp, text_pen(&pens, style.fg, style.bg), pens.pen[style.bg], JAM2);
    Move(rp, left_of(x), top_of(y) + font->tf_Baseline);
    Text(rp, text, len);
}

static void blank(int x, int y, int len, Cell style)
{
    SetAPen(window->RPort, pens.pen[style.bg]);
    RectFill(window->RPort, left_of(x), top_of(y), left_of(x + len) - 1, top_of(y + 1) - 1);
}

static const Painter painter = {scroll, text, blank};

void window_draw(void)
{
    render(&next);
    screen_update(&shown, &next, &painter);
}

// ---- Size

int window_columns(void)
{
    int columns = (window->Width - window->BorderLeft - window->BorderRight) / font->tf_XSize;
    return columns > 1 ? columns : 1;
}

int window_rows(void)
{
    int rows = (window->Height - window->BorderTop - window->BorderBottom) / font->tf_YSize;
    return rows > 2 ? rows : 2;
}

static int smaller(int a, int b)
{
    return a < b ? a : b;
}

static bool resize_grids(int width, int height)
{
    return grid_resize(&shown, width, height) && grid_resize(&next, width, height);
}

void window_resized(void)
{
    int width = window_columns(), height = window_rows();
    int old_width = shown.width, old_height = shown.height;
    if (!resize_grids(width, height)) {
        // No memory for a bigger one. The part they both have always fits.
        width = smaller(width, old_width);
        height = smaller(height, old_height);
        resize_grids(width, height);
    }
    SetAPen(window->RPort, pens.pen[theme.styles[UI_TEXT].bg]);
    int right = window->Width - window->BorderRight - 1, bottom = window->Height - window->BorderBottom - 1;
    if (right >= window->BorderLeft && bottom >= window->BorderTop)
        RectFill(window->RPort, window->BorderLeft, window->BorderTop, right, bottom);
    editor_resize(width, height);
}

void window_cell_at(int mouse_x, int mouse_y, int *x, int *y)
{
    int across = mouse_x - window->BorderLeft, down = mouse_y - window->BorderTop;
    *x = across < 0 ? -1 : across / font->tf_XSize;
    *y = down < 0 ? -1 : down / font->tf_YSize;
}

// ---- Opening and closing

static void choose_font(void)
{
    font = GfxBase->DefaultFont;
    if (font->tf_Flags & FPF_PROPORTIONAL) {
        struct TextAttr topaz = {(STRPTR)"topaz.font", 8, FS_NORMAL, FPF_ROMFONT};
        opened_font = OpenFont(&topaz);
        font = opened_font ? opened_font : font;
    }
}

void window_want_ticks(bool wanted)
{
    ULONG flags = window->IDCMPFlags & ~IDCMP_INTUITICKS;
    if (wanted)
        flags |= IDCMP_INTUITICKS;
    if (flags != window->IDCMPFlags)
        ModifyIDCMP(window, flags);
}

#define ESCAPE_CODE 0x45 // of the key itself, whatever the keymap

static struct IntuiMessage *find_escape(void)
{
    struct IntuiMessage *found = NULL;
    Forbid();
    for (struct Node *node = window->UserPort->mp_MsgList.lh_Head; node->ln_Succ && !found; node = node->ln_Succ) {
        struct IntuiMessage *message = (struct IntuiMessage *)node;
        if (message->Class == IDCMP_RAWKEY && message->Code == ESCAPE_CODE)
            found = message;
    }
    Permit();
    return found;
}

bool platform_escape_is_waiting(void)
{
    return find_escape() != NULL;
}

void platform_drop_escape(void)
{
    Forbid();
    struct IntuiMessage *message = find_escape();
    if (message)
        Remove((struct Node *)message);
    Permit();
    if (message)
        ReplyMsg((struct Message *)message);
}

struct Window *window_get(void)
{
    return window;
}

bool window_open(void)
{
    choose_font();
    struct Screen *screen = LockPubScreen(NULL);
    if (!screen)
        return false;
    int top = screen->BarHeight + 1;
    int width = smaller(screen->Width, WIDEST * font->tf_XSize + 40);
    window = OpenWindowTags(NULL,
        WA_PubScreen, (ULONG)screen,
        WA_Left, 0, WA_Top, top, WA_Width, width, WA_Height, screen->Height - top,
        WA_MinWidth, 160, WA_MinHeight, 60, WA_MaxWidth, ~0UL, WA_MaxHeight, ~0UL,
        WA_Title, (ULONG)"amix", WA_ScreenTitle, (ULONG)"amix",
        WA_CloseGadget, TRUE, WA_DragBar, TRUE, WA_DepthGadget, TRUE, WA_SizeGadget, TRUE,
        WA_SizeBBottom, TRUE,
        WA_SmartRefresh, TRUE, WA_NoCareRefresh, TRUE, WA_Activate, TRUE,
        WA_IDCMP, IDCMP_CLOSEWINDOW | IDCMP_NEWSIZE | IDCMP_RAWKEY | IDCMP_MOUSEBUTTONS | IDCMP_MOUSEMOVE,
        TAG_DONE);
    UnlockPubScreen(NULL, screen);
    if (!window || !resize_grids(window_columns(), window_rows())) {
        window_close();
        return false;
    }
    SetFont(window->RPort, font);
    return true;
}

void window_close(void)
{
    if (window) {
        give_back_pens();
        CloseWindow(window);
        window = NULL;
    }
    if (opened_font)
        CloseFont(opened_font);
    opened_font = NULL;
    grid_free(&shown);
    grid_free(&next);
}
