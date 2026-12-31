#include "brackets.h"

#include <string.h>

#include "motion.h"
#include "theme.h"

// Without colours to go by, we give up after this many characters.
#define MAX_PLAIN_SCAN 10000

static const unsigned char brackets[] = "()[]{}<>\xab\xbb";
#define KINDS 5

Pair pair_of(int c)
{
    const unsigned char *at = c > 0 ? (const unsigned char *)strchr((const char *)brackets, c) : NULL;
    if (!at)
        return (Pair){c, c};
    long first = (at - brackets) & ~1L;
    return (Pair){brackets[first], brackets[first + 1]};
}

static bool is_opening(int c)
{
    return pair_of(c).open == c && pair_of(c).close != c;
}

static bool is_bracket(int c)
{
    return pair_of(c).open != pair_of(c).close;
}

// ---- Text of which we know nothing

static long match_in_plain_text(const Text *t, long pos)
{
    int here = text_at(t, pos);
    if (!is_bracket(here))
        return -1;
    Pair pair = pair_of(here);
    int step = here == pair.open ? 1 : -1, other = here == pair.open ? pair.close : pair.open;
    long depth = 0;
    for (long i = 0; i <= MAX_PLAIN_SCAN; i++, pos += step) {
        int c = text_at(t, pos);
        if (c < 0)
            return -1;
        if (c == here)
            depth++;
        else if (c == other && --depth == 0)
            return pos;
    }
    return -1;
}

// ---- Programs

typedef enum { CODE_TEXT, CODE_BRACKET, IN_STRING, IN_COMMENT } Part;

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

// Reads what each character is. It keeps the line it is on, as going from one
// to the next takes work.
typedef struct {
    Document *doc;
    long line_start, line_end;
    long line;
    LineStart start;
    bool only_code; // nothing in it can be a string or a comment
    bool has_styles;
    const unsigned char *styles; // only when they were needed
} Reader;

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

static Reader reader_at(Document *doc, long pos)
{
    Reader reader = {.doc = doc};
    read_line(&reader, text_line_of(&doc->text, pos));
    return reader;
}

static Part part_at(Reader *reader, long pos)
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

// From a bracket to its partner, or -1.
static long match_in_code(Reader *reader, long pos)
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

// The bracket that closes the innermost pair round pos.
static long closing_bracket_after(Reader *reader, long pos)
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

// ---- Strings

// The next place in a string, past what is between { and } in an f-string and
// past line breaks. -1 when there is no more of it.
static long step_in_string(Reader *reader, long pos, int step)
{
    const Text *t = &reader->doc->text;
    for (pos += step; pos >= 0 && pos < text_len(t); pos += step) {
        int c = text_at(t, pos);
        Part part = part_at(reader, pos);
        if (part == IN_STRING)
            return pos;
        if (c == '\n' || c == '\r')
            continue;
        if (part != CODE_BRACKET || c != (step > 0 ? '{' : '}'))
            return -1;
        pos = match_in_code(reader, pos);
        if (pos < 0)
            return -1;
    }
    return -1;
}

static bool is_triple_quote(const Text *t, long pos)
{
    int quote = text_at(t, pos);
    return text_at(t, pos + 1) == quote && text_at(t, pos + 2) == quote;
}

// The last character of the string that starts at pos, or -1.
static long end_of_string(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    int quote = text_at(t, pos) == '<' ? '>' : text_at(t, pos);
    bool is_triple = is_triple_quote(t, pos);
    if (is_triple)
        pos += 2;
    while ((pos = step_in_string(reader, pos, 1)) >= 0) {
        int c = text_at(t, pos);
        if (c == '\\')
            pos++;
        else if (c == quote && !is_triple)
            return pos;
        else if (c == quote && is_triple_quote(t, pos))
            return pos + 2;
    }
    return -1;
}

// The quotes round pos, which is in a string. As in Helix, only a string that
// starts with one quote has them, so not b"" or """a""".
static bool quotes_round(Reader *reader, long pos, long *open, long *close)
{
    const Text *t = &reader->doc->text;
    // Strings may follow each other, so begin with the first of them.
    long start = pos;
    for (long before = pos; before >= 0; before = step_in_string(reader, before, -1))
        start = before;
    while (start >= 0 && start <= pos) {
        long quote = start;
        while (char_kind(text_at(t, quote)) == CHAR_WORD)
            quote++;
        *open = start;
        *close = end_of_string(reader, quote);
        if (*close >= pos)
            return quote == start && !is_triple_quote(t, start);
        if (*close < 0)
            return false;
        start = step_in_string(reader, *close, 1);
    }
    return false;
}

// ---- For commands

static bool is_program(const Document *doc)
{
    return doc->language->highlight != NULL;
}

long matching_bracket(Document *doc, long pos, bool from_inside)
{
    const Text *t = &doc->text;
    if (!is_program(doc))
        return match_in_plain_text(t, pos);
    Reader reader = reader_at(doc, pos);
    Part part = part_at(&reader, pos);
    long open, close;
    if (part == IN_STRING && quotes_round(&reader, pos, &open, &close)) {
        if (pos == close)
            return open;
        if (pos == open || from_inside)
            return close;
    }
    if (part == CODE_BRACKET)
        return match_in_code(&reader, pos);
    close = from_inside ? closing_bracket_after(&reader, pos) : -1;
    return close >= 0 ? close : match_in_plain_text(t, pos);
}

// Goes from pos up or down to the nth of these that has no partner on the way,
// stopping before `end`.
static long lone_bracket(const Text *t, long pos, long end, int wanted, int partner, long nth)
{
    int step = pos < end ? 1 : -1;
    bool either[256] = {false};
    either[wanted] = either[partner] = true;
    long depth = 0;
    for (; (pos = text_find(t, pos, end, either)) >= 0; pos += step) {
        if (text_at(t, pos) != wanted)
            depth++;
        else if (depth > 0)
            depth--;
        else if (--nth == 0)
            return pos;
    }
    return -1;
}

PairResult find_pair(const Text *t, int c, Range r, long nth, long *open, long *close)
{
    Pair pair = pair_of(c);
    long cursor = range_cursor(t, r);
    int here = text_at(t, cursor);
    if (range_to(r) >= text_len(t))
        return PAIR_AT_END_OF_TEXT;
    bool is_quote = pair.open == pair.close;
    if (is_quote && here == pair.open)
        return PAIR_IS_UNCLEAR;
    *open = here == pair.open ? cursor : lone_bracket(t, cursor - 1, -1, pair.open, pair.close, nth);
    if (*open < 0)
        return PAIR_NOT_FOUND;
    *close = here == pair.close ? cursor : lone_bracket(t, cursor + 1, text_len(t), pair.close, pair.open, nth);
    return *close >= 0 ? PAIR_FOUND : PAIR_NOT_FOUND;
}

// Looks no further than MAX_PLAIN_SCAN away, as it has to for every kind.
static PairResult closest_in_plain_text(const Text *t, Range r, long nth, long *open, long *close)
{
    // For each kind, the innermost pair that wasn't counted yet.
    long opens[KINDS], closes[KINDS];
    long first = range_from(r) - MAX_PLAIN_SCAN, last = range_from(r) + MAX_PLAIN_SCAN;
    if (first < -1)
        first = -1;
    if (last > text_len(t))
        last = text_len(t);
    for (int i = 0; i < KINDS; i++) {
        opens[i] = lone_bracket(t, range_from(r) - 1, first, brackets[2 * i], brackets[2 * i + 1], 1);
        closes[i] = lone_bracket(t, range_from(r), last, brackets[2 * i + 1], brackets[2 * i], 1);
    }
    for (;;) {
        int best = -1;
        for (int i = 0; i < KINDS; i++)
            if (opens[i] >= 0 && closes[i] >= 0 && (best < 0 || closes[i] < closes[best]))
                best = i;
        if (best < 0)
            return PAIR_NOT_FOUND;
        *open = opens[best];
        *close = closes[best];
        bool holds_all = *close >= range_to(r) - 1;
        if (holds_all && --nth == 0)
            return PAIR_FOUND;
        opens[best] = lone_bracket(t, *open - 1, first, brackets[2 * best], brackets[2 * best + 1], 1);
        closes[best] = lone_bracket(t, *close + 1, last, brackets[2 * best + 1], brackets[2 * best], 1);
    }
}

PairResult find_closest_pair(Document *doc, Range r, long nth, long *open, long *close)
{
    if (!is_program(doc))
        return closest_in_plain_text(&doc->text, r, nth, open, close);
    // From just past the range, so that one that already is a pair grows.
    long from = range_to(r);
    while (nth > 0) {
        long a = matching_bracket(doc, from, true);
        long b = a < 0 ? -1 : matching_bracket(doc, a, false);
        if (b < 0)
            return PAIR_NOT_FOUND;
        *open = a < b ? a : b;
        *close = a < b ? b : a;
        bool holds_all = *open <= range_from(r) && *close >= range_to(r) - 1;
        if (holds_all)
            nth--;
        from = *close + 1;
    }
    return PAIR_FOUND;
}
