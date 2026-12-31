// Colours and lettering for each part of the screen.
#ifndef THEME_H
#define THEME_H

#include <stdbool.h>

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
    UI_LABEL,
    UI_HINTS,
    UI_HINTS_TEXT,
    UI_ERROR, // also words such as FIXME in comments
    // Parts of a program's text.
    SYN_ATTRIBUTE,
    SYN_COMMENT,
    SYN_CONSTANT,
    SYN_CONSTANT_BUILTIN,
    SYN_BOOLEAN,
    SYN_CHARACTER,
    SYN_ESCAPE,
    SYN_NUMBER,
    SYN_INTEGER,
    SYN_FLOAT,
    SYN_CONSTRUCTOR,
    SYN_FUNCTION,
    SYN_FUNCTION_BUILTIN,
    SYN_METHOD,
    SYN_FUNCTION_SPECIAL,
    SYN_KEYWORD,
    SYN_CONTROL,
    SYN_CONDITIONAL,
    SYN_EXCEPTION,
    SYN_IMPORT,
    SYN_REPEAT,
    SYN_RETURN,
    SYN_DIRECTIVE,
    SYN_KEYWORD_FUNCTION,
    SYN_KEYWORD_OPERATOR,
    SYN_STORAGE_MODIFIER,
    SYN_STORAGE_TYPE,
    SYN_LABEL,
    SYN_NAMESPACE,
    SYN_OPERATOR,
    SYN_PUNCTUATION,
    SYN_BRACKET,
    SYN_DELIMITER,
    SYN_PUNCTUATION_SPECIAL,
    SYN_STRING,
    SYN_TYPE,
    SYN_TYPE_BUILTIN,
    SYN_VARIANT,
    SYN_VARIABLE,
    SYN_VARIABLE_BUILTIN,
    SYN_MEMBER,
    SYN_PARAMETER,
    SYN_URL,
    SYN_TAG,
    SYN_HINT,
    SYN_INFO,
    SYN_WARNING,
    STYLE_COUNT
} StyleName;

// What Helix's themes call each of them. A style a theme doesn't have is that
// of the name with its last part taken off: keyword.control.repeat is as
// keyword.control, or else as keyword.
extern const char *const style_scopes[STYLE_COUNT];

#define MAX_COLORS 64
#define NO_COLOR (-1)

// What a theme says of one style.
typedef struct {
    long fg, bg; // 0xRRGGBB or NO_COLOR
    int mods;
} ThemeStyle;

typedef struct {
    long colors[MAX_COLORS]; // 0xRRGGBB, from place 1 on
    int color_count;
    Style styles[STYLE_COUNT];
} Theme;

extern Theme theme;

void theme_use_default(void);
// What the default theme says of this name, or false when it has nothing.
bool theme_default_style(const char *scope, int len, ThemeStyle *style);
// Makes the theme from what `find` says of each name that the theme has.
void theme_build(bool (*find)(const char *scope, int len, ThemeStyle *style));
// `top` where it says something, `under` where it doesn't.
Style style_over(Style under, Style top);

#endif
