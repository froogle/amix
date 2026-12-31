#include "command_line.h"

#include <string.h>

#include "buffers.h"
#include "editor.h"

long command_name_length(const char *text, long len)
{
    long end = 0;
    while (end < len && !is_blank_char((unsigned char)text[end]))
        end++;
    return end;
}

// ---- What %{...} stands for

static void add_buffer_name(Buf *to)
{
    buf_add_string(to, document_name(ed.view->doc));
}

static long cursor(void)
{
    return range_cursor(current_text(), selection_primary(&ed.view->selection));
}

static void add_cursor_line(Buf *to)
{
    buf_printf(to, "%ld", text_line_of(current_text(), cursor()) + 1);
}

static void add_cursor_column(Buf *to)
{
    const Text *t = current_text();
    buf_printf(to, "%ld", cursor() - text_line_start(t, text_line_of(t, cursor())) + 1);
}

static void add_language(Buf *to)
{
    buf_add_string(to, ed.view->doc->language->name);
}

static void add_line_ending(Buf *to)
{
    buf_add_string(to, line_ending());
}

static void add_folder(Buf *to)
{
    buf_add_string(to, buf_string(&ed.folder));
}

static void add_selection(Buf *to)
{
    Range r = selection_primary(&ed.view->selection);
    long len = range_to(r) - range_from(r);
    if (!buf_reserve(to, len))
        return;
    text_copy(current_text(), range_from(r), len, to->data + to->len);
    to->len += len;
}

static const struct {
    const char *name;
    void (*add)(Buf *to);
} variables[] = {
    {"buffer_name", add_buffer_name},
    {"cursor_line", add_cursor_line},
    {"cursor_column", add_cursor_column},
    {"language", add_language},
    {"line_ending", add_line_ending},
    {"current_working_directory", add_folder},
    {"selection", add_selection},
};

static bool add_variable(Buf *to, const char *name, long len)
{
    for (unsigned i = 0; i < sizeof variables / sizeof *variables; i++)
        if ((long)strlen(variables[i].name) == len && memcmp(variables[i].name, name, len) == 0) {
            variables[i].add(to);
            return true;
        }
    show_error("unknown variable '%.*s'", (int)len, name);
    return false;
}

// Add the character at `at`, or what it stands for. Returns where the next one
// is, or -1 after a message.
static long add_expanded(Buf *to, const char *text, long len, long at)
{
    bool is_variable = text[at] == '%' && at + 1 < len && text[at + 1] == '{';
    if (!is_variable) {
        buf_add_char(to, text[at]);
        bool is_escaped = text[at] == '%' && at + 1 < len && text[at + 1] == '%';
        return at + (is_escaped ? 2 : 1);
    }
    long name = at + 2, end = name;
    while (end < len && text[end] != '}')
        end++;
    if (end == len) {
        show_error("a } is missing");
        return -1;
    }
    return add_variable(to, text + name, end - name) ? end + 1 : -1;
}

// ---- Words

static bool is_quote(char c)
{
    return c == '"' || c == '\'' || c == '`';
}

// The word at `at`. Two quotes inside a quoted one stand for one.
static long add_word(Buf *to, const char *text, long len, long at, bool expands)
{
    char quote = is_quote(text[at]) ? text[at] : 0;
    if (quote)
        at++;
    while (at >= 0 && at < len) {
        bool ends = quote ? text[at] == quote : is_blank_char((unsigned char)text[at]);
        if (ends && quote && at + 1 < len && text[at + 1] == quote)
            at++;
        else if (ends)
            return quote ? at + 1 : at;
        bool is_plain = quote == '\'' || quote == '`';
        bool is_variable = text[at] == '%' && at + 1 < len && text[at + 1] == '{';
        if (is_plain || (is_variable && !expands))
            buf_add_char(to, text[at++]);
        else
            at = add_expanded(to, text, len, at);
    }
    return at;
}

static long skip_blanks(const char *text, long len, long at)
{
    while (at < len && is_blank_char((unsigned char)text[at]))
        at++;
    return at;
}

bool command_line_read(CommandLine *line, const char *text, long len, bool is_raw)
{
    long starts[MOST_WORDS];
    long at = command_name_length(text, len);
    memset(line, 0, sizeof *line);
    line->force = at > 0 && text[at - 1] == '!';
    for (at = skip_blanks(text, len, at); at >= 0 && at < len; at = at < 0 ? at : skip_blanks(text, len, at)) {
        if (line->count == MOST_WORDS) {
            show_error("too many words");
            at = -1;
            break;
        }
        starts[line->count++] = line->text.len;
        if (is_raw)
            while (at >= 0 && at < len)
                at = add_expanded(&line->text, text, len, at);
        else
            at = add_word(&line->text, text, len, at, true);
        buf_add_char(&line->text, '\0');
    }
    if (line->text.failed)
        show_error("Out of memory");
    if (at < 0 || line->text.failed) {
        command_line_free(line);
        return false;
    }
    for (int i = 0; i < line->count; i++)
        line->words[i] = line->text.data + starts[i];
    return true;
}

void last_word_read(LastWord *word, const char *text, long len)
{
    long at = skip_blanks(text, len, command_name_length(text, len));
    *word = (LastWord){.start = at};
    while (at < len) {
        long end = add_word(&word->text, text, len, at, false);
        if (end == len)
            return;
        buf_clear(&word->text);
        at = skip_blanks(text, len, end);
        word->start = at;
        word->number++;
    }
}

void command_line_free(CommandLine *line)
{
    buf_free(&line->text);
    line->count = 0;
}
