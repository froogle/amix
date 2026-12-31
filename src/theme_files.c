#include "theme_files.h"

#include <stdlib.h>
#include <string.h>

#include "files.h"
#include "platform.h"
#include "theme.h"
#include "toml.h"

static const struct {
    const char *name, *text;
} built_in[] = {
#include "../build/themes.h"
};

// A theme may be based on another, which may be too.
#define MOST_PARENTS 5

#define LONGEST_NAME 40

// A line of a theme: the colours of a scope, or in fg what a name in the
// palette stands for.
typedef struct {
    char name[LONGEST_NAME];
    char fg[LONGEST_NAME], bg[LONGEST_NAME]; // as written, or empty
    unsigned char mods;
    unsigned char file; // 0 is the theme itself, 1 the one it is based on...
    bool is_in_palette;
    short line;
} Entry;

static struct {
    Entry *entries;
    int count, cap;
    int file;
    char parent[LONGEST_NAME];
    const char *names[MOST_PARENTS + 1];
    Buf *problem;
    bool failed;
    bool uses_default; // it is based on Helix's default theme in the end
} reading;

static void complain(int file, int line, const char *what, const char *name)
{
    if (reading.problem->len == 0)
        buf_printf(reading.problem, "%s.toml, line %d: %s \"%s\"", reading.names[file], line, what, name);
}

// ---- Reading a file

static void copy_name(char *to, const char *from)
{
    strncpy(to, from, LONGEST_NAME - 1);
    to[LONGEST_NAME - 1] = '\0';
}

// amix has no use for the colours of what it doesn't have.
static bool is_used(const char *scope)
{
    size_t len = strlen(scope);
    if (strcmp(scope, "ui.background") == 0)
        return true;
    for (int i = 0; i < STYLE_COUNT; i++)
        if (strncmp(style_scopes[i], scope, len) == 0 && (style_scopes[i][len] == '.' || style_scopes[i][len] == '\0'))
            return true;
    return false;
}

static Entry *find_entry(const char *name, int len, bool in_palette)
{
    for (int i = 0; i < reading.count; i++) {
        Entry *entry = &reading.entries[i];
        if (entry->is_in_palette == in_palette && strncmp(entry->name, name, len) == 0 && entry->name[len] == '\0')
            return entry;
    }
    return NULL;
}

// The entry to fill in. NULL when a theme based on this one has its own.
static Entry *entry_for(const char *name, bool in_palette, int line)
{
    char short_name[LONGEST_NAME];
    copy_name(short_name, name);
    Entry *entry = find_entry(short_name, strlen(short_name), in_palette);
    if (entry)
        return entry->file == reading.file ? entry : NULL;
    if (reading.count == reading.cap) {
        Entry *bigger = mem_resize(reading.entries, (reading.cap + 64) * sizeof *bigger);
        if (!bigger) {
            reading.failed = true;
            return NULL;
        }
        reading.entries = bigger;
        reading.cap += 64;
    }
    entry = &reading.entries[reading.count++];
    *entry = (Entry){.file = reading.file, .is_in_palette = in_palette, .line = line};
    strcpy(entry->name, short_name);
    return entry;
}

static int modifier(const char *name, int line)
{
    static const struct {
        const char *name;
        int mod;
    } known[] = {
        {"bold", BOLD}, {"italic", ITALIC}, {"underlined", UNDERLINED}, {"reversed", REVERSED},
        // No use on an Amiga's screen, but not wrong.
        {"dim", 0}, {"slow_blink", 0}, {"rapid_blink", 0}, {"hidden", 0}, {"crossed_out", 0},
    };
    for (unsigned i = 0; i < sizeof known / sizeof *known; i++)
        if (strcmp(known[i].name, name) == 0)
            return known[i].mod;
    complain(reading.file, line, "there is no modifier", name);
    return 0;
}

static void use_value(void *user, const char *path, const char *value, int line)
{
    (void)user;
    const char *step = strchr(path, TOML_STEP), *part = step ? step + 1 : "";
    char name[LONGEST_NAME] = "";
    size_t len = step ? (size_t)(step - path) : strlen(path);
    memcpy(name, path, len < LONGEST_NAME ? len : LONGEST_NAME - 1);

    if (strcmp(name, "palette") == 0) {
        Entry *entry = *part && value ? entry_for(part, true, line) : NULL;
        if (entry)
            copy_name(entry->fg, value);
        return;
    }
    if (!step && strcmp(name, "inherits") == 0 && value) {
        copy_name(reading.parent, value);
        return;
    }
    Entry *entry = is_used(name) ? entry_for(name, false, line) : NULL;
    if (!entry || !value)
        return;
    if (!step || strcmp(part, "fg") == 0)
        copy_name(entry->fg, value);
    else if (strcmp(part, "bg") == 0)
        copy_name(entry->bg, value);
    else if (strcmp(part, "modifiers") == 0)
        entry->mods |= modifier(value, line);
    else if (strncmp(part, "underline\n", 10) == 0)
        entry->mods |= UNDERLINED;
}

const char *built_in_theme(int number)
{
    return number < (int)(sizeof built_in / sizeof *built_in) ? built_in[number].name : NULL;
}

void themes_folder_name(Buf *name)
{
    buf_printf(name, "%sthemes/", platform_settings_folder());
}

static bool find_text(const char *name, Buf *text)
{
    Buf path = {0}, reason = {0};
    FileInfo info;
    themes_folder_name(&path);
    buf_printf(&path, "%s.toml", name);
    bool exists = platform_file_info(buf_string(&path), &info) && info.exists;
    bool ok = exists && read_small_file(buf_string(&path), text, &reason);
    if (exists && !ok)
        buf_printf(reading.problem, "%s.toml: %s", name, buf_string(&reason));
    buf_free(&reason);
    buf_free(&path);
    if (exists)
        return ok;
    for (unsigned i = 0; i < sizeof built_in / sizeof *built_in; i++)
        if (strcmp(built_in[i].name, name) == 0) {
            buf_add_string(text, built_in[i].text);
            return true;
        }
    buf_printf(reading.problem, "There is no theme \"%s\"", name);
    return false;
}

static bool read_theme(const char *name)
{
    Buf text = {0}, mistake = {0};
    reading.names[reading.file] = name;
    bool ok = find_text(name, &text);
    if (ok && !toml_read(text.data, text.len, use_value, NULL, &mistake)) {
        buf_clear(reading.problem);
        buf_printf(reading.problem, "%s.toml, %s", name, buf_string(&mistake));
        ok = false;
    }
    reading.failed |= text.failed;
    buf_free(&text);
    buf_free(&mistake);
    return ok && !reading.failed;
}

// ---- Colours

// What a terminal has of its own, by Helix's names. They have no fixed look;
// these are the ones of xterm.
static const struct {
    const char *name;
    long color;
} basic_colors[] = {
    {"black", 0x000000}, {"red", 0xcd0000}, {"green", 0x00cd00}, {"yellow", 0xcdcd00},
    {"blue", 0x0000ee}, {"magenta", 0xcd00cd}, {"cyan", 0x00cdcd}, {"light-gray", 0xe5e5e5},
    {"gray", 0x7f7f7f}, {"light-red", 0xff0000}, {"light-green", 0x00ff00}, {"light-yellow", 0xffff00},
    {"light-blue", 0x5c5cff}, {"light-magenta", 0xff00ff}, {"light-cyan", 0x00ffff}, {"white", 0xffffff},
};

// One of the 256 colours that terminals number.
static long numbered_color(int number)
{
    if (number < 16)
        return basic_colors[number].color;
    if (number >= 232)
        return (8 + (number - 232) * 10) * 0x10101L;
    int parts[3] = {(number - 16) / 36, (number - 16) / 6 % 6, (number - 16) % 6};
    long color = 0;
    for (int i = 0; i < 3; i++)
        color = color << 8 | (parts[i] ? 55 + parts[i] * 40 : 0);
    return color;
}

// #rrggbb, with more after it left out as Helix does, or a number.
static bool read_color(const char *text, long *color)
{
    char digits[7] = "", *end;
    if (text[0] == '#') {
        strncpy(digits, text + 1, 6);
        *color = strtol(digits, &end, 16);
        return strlen(digits) == 6 && *end == '\0';
    }
    long number = strtol(text, &end, 10);
    if (end == text || *end || number < 0 || number > 255)
        return false;
    *color = numbered_color(number);
    return true;
}

static long color_called(const char *name, const Entry *user)
{
    long color = NO_COLOR;
    if (!*name)
        return NO_COLOR;
    const Entry *entry = find_entry(name, strlen(name), true);
    if (entry ? read_color(entry->fg, &color) : read_color(name, &color))
        return color;
    if (entry) {
        complain(entry->file, entry->line, "this is no colour:", entry->fg);
        return NO_COLOR;
    }
    for (unsigned i = 0; i < sizeof basic_colors / sizeof *basic_colors; i++)
        if (strcmp(basic_colors[i].name, name) == 0)
            return basic_colors[i].color;
    if (strcmp(name, "default") != 0)
        complain(user->file, user->line, "there is no colour", name);
    return NO_COLOR;
}

static bool find_style(const char *scope, int len, ThemeStyle *style)
{
    const Entry *entry = find_entry(scope, len, false);
    if (!entry)
        return reading.uses_default && theme_default_style(scope, len, style);
    *style = (ThemeStyle){color_called(entry->fg, entry), color_called(entry->bg, entry), entry->mods};
    return true;
}

static bool is_bright(long color)
{
    return (color >> 16 & 255) * 2 + (color >> 8 & 255) * 5 + (color & 255) > 128 * 8;
}

// As find_style, but the text and what is behind it always have a colour. A
// theme can leave those to the terminal.
static bool find_with_background(const char *scope, int len, ThemeStyle *style)
{
    static const char text[] = "ui.text", background[] = "ui.background";
    if (reading.uses_default && reading.count == 0)
        return theme_default_style(scope, len, style);
    bool found = find_style(scope, len, style);
    if (len != sizeof text - 1 || memcmp(scope, text, len) != 0)
        return found;
    ThemeStyle behind = {NO_COLOR, NO_COLOR, 0};
    find_style(background, sizeof background - 1, &behind);
    if (behind.bg != NO_COLOR)
        style->bg = behind.bg;
    if (style->fg == NO_COLOR)
        style->fg = behind.fg;
    if (style->bg == NO_COLOR)
        style->bg = style->fg == NO_COLOR || is_bright(style->fg) ? 0x000000 : 0xffffff;
    if (style->fg == NO_COLOR)
        style->fg = is_bright(style->bg) ? 0x000000 : 0xffffff;
    return true;
}

bool theme_load(const char *name, Buf *problem)
{
    char names[MOST_PARENTS + 1][LONGEST_NAME];
    memset(&reading, 0, sizeof reading);
    reading.problem = problem;
    copy_name(names[0], name);
    bool ok = true;
    for (int i = 0; ok; i++) {
        reading.uses_default = strcmp(names[i], "default") == 0;
        if (reading.uses_default)
            break;
        reading.parent[0] = '\0';
        reading.file = i;
        ok = read_theme(names[i]);
        if (!ok || !reading.parent[0])
            break;
        if (i == MOST_PARENTS) {
            buf_printf(problem, "%s.toml is based on too many others", name);
            ok = false;
            break;
        }
        strcpy(names[i + 1], reading.parent);
    }
    if (reading.failed)
        buf_printf(problem, "Out of memory");
    if (ok)
        theme_build(find_with_background);
    mem_free(reading.entries);
    return ok;
}
