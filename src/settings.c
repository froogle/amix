#include "settings.h"

#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "editor.h"
#include "files.h"
#include "platform.h"
#include "theme_files.h"
#include "toml.h"

static const char *const line_number_kinds[] = {"absolute", "relative", NULL};

const Setting all_settings[] = {
    {"auto-pairs", SETTING_BOOLEAN, &ed.settings.auto_pairs, 0},
    {"continue-comments", SETTING_BOOLEAN, &ed.settings.continue_comments, 0},
    {"insert-final-newline", SETTING_BOOLEAN, &ed.settings.insert_final_newline, 0},
    {"line-number", SETTING_CHOICE, &ed.settings.line_numbers, line_number_kinds},
    {"scroll-lines", SETTING_NUMBER, &ed.settings.scroll_lines, 0},
    {"scrolloff", SETTING_NUMBER, &ed.settings.scrolloff, 0},
    {"search.smart-case", SETTING_BOOLEAN, &ed.settings.smart_case, 0},
    {"search.wrap-around", SETTING_BOOLEAN, &ed.settings.wrap_around, 0},
    {"soft-wrap.enable", SETTING_BOOLEAN, &ed.settings.soft_wrap, 0},
    {"text-width", SETTING_NUMBER, &ed.settings.text_width, 0},
};
const int setting_count = sizeof all_settings / sizeof *all_settings;

void settings_use_defaults(void)
{
    ed.settings = (Settings){
        .scrolloff = 5,
        .scroll_lines = 3,
        .text_width = 80,
        .auto_pairs = true,
        .continue_comments = true,
        .insert_final_newline = true,
        .smart_case = true,
        .wrap_around = true,
    };
}

const Setting *setting_named(const char *name)
{
    for (int i = 0; i < setting_count; i++)
        if (strcmp(all_settings[i].name, name) == 0)
            return &all_settings[i];
    return NULL;
}

#define LARGEST_NUMBER 10000

static bool set_number(int *to, const char *value)
{
    char *end;
    long number = strtol(value, &end, 10);
    if (end == value || *end || number < 0)
        return false;
    *to = number < LARGEST_NUMBER ? number : LARGEST_NUMBER;
    return true;
}

bool setting_set(const Setting *setting, const char *value)
{
    bool is_true = strcmp(value, "true") == 0;
    switch (setting->kind) {
    case SETTING_BOOLEAN:
        if (is_true || strcmp(value, "false") == 0) {
            *(bool *)setting->value = is_true;
            return true;
        }
        return false;
    case SETTING_NUMBER:
        return set_number(setting->value, value);
    case SETTING_CHOICE:
        for (int i = 0; setting->choices[i]; i++)
            if (strcmp(setting->choices[i], value) == 0) {
                *(int *)setting->value = i;
                return true;
            }
    }
    return false;
}

void setting_write(const Setting *setting, Buf *to)
{
    if (setting->kind == SETTING_BOOLEAN)
        buf_add_string(to, *(bool *)setting->value ? "true" : "false");
    else if (setting->kind == SETTING_NUMBER)
        buf_printf(to, "%d", *(int *)setting->value);
    else
        buf_printf(to, "\"%s\"", setting->choices[*(int *)setting->value]);
}

bool use_theme(const char *name, Buf *problem)
{
    if (!theme_load(name, problem))
        return false;
    buf_clear(&ed.theme_name);
    buf_add_string(&ed.theme_name, name);
    ed.theme_is_new = true;
    return true;
}

bool editor_theme_is_new(void)
{
    bool is_new = ed.theme_is_new;
    ed.theme_is_new = false;
    return is_new;
}

// ---- config.toml

typedef struct {
    Buf problem;       // the first one
    int more_problems; // how many there are besides
} Reading;

static void note_problem(Reading *reading, int line, const char *what, const char *name)
{
    if (reading->problem.len)
        reading->more_problems++;
    else
        buf_printf(&reading->problem, "config.toml, line %d: %s %s", line, what, name);
}

static void use_theme_setting(Reading *reading, const char *name)
{
    Buf problem = {0};
    use_theme(name, &problem);
    if (problem.len && reading->problem.len)
        reading->more_problems++;
    else
        buf_add(&reading->problem, problem.data, problem.len);
    buf_free(&problem);
}

static void use_value(void *user, const char *path, const char *value, int line)
{
    Reading *reading = user;
    char name[80];
    if (!value)
        return;
    strncpy(name, path, sizeof name - 1);
    name[sizeof name - 1] = '\0';
    for (char *c = name; *c; c++)
        if (*c == TOML_STEP)
            *c = '.';
    if (strcmp(name, "theme") == 0) {
        use_theme_setting(reading, value);
        return;
    }
    bool is_for_editor = strncmp(name, "editor.", 7) == 0;
    const Setting *setting = is_for_editor ? setting_named(name + 7) : NULL;
    if (!setting)
        note_problem(reading, line, "amix has no setting", name);
    else if (!setting_set(setting, value))
        note_problem(reading, line, "wrong value for", setting->name);
}

void settings_file_name(Buf *name)
{
    buf_printf(name, "%sconfig.toml", platform_settings_folder());
}

void settings_load(void)
{
    Buf path = {0}, text = {0}, mistake = {0};
    Reading reading = {0};
    FileInfo info;
    settings_file_name(&path);
    bool exists = platform_file_info(buf_string(&path), &info) && info.exists;
    if (exists && !read_small_file(buf_string(&path), &text, &mistake))
        buf_printf(&reading.problem, "config.toml: %s", buf_string(&mistake));
    else if (exists && !toml_read(text.data, text.len, use_value, &reading, &mistake))
        buf_printf(&reading.problem, "%sconfig.toml, %s", reading.problem.len ? "; " : "", buf_string(&mistake));
    if (reading.more_problems)
        buf_printf(&reading.problem, " (and %d more)", reading.more_problems);
    if (reading.problem.len)
        show_error("%s", buf_string(&reading.problem));
    buf_free(&path);
    buf_free(&text);
    buf_free(&reading.problem);
    buf_free(&mistake);
}
