#include "objects.h"

#include "motion.h"

// ---- Words

static long word_edge(const Text *t, long pos, int step, bool big)
{
    CharKind kind = char_kind(text_at(t, pos));
    for (;; pos += step) {
        CharKind next = char_kind(text_at(t, pos + step));
        bool goes_on = big ? next == CHAR_WORD || next == CHAR_PUNCTUATION : next == kind;
        if (!goes_on)
            return pos;
    }
}

Range object_word(const Text *t, Range r, bool big, bool around)
{
    long cursor = range_cursor(t, r), from = cursor, to = cursor;
    CharKind kind = char_kind(text_at(t, cursor));
    bool on_word = kind == CHAR_WORD || kind == CHAR_PUNCTUATION;
    // On a blank, a big word that ends there is meant.
    if (on_word || big)
        from = word_edge(t, cursor, -1, big);
    if (on_word)
        to = word_edge(t, cursor, 1, big) + 1;
    if (!around || from == to)
        return range_make(from, to);
    long word_end = to;
    while (is_blank_char(text_at(t, to)))
        to++;
    while (to == word_end && is_blank_char(text_at(t, from - 1)))
        from--;
    return range_make(from, to);
}

// ---- Paragraphs, which are lines without an empty one between them

static bool is_empty_line(const Text *t, long line)
{
    return text_line_start(t, line) == text_line_end(t, line);
}

// The first line from here on that is empty, or that isn't.
static long skip_lines(const Text *t, long line, bool empty)
{
    while (line < text_line_count(t) && is_empty_line(t, line) == empty)
        line++;
    return line;
}

// The same going up, giving the line below the one that ends it.
static long skip_lines_back(const Text *t, long line, bool empty)
{
    while (line > 0 && is_empty_line(t, line - 1) == empty)
        line--;
    return line;
}

static long cursor_line(const Text *t, Range r)
{
    return text_line_of(t, range_cursor(t, r));
}

// Whether this line ends the empty ones above a paragraph.
static bool is_last_empty(const Text *t, long line)
{
    bool is_last_line = line + 1 >= text_line_count(t);
    return is_empty_line(t, line) && !is_last_line && !is_empty_line(t, line + 1);
}

static bool begins_paragraph(const Text *t, long line)
{
    return line > 0 && is_empty_line(t, line - 1) && !is_empty_line(t, line);
}

Range next_paragraph(const Text *t, Range r, long count, bool extend)
{
    long cursor = range_cursor(t, r), line = cursor_line(t, r);
    bool at_the_edge = is_last_empty(t, line) && cursor == text_line_end(t, line);
    if (at_the_edge)
        line++;
    for (long before = -1; count > 0 && line != before; count--) {
        before = line;
        line = skip_lines(t, skip_lines(t, line, false), true);
    }
    long head = text_line_start(t, line);
    if (extend)
        return range_make(range_put_cursor(t, r, head, true).anchor, head);
    return range_make(at_the_edge ? r.head : cursor, head);
}

Range previous_paragraph(const Text *t, Range r, long count, bool extend)
{
    long cursor = range_cursor(t, r), line = cursor_line(t, r);
    bool begins = begins_paragraph(t, line), at_the_edge = begins && cursor == text_line_start(t, line);
    if (begins && !at_the_edge)
        line++;
    for (long before = -1; count > 0 && line != before; count--) {
        before = line;
        line = skip_lines_back(t, skip_lines_back(t, line, true), false);
    }
    long head = text_line_start(t, line);
    if (extend)
        return range_make(range_put_cursor(t, r, head, true).anchor, head);
    return range_make(at_the_edge ? cursor : r.head, head);
}

Range object_paragraph(const Text *t, Range r, bool around, long count)
{
    long line = cursor_line(t, r), first;
    bool ends = line > 0 && is_empty_line(t, line) && !is_empty_line(t, line - 1);
    if (ends)
        first = ++line; // just below a paragraph, the next one is meant
    else if (begins_paragraph(t, line))
        first = line;
    else
        first = skip_lines_back(t, skip_lines_back(t, line, true), false);
    long found = 0;
    for (long i = 0; i < count; i++) {
        long text_end = skip_lines(t, line, false);
        found += text_end > line;
        line = skip_lines(t, text_end, true);
    }
    // At the end there may be too few; then the one above is taken along.
    if (found < count && line == text_line_count(t))
        first = skip_lines_back(t, skip_lines_back(t, first, true), false);
    if (!around)
        line = skip_lines_back(t, line, true);
    return range_make(text_line_start(t, first), text_line_start(t, line));
}
