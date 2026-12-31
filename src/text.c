#include "text.h"

#include <string.h>

long count_newlines(const char *data, long len)
{
    long count = 0;
    for (const char *p = data, *end = data + len; p < end && (p = memchr(p, '\n', end - p)); p++)
        count++;
    return count;
}

bool text_init(Text *t, const char *data, long len)
{
    memset(t, 0, sizeof *t);
    if (!text_reserve(t, len, 1 + count_newlines(data, len)))
        return false;
    t->lines[0] = (Line){0, 0, false};
    t->line_gap = 1;
    t->line_gap_len--;
    text_replace(t, 0, 0, data, len);
    return true;
}

void text_free(Text *t)
{
    mem_free(t->bytes);
    mem_free(t->lines);
    memset(t, 0, sizeof *t);
}

long text_len(const Text *t)
{
    return t->cap - t->gap_len;
}

long text_line_count(const Text *t)
{
    return t->line_cap - t->line_gap_len;
}

int text_at(const Text *t, long pos)
{
    if (pos < 0 || pos >= text_len(t))
        return -1;
    return (unsigned char)t->bytes[pos < t->gap ? pos : pos + t->gap_len];
}

void text_add_to(Buf *to, const Text *t, long from, long until)
{
    if (!buf_reserve(to, until - from))
        return;
    text_copy(t, from, until - from, to->data + to->len);
    to->len += until - from;
}

const char *text_run(const Text *t, long pos, long *len)
{
    if (pos < t->gap) {
        *len = t->gap - pos;
        return t->bytes + pos;
    }
    *len = text_len(t) - pos;
    return t->bytes + pos + t->gap_len;
}

void text_copy(const Text *t, long pos, long len, char *to)
{
    while (len > 0) {
        long run;
        const char *from = text_run(t, pos, &run);
        if (run > len)
            run = len;
        memcpy(to, from, run);
        to += run;
        pos += run;
        len -= run;
    }
}

long text_next(const Text *t, long pos)
{
    if (pos >= text_len(t))
        return text_len(t);
    bool pair = text_at(t, pos) == '\r' && text_at(t, pos + 1) == '\n';
    return pos + (pair ? 2 : 1);
}

long text_prev(const Text *t, long pos)
{
    if (pos <= 0)
        return 0;
    bool pair = text_at(t, pos - 1) == '\n' && text_at(t, pos - 2) == '\r';
    return pos - (pair ? 2 : 1);
}

static long find_down(const Text *t, long pos, long end, const bool *wanted)
{
    while (pos < end) {
        long len;
        const unsigned char *run = (const unsigned char *)text_run(t, pos, &len);
        const unsigned char *stop = run + (len < end - pos ? len : end - pos);
        for (const unsigned char *at = run; at < stop; at++)
            if (wanted[*at])
                return pos + (at - run);
        pos += stop - run;
    }
    return -1;
}

static long find_up(const Text *t, long pos, long end, const bool *wanted)
{
    while (pos > end) {
        bool after_gap = pos >= t->gap;
        long first = after_gap ? t->gap : 0;
        if (first <= end)
            first = end + 1;
        const unsigned char *run = (const unsigned char *)t->bytes + first + (after_gap ? t->gap_len : 0);
        for (const unsigned char *at = run + (pos - first); at >= run; at--)
            if (wanted[*at])
                return first + (at - run);
        pos = first - 1;
    }
    return -1;
}

long text_find(const Text *t, long pos, long end, const bool wanted[256])
{
    return pos < end ? find_down(t, pos, end, wanted) : find_up(t, pos, end, wanted);
}

bool text_uses_crlf(const Text *t)
{
    long first_end = text_line_end(t, 0);
    return text_at(t, first_end) == '\r' && text_line_count(t) > 1;
}

static Line *line_entry(const Text *t, long line)
{
    return &t->lines[line < t->line_gap ? line : line + t->line_gap_len];
}

long text_line_start(const Text *t, long line)
{
    if (line >= text_line_count(t))
        return text_len(t);
    long start = line_entry(t, line)->start;
    return line < t->line_gap ? start : start + text_len(t);
}

long text_line_end(const Text *t, long line)
{
    if (line + 1 >= text_line_count(t))
        return text_len(t);
    return text_prev(t, text_line_start(t, line + 1));
}

long text_line_of(const Text *t, long pos)
{
    long low = 0, high = text_line_count(t);
    while (high - low > 1) {
        long middle = low + (high - low) / 2;
        if (text_line_start(t, middle) <= pos)
            low = middle;
        else
            high = middle;
    }
    return low;
}

bool text_line_is_long(const Text *t, long line)
{
    return text_line_end(t, line) - text_line_start(t, line) > LONG_LINE;
}

long text_column(const Text *t, long pos, int tab_width)
{
    long line = text_line_of(t, pos), start = text_line_start(t, line);
    if (text_line_is_long(t, line))
        return pos - start;
    long column = 0;
    for (long i = start; i < pos; i++)
        column += text_at(t, i) == '\t' ? tab_width - column % tab_width : 1;
    return column;
}

int text_state(const Text *t, long line)
{
    return line_entry(t, line)->state;
}

static void mark_stale(Text *t, long line)
{
    if (line >= text_line_count(t))
        return;
    Line *entry = line_entry(t, line);
    if (!entry->stale)
        t->stale_count++;
    entry->stale = true;
    if (line < t->first_stale)
        t->first_stale = line;
}

void text_set_state(Text *t, long line, int state)
{
    Line *entry = line_entry(t, line);
    if (entry->stale)
        t->stale_count--;
    entry->stale = false;
    if (entry->state == state)
        return;
    entry->state = state;
    mark_stale(t, line + 1);
}

long text_first_stale(Text *t)
{
    if (t->stale_count == 0)
        t->first_stale = text_line_count(t);
    while (t->first_stale < text_line_count(t) && !line_entry(t, t->first_stale)->stale)
        t->first_stale++;
    return t->first_stale;
}

void text_renumber_states(Text *t, const unsigned short *numbers)
{
    for (long line = 0; line < text_line_count(t); line++) {
        Line *entry = line_entry(t, line);
        if (entry->state != STATE_UNKNOWN)
            entry->state = numbers[entry->state];
    }
}

void text_forget_states(Text *t)
{
    for (long line = 1; line < text_line_count(t); line++) {
        line_entry(t, line)->state = STATE_UNKNOWN;
        mark_stale(t, line);
    }
}

static void move_gap(Text *t, long pos)
{
    if (pos == t->gap)
        return;
    char *after_gap = t->bytes + t->gap + t->gap_len;
    if (pos < t->gap)
        memmove(after_gap - (t->gap - pos), t->bytes + pos, t->gap - pos);
    else
        memmove(t->bytes + t->gap, after_gap, pos - t->gap);
    t->gap = pos;
}

static void move_line_gap(Text *t, long line)
{
    long len = text_len(t);
    while (t->line_gap > line) {
        Line moved = t->lines[--t->line_gap];
        moved.start -= len;
        t->lines[t->line_gap + t->line_gap_len] = moved;
    }
    while (t->line_gap < line) {
        Line moved = t->lines[t->line_gap + t->line_gap_len];
        moved.start += len;
        t->lines[t->line_gap++] = moved;
    }
}

static bool grow_bytes(Text *t, long extra)
{
    if (extra <= t->gap_len)
        return true;
    long len = text_len(t);
    long cap = len + extra + len / 8 + 256;
    char *bytes = mem_get(cap);
    if (!bytes)
        return false;
    long after = len - t->gap;
    if (t->bytes) {
        memcpy(bytes, t->bytes, t->gap);
        memcpy(bytes + cap - after, t->bytes + t->cap - after, after);
    }
    mem_free(t->bytes);
    t->bytes = bytes;
    t->cap = cap;
    t->gap_len = cap - len;
    return true;
}

static bool grow_lines(Text *t, long extra)
{
    if (extra <= t->line_gap_len)
        return true;
    long count = text_line_count(t);
    long cap = count + extra + count / 8 + 32;
    Line *lines = mem_get(cap * sizeof *lines);
    if (!lines)
        return false;
    long after = count - t->line_gap;
    if (t->lines) {
        memcpy(lines, t->lines, t->line_gap * sizeof *lines);
        memcpy(lines + cap - after, t->lines + t->line_cap - after, after * sizeof *lines);
    }
    mem_free(t->lines);
    t->lines = lines;
    t->line_cap = cap;
    t->line_gap_len = cap - count;
    return true;
}

bool text_reserve(Text *t, long extra_bytes, long extra_lines)
{
    return grow_bytes(t, extra_bytes) && grow_lines(t, extra_lines);
}

void text_replace(Text *t, long pos, long old_len, const char *new_text, long new_len)
{
    move_gap(t, pos);
    move_line_gap(t, text_line_of(t, pos) + 1);
    while (t->line_gap < text_line_count(t) && text_line_start(t, t->line_gap) <= pos + old_len) {
        t->stale_count -= line_entry(t, t->line_gap)->stale;
        t->line_gap_len++;
    }
    t->gap_len += old_len;

    if (new_len > 0)
        memcpy(t->bytes + t->gap, new_text, new_len);
    t->gap += new_len;
    t->gap_len -= new_len;
    if (t->first_stale > t->line_gap)
        t->first_stale = t->line_gap;
    for (long i = 0; i < new_len; i++) {
        if (new_text[i] != '\n')
            continue;
        t->lines[t->line_gap++] = (Line){pos + i + 1, STATE_UNKNOWN, true};
        t->line_gap_len--;
        t->stale_count++;
    }
    mark_stale(t, t->line_gap);
}
