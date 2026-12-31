// Typed commands that change text, or how it is shown.
#include <stdlib.h>
#include <string.h>

#include "commands.h"
#include "files.h"
#include "settings.h"
#include "theme_files.h"
#include "typed.h"

// A whole number from least to most.
static bool read_number(const char *word, long least, long most, long *number)
{
    char *end;
    *number = strtol(word, &end, 10);
    return end != word && !*end && *number >= least && *number <= most;
}

static void go_to_number(const CommandLine *line)
{
    long number;
    if (read_number(line->words[0], 0, 0x7fffffff, &number))
        go_to_line_number(number);
    else
        show_error("'goto': '%s' isn't a line number", line->words[0]);
}

static void step_in_history(const CommandLine *line, void (*step)(void))
{
    ed.count = 1;
    if (line->count == 0 || read_number(line->words[0], 1, 100000, &ed.count))
        step();
    else
        show_error("amix can only go a number of steps, not '%s'", line->words[0]);
    ed.count = 0;
}

static void go_earlier(const CommandLine *line)
{
    step_in_history(line, earlier);
}

static void go_later(const CommandLine *line)
{
    step_in_history(line, later);
}

// ---- How this file is written

static void set_indent_style(const CommandLine *line)
{
    Document *doc = ed.view->doc;
    long width;
    if (line->count == 0 && doc->indent_with_tabs)
        show_status("tabs");
    else if (line->count == 0)
        show_status("%d space%s", doc->indent_width, doc->indent_width == 1 ? "" : "s");
    else if (line->words[0][0] == 't') {
        doc->indent_with_tabs = true;
        doc->indent_width = doc->tab_width;
    } else if (read_number(line->words[0], 1, 16, &width)) {
        doc->indent_with_tabs = false;
        doc->indent_width = width;
    } else
        show_error("invalid indent style");
}

static void set_line_ending(const CommandLine *line)
{
    Document *doc = ed.view->doc;
    const Text *t = &doc->text;
    if (line->count == 0) {
        show_status("%s", doc->crlf ? "crlf" : "line feed");
        return;
    }
    bool crlf = strcmp(line->words[0], "crlf") == 0;
    if (!crlf && strcmp(line->words[0], "lf") != 0) {
        show_error("invalid line ending");
        return;
    }
    EditList edits = {0};
    for (long i = 0; i + 1 < text_line_count(t) && !edits.failed; i++) {
        long from = text_line_end(t, i), to = text_line_start(t, i + 1);
        if ((to - from == 2) != crlf)
            edit_add(&edits, from, to, crlf ? "\r\n" : "\n", crlf ? 2 : 1);
    }
    if (apply_edits(&edits, NULL))
        doc->crlf = crlf;
}

static void set_language(const CommandLine *line)
{
    if (line->count == 0) {
        show_status("%s", ed.view->doc->language->name);
        return;
    }
    const Language *language = language_named(line->words[0]);
    if (language)
        use_language(ed.view->doc, language);
    else
        show_error("invalid language id: %s", line->words[0]);
}

// ---- Settings

static void set_theme(const CommandLine *line)
{
    Buf problem = {0};
    if (line->count == 0)
        show_status("%s", buf_string(&ed.theme_name));
    else {
        use_theme(line->words[0], &problem);
        if (problem.len)
            show_error("%s", buf_string(&problem));
    }
    buf_free(&problem);
}

static const Setting *known_setting(const char *name)
{
    const Setting *setting = setting_named(name);
    if (!setting)
        show_error("Unknown key `%s`", name);
    return setting;
}

static void set_option(const CommandLine *line)
{
    const Setting *setting = known_setting(line->words[0]);
    if (setting && !setting_set(setting, line->words[1]))
        show_error("Could not parse field `%s`", line->words[1]);
}

static void get_option(const CommandLine *line)
{
    const Setting *setting = known_setting(line->words[0]);
    Buf value = {0};
    if (setting) {
        setting_write(setting, &value);
        show_status("%s", buf_string(&value));
    }
    buf_free(&value);
}

static bool is_value(const Setting *setting, const char *word)
{
    Buf value = {0};
    setting_write(setting, &value);
    const char *now = buf_string(&value);
    if (setting->kind == SETTING_CHOICE)
        value.data[value.len - 1] = '\0'; // it is in quotes
    bool is_same = strcmp(setting->kind == SETTING_CHOICE ? now + 1 : now, word) == 0;
    buf_free(&value);
    return is_same;
}

// To the value after the one it has now, or else the first.
static void toggle_option(const CommandLine *line)
{
    const Setting *setting = known_setting(line->words[0]);
    if (!setting)
        return;
    const char *next = line->count > 1 ? line->words[1] : NULL;
    for (int i = 1; i + 1 < line->count; i++)
        if (is_value(setting, line->words[i]))
            next = line->words[i + 1];
    if (setting->kind == SETTING_BOOLEAN)
        next = is_value(setting, "true") ? "false" : "true";
    if (!next)
        show_error("Bad arguments. Use: `:toggle %s val1 val2 ...`", setting->name);
    else if (!setting_set(setting, next))
        show_error("Could not parse field `%s`", next);
    else {
        Buf value = {0};
        setting_write(setting, &value);
        show_status("'%s' is now set to %s", setting->name, buf_string(&value));
        buf_free(&value);
    }
}

// ---- Registers

static void yank_joined(int name, const char *separator)
{
    const Selection *s = &ed.view->selection;
    Values values = {0};
    for (long i = 0; i < s->count; i++) {
        long from = range_from(s->ranges[i]), len = range_to(s->ranges[i]) - from;
        if (i > 0)
            buf_add_string(&values.text, separator);
        if (buf_reserve(&values.text, len)) {
            text_copy(current_text(), from, len, values.text.data + values.text.len);
            values.text.len += len;
        }
    }
    buf_add(&values.ends, &values.text.len, sizeof(long));
    register_set(name, &values);
    if (register_problem())
        show_error("%s", register_problem());
    else
        show_status("joined and yanked %ld selection%s to register %c", s->count, s->count == 1 ? "" : "s", name);
    exit_select_mode();
}

static void yank_join(const CommandLine *line)
{
    yank_joined(DEFAULT_REGISTER, line->count ? line->words[0] : line_ending());
}

static void clipboard_yank_join(const CommandLine *line)
{
    yank_joined(CLIPBOARD_REGISTER, line->count ? line->words[0] : line_ending());
}

static void clipboard_yank(const CommandLine *line)
{
    (void)line;
    yank_main_to_clipboard();
}

static void clipboard_paste_after(const CommandLine *line)
{
    (void)line;
    paste_clipboard_after();
    ed.chosen_register = 0;
}

static void clipboard_paste_before(const CommandLine *line)
{
    (void)line;
    paste_clipboard_before();
    ed.chosen_register = 0;
}

static void clipboard_paste_replace(const CommandLine *line)
{
    (void)line;
    replace_with_clipboard();
    ed.chosen_register = 0;
}

static void clear_register(const CommandLine *line)
{
    if (line->count == 0) {
        registers_free();
        show_status("All registers cleared");
        return;
    }
    const char *name = line->words[0];
    Values nothing = {0};
    if (name[1])
        show_error("Invalid register %s", name);
    else if (values_count(register_get(name[0])) == 0)
        show_error("Register %s not found", name);
    else if (register_set(name[0], &nothing))
        show_status("Register %s cleared", name);
}

// ---- Sorting and wrapping what is selected

static Values sorted;
static long taken;

static int compare_text(const char *a, long a_len, const char *b, long b_len, bool ignore_case)
{
    for (long i = 0; i < a_len && i < b_len; i++) {
        int x = (unsigned char)a[i], y = (unsigned char)b[i];
        if (ignore_case) {
            x = lower_case(x);
            y = lower_case(y);
        }
        if (x != y)
            return x - y;
    }
    return a_len < b_len ? -1 : a_len > b_len;
}

static bool sorts_backward, sorts_any_case;

static int compare_places(const void *a, const void *b)
{
    long a_len, b_len, a_at = *(const long *)a, b_at = *(const long *)b;
    const char *a_text = values_get(&sorted, a_at, &a_len), *b_text = values_get(&sorted, b_at, &b_len);
    int order = compare_text(a_text, a_len, b_text, b_len, sorts_any_case);
    order = sorts_backward ? -order : order;
    return order ? order : a_at < b_at ? -1 : 1; // those that are equal keep their order
}

static const long *order_of_places;

static bool take_next(const char *old, long old_len, Buf *to)
{
    (void)old, (void)old_len;
    long len;
    const char *text = values_get(&sorted, order_of_places[taken++], &len);
    buf_add(to, text, len);
    return true;
}

static bool read_sort_flags(const CommandLine *line)
{
    sorts_backward = sorts_any_case = false;
    for (int i = 0; i < line->count; i++) {
        const char *word = line->words[i];
        if (strcmp(word, "--reverse") == 0 || strcmp(word, "-r") == 0)
            sorts_backward = true;
        else if (strcmp(word, "--insensitive") == 0 || strcmp(word, "-i") == 0)
            sorts_any_case = true;
        else {
            show_error("'sort': unknown flag '%s'", word);
            return false;
        }
    }
    return true;
}

static void sort(const CommandLine *line)
{
    const Selection *s = &ed.view->selection;
    if (!read_sort_flags(line))
        return;
    if (s->count == 1) {
        show_error("Sorting requires multiple selections. Hint: split selection first");
        return;
    }
    Buf places = {0};
    for (long i = 0; i < s->count; i++) {
        long from = range_from(s->ranges[i]), len = range_to(s->ranges[i]) - from;
        long place = places.len / sizeof(long);
        if (len == 0)
            continue; // at the end of the text; rewrite_ranges leaves it out too
        if (buf_reserve(&sorted.text, len)) {
            text_copy(current_text(), from, len, sorted.text.data + sorted.text.len);
            sorted.text.len += len;
        }
        buf_add(&sorted.ends, &sorted.text.len, sizeof(long));
        buf_add(&places, &place, sizeof place);
    }
    if (places.failed || sorted.text.failed || sorted.ends.failed) {
        show_error("Out of memory");
    } else {
        qsort(places.data, places.len / sizeof(long), sizeof(long), compare_places);
        order_of_places = (const long *)places.data;
        taken = 0;
        rewrite_ranges(take_next);
    }
    values_free(&sorted);
    buf_free(&places);
}

static long wrap_width;

// How many characters at `text` are the start of a line of a list or comment.
static long prefix_length(const char *text, long len)
{
    long end = 0;
    while (end < len && strchr(" -+*>#/", text[end]) && text[end])
        end++;
    return end;
}

// Join the lines, and break them again before they get wider than wrap_width.
// The first keeps what it starts with, and the others what the rest shared.
static bool rewrap(const char *old, long len, Buf *to)
{
    long first = prefix_length(old, len), rest_at = 0, rest = 0;
    bool has_rest = false;
    for (long at = 0; at < len; at++) {
        bool starts_line = at > 0 && old[at - 1] == '\n';
        if (!starts_line)
            continue;
        long here = prefix_length(old + at, len - at);
        if (!has_rest) {
            rest_at = at;
            rest = here;
        }
        long same = 0;
        while (same < rest && same < here && old[rest_at + same] == old[at + same])
            same++;
        rest = same;
        has_rest = true;
    }
    buf_add(to, old, first);
    long width = first;
    bool is_first_word = true;
    for (long at = first; at < len;) {
        bool starts_line = at > 0 && old[at - 1] == '\n';
        if (starts_line && rest)
            at += rest;
        long end = at;
        while (end < len && old[end] != ' ' && old[end] != '\n' && old[end] != '\r')
            end++;
        if (end == at) {
            at++;
            continue;
        }
        if (!is_first_word && width + 1 + end - at > wrap_width) {
            buf_add_string(to, line_ending());
            buf_add(to, old + rest_at, rest);
            width = rest;
        } else if (!is_first_word) {
            buf_add_char(to, ' ');
            width++;
        }
        buf_add(to, old + at, end - at);
        width += end - at;
        is_first_word = false;
        at = end;
    }
    if (len > 0 && old[len - 1] == '\n')
        buf_add_string(to, line_ending());
    return true;
}

static void reflow(const CommandLine *line)
{
    wrap_width = ed.settings.text_width;
    if (line->count && !read_number(line->words[0], 1, 10000, &wrap_width)) {
        show_error("'reflow': '%s' isn't a width", line->words[0]);
        return;
    }
    rewrite_ranges(rewrap);
}

// ---- Saying something

static void describe_character(const CommandLine *line)
{
    (void)line;
    const Text *t = current_text();
    long at = range_cursor(t, selection_primary(&ed.view->selection));
    int c = text_at(t, at);
    if (c == '\r' && text_next(t, at) == at + 2)
        show_status("\"\\r\\n\" (U+000d U+000a) Hex 0d 0a");
    else if (c >= 0) {
        char shown[3] = {c, '\0', '\0'};
        const char *name = c == '\n' ? "\\n" : c == '\r' ? "\\r" : c == '\t' ? "\\t" : c == 0 ? "\\0" : shown;
        show_status("\"%s\" (U+%04x) Dec %d Hex %02x", name, c, c, c);
    }
}

static void echo(const CommandLine *line)
{
    Buf text = {0};
    for (int i = 0; i < line->count; i++)
        buf_printf(&text, "%s%s", i ? " " : "", line->words[i]);
    show_status("%s", buf_string(&text));
    buf_free(&text);
}

const TypedCommand text_commands[] = {
    {"indent-style", 0, set_indent_style, 0, 1, "Set the indentation style for editing. ('t' for tabs or 1-16 for number of spaces.)", 0, false, WORDS_NONE},
    {"line-ending", 0, set_line_ending, 0, 1, "Set the document's default line ending. Options: crlf, lf.", 0, false, WORDS_NONE},
    {"earlier", "ear", go_earlier, 0, 1, "Jump back to an earlier point in edit history. Accepts a number of steps.", 0, false, WORDS_NONE},
    {"later", "lat", go_later, 0, 1, "Jump to a later point in edit history. Accepts a number of steps.", 0, false, WORDS_NONE},
    {"theme", 0, set_theme, 0, 1, "Change the editor theme (show current theme if no name specified).", 0, false, WORDS_THEMES},
    {"yank-join", 0, yank_join, 0, 1, "Yank joined selections. A separator can be provided as first argument. Default value is newline.", 0, false, WORDS_NONE},
    {"clipboard-yank", 0, clipboard_yank, 0, 0, "Yank main selection into system clipboard.", 0, false, WORDS_NONE},
    {"clipboard-yank-join", 0, clipboard_yank_join, 0, 1, "Yank joined selections into system clipboard. A separator can be provided as first argument. Default value is newline.", 0, false, WORDS_NONE},
    {"clipboard-paste-after", 0, clipboard_paste_after, 0, 0, "Paste system clipboard after selections.", 0, false, WORDS_NONE},
    {"clipboard-paste-before", 0, clipboard_paste_before, 0, 0, "Paste system clipboard before selections.", 0, false, WORDS_NONE},
    {"clipboard-paste-replace", 0, clipboard_paste_replace, 0, 0, "Replace selections with content of system clipboard.", 0, false, WORDS_NONE},
    {"character-info", "char", describe_character, 0, 0, "Get info about the character under the primary cursor.", 0, false, WORDS_NONE},
    {"goto", "g", go_to_number, 1, 1, "Goto line number.", 0, false, WORDS_NONE},
    {"set-language", "lang", set_language, 0, 1, "Set the language of current buffer (show current language if no value specified).", 0, false, WORDS_LANGUAGES},
    {"set-option", "set", set_option, 2, 2, "Set a config option at runtime.", 0, false, WORDS_SETTINGS},
    {"toggle-option", "toggle", toggle_option, 1, -1, "Toggle a config option at runtime.", 0, false, WORDS_SETTINGS},
    {"get-option", "get", get_option, 1, 1, "Get the current value of a config option.", 0, false, WORDS_SETTINGS},
    {"sort", 0, sort, 0, -1, "Sort ranges in selection. --reverse (-r) for the other way round, --insensitive (-i) to ignore case.", 0, false, WORDS_NONE},
    {"reflow", 0, reflow, 0, 1, "Hard-wrap the current selection of lines to a given width.", 0, false, WORDS_NONE},
    {"clear-register", 0, clear_register, 0, 1, "Clear given register. If no argument is provided, clear all registers.", 0, false, WORDS_NONE},
    {"echo", 0, echo, 0, -1, "Prints the given arguments to the statusline.", 0, false, WORDS_NONE},
    {0},
};
