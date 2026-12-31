#include "code_reader.h"

#include <string.h>

#include "theme.h"

const unsigned char brackets[] = "()[]{}<>\xab\xbb";

Pair pair_of(int c)
{
    const unsigned char *at = c > 0 ? (const unsigned char *)strchr((const char *)brackets, c) : NULL;
    if (!at)
        return (Pair){c, c};
    long first = (at - brackets) & ~1L;
    return (Pair){brackets[first], brackets[first + 1]};
}

bool is_opening(int c)
{
    return pair_of(c).open == c && pair_of(c).close != c;
}

bool is_bracket(int c)
{
    return pair_of(c).open != pair_of(c).close;
}

// ---- What each character is

static Part part_of_style(int style, int c)
{
    switch (style) {
    case SYN_BRACKET:
        return CODE_BRACKET;
    case SYN_PUNCTUATION_SPECIAL: // in an f-string
        return is_bracket(c) ? CODE_BRACKET : CODE_TEXT;
    case SYN_STRING:
    case SYN_CHARACTER:
    case SYN_ESCAPE:
        return IN_STRING;
    case SYN_COMMENT:
    case SYN_URL:
    case SYN_TAG:
    case SYN_HINT:
    case SYN_INFO:
    case SYN_WARNING:
    case UI_ERROR:
        return IN_COMMENT;
    default:
        return CODE_TEXT;
    }
}

static void read_line(Reader *reader, long line)
{
    static const bool hides_code[256] = {['"'] = true, ['\''] = true, ['/'] = true, ['#'] = true, ['\\'] = true};
    const Text *t = &reader->doc->text;
    highlight_reach(reader->doc, line);
    reader->line = line;
    reader->line_start = text_line_start(t, line);
    reader->line_end = line + 1 < text_line_count(t) ? text_line_start(t, line + 1) : text_len(t) + 1;
    reader->has_styles = false;
    if (!highlight_line_start(reader->doc, line, &reader->start))
        reader->start = (LineStart){.depth = -1, .in_code = true};
    reader->only_code = reader->start.in_code && text_find(t, reader->line_start, text_line_end(t, line), hides_code) < 0;
}

Reader reader_at(Document *doc, long pos)
{
    Reader reader = {.doc = doc};
    read_line(&reader, text_line_of(&doc->text, pos));
    return reader;
}

Part part_at(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    if (pos < reader->line_start || pos >= reader->line_end)
        read_line(reader, text_line_of(t, pos));
    int c = text_at(t, pos);
    if (c < 0 || c == '\n' || c == '\r')
        return CODE_TEXT;
    bool may_be_less_than = c == '<' || c == '>';
    if (reader->only_code && !may_be_less_than)
        return is_bracket(c) ? CODE_BRACKET : CODE_TEXT;
    if (!reader->has_styles)
        reader->styles = highlight_line(reader->doc, reader->line);
    reader->has_styles = true;
    if (!reader->styles)
        return is_bracket(c) && !may_be_less_than ? CODE_BRACKET : CODE_TEXT;
    return part_of_style(reader->styles[pos - reader->line_start], c);
}

// Brackets may be missing while a program is being typed. So a } closes all that
// is still open since its {, and a ) or ] in between can't go past that {.
#define MAX_NESTED 200

typedef struct {
    char opened[MAX_NESTED]; // those we went past and that aren't closed yet
    int count;
} Nested;

static bool is_brace(int c)
{
    return c == '{' || c == '}';
}

// Takes out what this one closes. False when nothing here was opened for it.
static bool close_nested(Nested *nested, int c)
{
    Pair pair = pair_of(c);
    for (int i = nested->count - 1; i >= 0; i--) {
        if (pair_of((unsigned char)nested->opened[i]).open == pair.open) {
            nested->count = i;
            return true;
        }
        if (is_brace(nested->opened[i]) && !is_brace(c))
            return true; // it has no partner, so it doesn't count
    }
    return false;
}

static const bool braces[256] = {['{'] = true, ['}'] = true};
static const bool most_brackets[256] = {['{'] = true, ['}'] = true, ['('] = true, [')'] = true, ['['] = true, [']'] = true};
static const bool all_brackets[256] = {
    ['{'] = true, ['}'] = true, ['('] = true, [')'] = true, ['['] = true, [']'] = true, ['<'] = true, ['>'] = true};

long match_in_code(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    int first = text_at(t, pos);
    bool forward = is_opening(first);
    long end = forward ? text_len(t) : -1;
    // Only braces matter to a brace.
    const bool *wanted = is_brace(first) ? braces : first == '<' || first == '>' ? all_brackets : most_brackets;
    Nested nested = {{first}, 1};
    while ((pos = text_find(t, forward ? pos + 1 : pos - 1, end, wanted)) >= 0) {
        if (part_at(reader, pos) != CODE_BRACKET)
            continue;
        int c = text_at(t, pos);
        if (is_opening(c) == forward) {
            if (nested.count == MAX_NESTED)
                return -1;
            nested.opened[nested.count++] = c;
        } else if (!close_nested(&nested, c)) {
            return -1;
        } else if (nested.count == 0) {
            return pos;
        }
    }
    return -1;
}

long closing_bracket_after(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    const bool *wanted = all_brackets;
    long first_line = reader->line;
    Nested nested = {{0}, 0};
    for (; (pos = text_find(t, pos, text_len(t), wanted)) >= 0; pos++) {
        Part part = part_at(reader, pos);
        bool all_closed = nested.count == 0 && reader->line > first_line;
        if (all_closed && reader->start.depth == 0)
            return -1;
        if (all_closed && reader->start.in_braces)
            wanted = braces; // others can't go past the one that ends it
        int c = text_at(t, pos);
        if (part != CODE_BRACKET || !wanted[c])
            continue;
        if (is_opening(c)) {
            if (nested.count == MAX_NESTED)
                return -1;
            nested.opened[nested.count++] = c;
        } else if (!close_nested(&nested, c)) {
            Reader back = *reader;
            if (match_in_code(&back, pos) >= 0)
                return pos;
        }
    }
    return -1;
}
