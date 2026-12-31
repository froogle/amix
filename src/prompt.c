#include "prompt.h"

#include <string.h>

#include "commands.h"
#include "completion.h"

Prompt prompt;

void prompt_open(const char *label, int history, void (*changed)(void), void (*closed)(bool entered))
{
    buf_clear(&prompt.line);
    prompt.is_open = true;
    prompt.label = label;
    prompt.history = history;
    prompt.history_at = -1;
    prompt.cursor = 0;
    prompt.changed = changed;
    prompt.closed = closed;
}

static void close_prompt(bool entered)
{
    prompt.is_open = false;
    prompt.closed(entered);
}

void prompt_cancel(void)
{
    if (prompt.is_open)
        close_prompt(false);
}

bool prompt_take_entered(Buf *line)
{
    const Buf *typed = &prompt.line;
    const Values *history = values_in_register(prompt.history);
    long last_len = 0;
    const char *last = values_count(history) > 0 ? values_get(history, 0, &last_len) : "";
    bool is_last = typed->len == last_len && memcmp(last, typed->data ? typed->data : "", last_len) == 0;
    if (typed->len > 0)
        buf_add(line, typed->data, typed->len);
    else
        buf_add(line, last, last_len);
    if (typed->len > 0 && !is_last && !register_push(prompt.history, typed->data, typed->len))
        show_error("%s", register_problem());
    if (line->failed)
        show_error("Out of memory");
    return line->len > 0 && !line->failed;
}

// ---- Changing the line

void prompt_show_line(const Buf *line)
{
    if (!buf_reserve(&prompt.line, line->len)) {
        prompt.line.failed = false; // it still has what was there
        return;
    }
    buf_clear(&prompt.line);
    buf_add(&prompt.line, line->data, line->len);
    prompt.cursor = line->len;
}

static void insert(const char *text, long len)
{
    Buf *line = &prompt.line;
    if (!buf_reserve(line, len)) {
        line->failed = false; // it still has what was there
        return;
    }
    memmove(line->data + prompt.cursor + len, line->data + prompt.cursor, line->len - prompt.cursor);
    memcpy(line->data + prompt.cursor, text, len);
    line->len += len;
    prompt.cursor += len;
    prompt.changed();
}

static void delete_between(long from, long to)
{
    Buf *line = &prompt.line;
    if (from == to)
        return;
    memmove(line->data + from, line->data + to, line->len - to);
    line->len -= to - from;
    prompt.cursor = from;
    prompt.changed();
}

static void show_from_history(int step)
{
    const Values *values = values_in_register(prompt.history);
    int last = values_count(values) - 1;
    if (last < 0)
        return;
    int at = prompt.history_at + step;
    // As in Helix, going forward from what you typed starts at the oldest.
    if (prompt.history_at < 0 && step < 0)
        at = last;
    prompt.history_at = at < 0 ? 0 : at > last ? last : at;
    long len;
    const char *old = values_get(values, prompt.history_at, &len);
    buf_clear(&prompt.line);
    prompt.cursor = 0;
    if (len > 0)
        insert(old, len);
    else
        prompt.changed();
}

static void insert_from_register(int key)
{
    const Values *values = values_in_register(key);
    long len;
    if (key > 255 || values_count(values) == 0)
        return;
    const char *first = values_get(values, 0, &len);
    insert(first, len);
}

static void insert_word_under_cursor(void)
{
    Text *t = current_text();
    long from = range_cursor(t, selection_primary(&ed.view->selection)), to = from;
    CharKind kind = char_kind(text_at(t, from));
    if (kind != CHAR_WORD && kind != CHAR_PUNCTUATION)
        return;
    while (char_kind(text_at(t, from - 1)) == kind)
        from--;
    while (char_kind(text_at(t, to)) == kind)
        to++;
    Buf word = {0};
    if (buf_reserve(&word, to - from)) {
        text_copy(t, from, to - from, word.data);
        insert(word.data, to - from);
    }
    buf_free(&word);
}

// ---- Keys

static bool ends_word(char c)
{
    return is_blank_char((unsigned char)c) || c == '/' || c == ':';
}

static long word_back(void)
{
    long at = prompt.cursor > 0 ? prompt.cursor - 1 : 0;
    while (at > 0 && !ends_word(prompt.line.data[at - 1]))
        at--;
    return at;
}

static long word_ahead(void)
{
    long at = prompt.cursor;
    while (at < prompt.line.len && !ends_word(prompt.line.data[at]))
        at++;
    return at < prompt.line.len ? at + 1 : at;
}

bool prompt_takes_alt(int letter)
{
    return letter == 'b' || letter == 'f' || letter == 'd';
}

void prompt_key(int key)
{
    long end = prompt.line.len;
    long before = prompt.cursor > 0 ? prompt.cursor - 1 : 0;
    long after = prompt.cursor < end ? prompt.cursor + 1 : end;
    switch (key) {
    case KEY_ESC:
    case CTRL('c'):
        prompt_cancel();
        return;
    case KEY_ENTER:
        if (!completion_enters_folder())
            close_prompt(true);
        return;
    case KEY_TAB:
        completion_step(1);
        return;
    case KEY_SHIFT | KEY_TAB:
        completion_step(-1);
        return;
    case KEY_LEFT:
    case CTRL('b'):
        prompt.cursor = before;
        return;
    case KEY_RIGHT:
    case CTRL('f'):
        prompt.cursor = after;
        return;
    case KEY_CTRL | KEY_LEFT:
    case ALT(KEY_LEFT):
    case ALT('b'):
        prompt.cursor = word_back();
        return;
    case KEY_CTRL | KEY_RIGHT:
    case ALT(KEY_RIGHT):
    case ALT('f'):
        prompt.cursor = word_ahead();
        return;
    case KEY_HOME:
    case CTRL('a'):
        prompt.cursor = 0;
        return;
    case KEY_END:
    case CTRL('e'):
        prompt.cursor = end;
        return;
    case KEY_BACKSPACE:
    case KEY_SHIFT | KEY_BACKSPACE:
    case CTRL('h'):
        delete_between(before, prompt.cursor);
        return;
    case KEY_DELETE:
    case CTRL('d'):
        delete_between(prompt.cursor, after);
        return;
    case CTRL('w'):
    case ALT(KEY_BACKSPACE):
    case CTRL(KEY_BACKSPACE):
        delete_between(word_back(), prompt.cursor);
        return;
    case ALT('d'):
    case ALT(KEY_DELETE):
    case CTRL(KEY_DELETE):
        delete_between(prompt.cursor, word_ahead());
        return;
    case CTRL('u'):
        delete_between(0, prompt.cursor);
        return;
    case CTRL('k'):
        delete_between(prompt.cursor, end);
        return;
    case KEY_UP:
    case CTRL('p'):
        show_from_history(1);
        return;
    case KEY_DOWN:
    case CTRL('n'):
        show_from_history(-1);
        return;
    case CTRL('s'):
        insert_word_under_cursor();
        return;
    case CTRL('r'):
        ed.on_key = insert_from_register;
        return;
    }
    char typed = key;
    if (key >= ' ' && key <= 255)
        insert(&typed, 1);
}
