#include "theme.h"

#include <string.h>

Theme theme;

#define NONE NO_COLOR

const char *const style_scopes[STYLE_COUNT] = {
    [UI_TEXT] = "ui.text",
    [UI_LINENR] = "ui.linenr",
    [UI_LINENR_SELECTED] = "ui.linenr.selected",
    [UI_SELECTION] = "ui.selection",
    [UI_SELECTION_PRIMARY] = "ui.selection.primary",
    [UI_CURSOR] = "ui.cursor.normal",
    [UI_CURSOR_SELECT] = "ui.cursor.select",
    [UI_CURSOR_INSERT] = "ui.cursor.insert",
    [UI_CURSOR_PRIMARY] = "ui.cursor.primary.normal",
    [UI_CURSOR_PRIMARY_SELECT] = "ui.cursor.primary.select",
    [UI_CURSOR_PRIMARY_INSERT] = "ui.cursor.primary.insert",
    [UI_STATUSLINE] = "ui.statusline",
    [UI_STATUSLINE_INACTIVE] = "ui.statusline.inactive",
    [UI_WINDOW] = "ui.window",
    [UI_WRAP] = "ui.virtual.wrap",
    [UI_LABEL] = "ui.virtual.jump-label",
    [UI_HINTS] = "ui.popup.info",
    [UI_HINTS_TEXT] = "ui.text.info",
    [UI_ERROR] = "error",
    [SYN_ATTRIBUTE] = "attribute",
    [SYN_COMMENT] = "comment",
    [SYN_CONSTANT] = "constant",
    [SYN_CONSTANT_BUILTIN] = "constant.builtin",
    [SYN_BOOLEAN] = "constant.builtin.boolean",
    [SYN_CHARACTER] = "constant.character",
    [SYN_ESCAPE] = "constant.character.escape",
    [SYN_NUMBER] = "constant.numeric",
    [SYN_INTEGER] = "constant.numeric.integer",
    [SYN_FLOAT] = "constant.numeric.float",
    [SYN_CONSTRUCTOR] = "constructor",
    [SYN_FUNCTION] = "function",
    [SYN_FUNCTION_BUILTIN] = "function.builtin",
    [SYN_METHOD] = "function.method",
    [SYN_FUNCTION_SPECIAL] = "function.special",
    [SYN_KEYWORD] = "keyword",
    [SYN_CONTROL] = "keyword.control",
    [SYN_CONDITIONAL] = "keyword.control.conditional",
    [SYN_EXCEPTION] = "keyword.control.exception",
    [SYN_IMPORT] = "keyword.control.import",
    [SYN_REPEAT] = "keyword.control.repeat",
    [SYN_RETURN] = "keyword.control.return",
    [SYN_DIRECTIVE] = "keyword.directive",
    [SYN_KEYWORD_FUNCTION] = "keyword.function",
    [SYN_KEYWORD_OPERATOR] = "keyword.operator",
    [SYN_STORAGE_MODIFIER] = "keyword.storage.modifier",
    [SYN_STORAGE_TYPE] = "keyword.storage.type",
    [SYN_LABEL] = "label",
    [SYN_NAMESPACE] = "namespace",
    [SYN_OPERATOR] = "operator",
    [SYN_PUNCTUATION] = "punctuation",
    [SYN_BRACKET] = "punctuation.bracket",
    [SYN_DELIMITER] = "punctuation.delimiter",
    [SYN_PUNCTUATION_SPECIAL] = "punctuation.special",
    [SYN_STRING] = "string",
    [SYN_TYPE] = "type",
    [SYN_TYPE_BUILTIN] = "type.builtin",
    [SYN_VARIANT] = "type.enum.variant",
    [SYN_VARIABLE] = "variable",
    [SYN_VARIABLE_BUILTIN] = "variable.builtin",
    [SYN_MEMBER] = "variable.other.member",
    [SYN_PARAMETER] = "variable.parameter",
    [SYN_URL] = "markup.link.url",
    [SYN_TAG] = "tag",
    [SYN_HINT] = "hint",
    [SYN_INFO] = "info",
    [SYN_WARNING] = "warning",
};

// Helix's own default theme.
static const struct {
    const char *scope;
    long fg, bg;
    int mods;
} defaults[] = {
    {"ui.text", 0xa4a0e8, 0x3b224c, 0},
    {"ui.linenr", 0x5a5977, NONE, 0},
    {"ui.linenr.selected", 0xdbbfef, NONE, 0},
    {"ui.selection", NONE, 0x540099, 0},
    {"ui.selection.primary", NONE, 0x540099, 0},
    {"ui.cursor", NONE, NONE, REVERSED},
    {"ui.cursor.select", NONE, 0x6f44f0, 0},
    {"ui.cursor.insert", NONE, 0xffffff, 0},
    {"ui.cursor.primary.select", NONE, 0x6f44f0, 0},
    {"ui.cursor.primary.insert", NONE, 0xffffff, 0},
    {"ui.statusline", 0xdbbfef, 0x281733, 0},
    {"ui.statusline.inactive", 0xa4a0e8, 0x281733, 0},
    {"ui.window", 0x452859, NONE, 0},
    {"ui.virtual", 0x5a5977, NONE, 0},
    {"ui.virtual.jump-label", 0xf47868, NONE, BOLD},
    {"ui.popup", NONE, 0x281733, 0},
    {"error", 0xf47868, NONE, 0},
    {"warning", 0xffcd1c, NONE, 0},
    {"info", 0x6f44f0, NONE, 0},
    {"hint", 0xcccccc, NONE, 0},
    {"attribute", 0xdbbfef, NONE, 0},
    {"comment", 0x697c81, NONE, 0},
    {"constant", 0xffffff, NONE, 0},
    {"constant.numeric", 0xe8dca0, NONE, 0},
    {"constant.character.escape", 0xefba5d, NONE, 0},
    {"constructor", 0xdbbfef, NONE, 0},
    {"function", 0xffffff, NONE, 0},
    {"keyword", 0xeccdba, NONE, 0},
    {"keyword.directive", 0xdbbfef, NONE, 0},
    {"label", 0xefba5d, NONE, 0},
    {"markup.link.url", 0xcccccc, NONE, UNDERLINED},
    {"namespace", 0xdbbfef, NONE, 0},
    {"operator", 0xdbbfef, NONE, 0},
    {"punctuation", 0xa4a0e8, NONE, 0},
    {"string", 0xcccccc, NONE, 0},
    {"tag", 0xeccdba, NONE, 0},
    {"type", 0xffffff, NONE, 0},
    {"variable", 0xa4a0e8, NONE, 0},
    {"variable.builtin", 0x9ff28f, NONE, 0},
    {"variable.other.member", 0xffffff, NONE, 0},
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

bool theme_default_style(const char *scope, int len, ThemeStyle *style)
{
    for (unsigned i = 0; i < sizeof defaults / sizeof *defaults; i++)
        if ((int)strlen(defaults[i].scope) == len && memcmp(defaults[i].scope, scope, len) == 0) {
            *style = (ThemeStyle){defaults[i].fg, defaults[i].bg, defaults[i].mods};
            return true;
        }
    return false;
}

void theme_build(bool (*find)(const char *scope, int len, ThemeStyle *style))
{
    memset(&theme, 0, sizeof theme);
    for (int i = 0; i < STYLE_COUNT; i++) {
        const char *scope = style_scopes[i];
        ThemeStyle style = {NONE, NONE, 0};
        int len = strlen(scope);
        while (len > 0 && !find(scope, len, &style))
            while (len > 0 && scope[--len] != '.')
                ;
        // What is selected must be seen, whatever the theme leaves out.
        bool must_show = i >= UI_SELECTION && i <= UI_CURSOR_PRIMARY_INSERT;
        if (must_show && style.bg == NONE)
            style.mods |= REVERSED;
        theme.styles[i] = (Style){place_of(style.fg), place_of(style.bg), style.mods};
    }
}

void theme_use_default(void)
{
    theme_build(theme_default_style);
}

Style style_over(Style under, Style top)
{
    return (Style){top.fg ? top.fg : under.fg, top.bg ? top.bg : under.bg, under.mods | top.mods};
}
