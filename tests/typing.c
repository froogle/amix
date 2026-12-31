#include "typing.h"

#include "buffers.h"
#include "splits.h"

#include <stdio.h>
#include <string.h>

static Buf shown;

static bool starts_with(const char *text, const char *start)
{
    return strncmp(text, start, strlen(start)) == 0;
}

void open_marked(const char *marked)
{
    Buf text = {0};
    Selection selection = {0};
    long opened_at = 0;
    bool head_first = false, is_primary = false;
    for (const char *p = marked; *p;) {
        if (starts_with(p, "#[") || starts_with(p, "#(")) {
            is_primary = p[1] == '[';
            head_first = p[2] == '|';
            opened_at = text.len;
            p += head_first ? 3 : 2;
        } else if (starts_with(p, "|]#") || starts_with(p, "|)#") || (head_first && (starts_with(p, "]#") || starts_with(p, ")#")))) {
            if (is_primary)
                selection.primary = selection.count;
            selection_add(&selection, head_first ? range_make(text.len, opened_at) : range_make(opened_at, text.len));
            p += head_first ? 2 : 3;
            head_first = false;
        } else {
            buf_add_char(&text, *p++);
        }
    }
    editor_init(40, 12); // ten rows of text, a status line and the message row
    ed.settings.line_numbers = LINE_NUMBERS_NONE;
    show_document(add_document(buf_string(&text), text.len));
    ed.view->doc->indent_with_tabs = false;
    buf_free(&text);
    if (selection.count > 0)
        set_selection(&selection);
}

void press(const char *keys)
{
    for (int key; (key = key_read(&keys));)
        editor_key(key);
}

static void add_marks(long pos)
{
    const Selection *s = &ed.view->selection;
    for (long i = 0; i < s->count; i++) {
        bool primary = i == s->primary;
        if (range_to(s->ranges[i]) == pos) {
            if (range_is_forward(s->ranges[i]))
                buf_add_char(&shown, '|');
            buf_add_string(&shown, primary ? "]#" : ")#");
        }
    }
    for (long i = 0; i < s->count; i++) {
        if (range_from(s->ranges[i]) != pos || pos == range_to(s->ranges[i]))
            continue;
        buf_add_string(&shown, i == s->primary ? "#[" : "#(");
        if (!range_is_forward(s->ranges[i]))
            buf_add_char(&shown, '|');
    }
}

const char *marked_text(void)
{
    buf_clear(&shown);
    long len = text_len(current_text());
    for (long pos = 0; pos <= len; pos++) {
        const Selection *s = &ed.view->selection;
        for (long i = 0; i < s->count; i++)
            if (range_from(s->ranges[i]) == pos && range_to(s->ranges[i]) == pos)
                buf_add_string(&shown, i == s->primary ? "#[" : "#(");
        add_marks(pos);
        if (pos < len)
            buf_add_char(&shown, text_at(current_text(), pos));
    }
    return buf_string(&shown);
}

void close_editor(void)
{
    editor_free();
    buf_free(&shown);
}

void check_typing(const char *before, const char *keys, const char *after, const char *file, int line)
{
    check_typing_in(NULL, before, keys, after, file, line);
}

void check_typing_in(const Language *language, const char *before, const char *keys, const char *after, const char *file, int line)
{
    open_marked(before);
    if (language)
        document_set_language(ed.view->doc, language);
    press(keys);
    check_same(marked_text(), after, file, line);
    close_editor();
}

void put_text(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    fwrite(text, 1, strlen(text), file);
    fclose(file);
}

const char *file_text(const char *path)
{
    static char text[2000];
    FILE *file = fopen(path, "rb");
    if (!file)
        return "(none)";
    text[fread(text, 1, sizeof text - 1, file)] = '\0';
    fclose(file);
    return text;
}

int count_buffers(void)
{
    int count = 0;
    for (const Document *doc = ed.documents; doc; doc = doc->next)
        count++;
    return count;
}
