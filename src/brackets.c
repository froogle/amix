#include "brackets.h"

#include "code_reader.h"
#include "motion.h"

// Without colours to go by, we give up after this many characters.
#define MAX_PLAIN_SCAN 10000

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

static bool has_c_strings(const Document *doc)
{
    return doc->language != &language_m68k;
}

static bool is_triple_quote(const Document *doc, long pos)
{
    const Text *t = &doc->text;
    int quote = text_at(t, pos);
    return has_c_strings(doc) && text_at(t, pos + 1) == quote && text_at(t, pos + 2) == quote;
}

// The last character of the string that starts at pos, or -1.
static long end_of_string(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    int quote = text_at(t, pos) == '<' ? '>' : text_at(t, pos);
    bool is_triple = is_triple_quote(reader->doc, pos), has_escapes = has_c_strings(reader->doc);
    if (is_triple)
        pos += 2;
    while ((pos = step_in_string(reader, pos, 1)) >= 0) {
        int c = text_at(t, pos);
        bool is_double = !has_escapes && c == quote && text_at(t, pos + 1) == quote; // the quote itself
        if ((has_escapes && c == '\\') || is_double)
            pos++;
        else if (c == quote && !is_triple)
            return pos;
        else if (c == quote && is_triple_quote(reader->doc, pos))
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
            return quote == start && !is_triple_quote(reader->doc, start);
        if (*close < 0)
            return false;
        start = step_in_string(reader, *close, 1);
    }
    return false;
}

// ---- For commands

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
    return close >= 0 || highlight_was_stopped() ? close : match_in_plain_text(t, pos);
}

long end_of_index_after(Document *doc, long pos)
{
    const Text *t = &doc->text;
    if (!is_program(doc) || doc->language == &language_cpp || doc->language == &language_m68k)
        return -1;
    Reader reader = reader_at(doc, pos);
    if (char_kind(text_at(t, pos)) != CHAR_WORD || part_at(&reader, pos) != CODE_TEXT || is_keyword_at(&reader, pos))
        return -1;
    for (;;) {
        pos = next_code(&reader, word_end(t, pos), text_len(t));
        int c = text_at(t, pos);
        if (c == '[')
            return match_in_code(&reader, pos);
        if (c == '(')
            pos = match_in_code(&reader, pos);
        else if (c == '-' && text_at(t, pos + 1) == '>')
            pos++;
        else if (c != '.')
            return -1;
        if (pos < 0)
            return -1;
        pos = c == '(' ? pos + 1 : next_code(&reader, pos + 1, text_len(t));
        if (pos < 0)
            return -1;
    }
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
    long opens[BRACKET_KINDS], closes[BRACKET_KINDS];
    long first = range_from(r) - MAX_PLAIN_SCAN, last = range_from(r) + MAX_PLAIN_SCAN;
    if (first < -1)
        first = -1;
    if (last > text_len(t))
        last = text_len(t);
    for (int i = 0; i < BRACKET_KINDS; i++) {
        opens[i] = lone_bracket(t, range_from(r) - 1, first, brackets[2 * i], brackets[2 * i + 1], 1);
        closes[i] = lone_bracket(t, range_from(r), last, brackets[2 * i + 1], brackets[2 * i], 1);
    }
    for (;;) {
        int best = -1;
        for (int i = 0; i < BRACKET_KINDS; i++)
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
        // With crossed brackets, the partner found may lie before where we began.
        if (*close < from)
            return PAIR_NOT_FOUND;
        bool holds_all = *open <= range_from(r) && *close >= range_to(r) - 1;
        if (holds_all)
            nth--;
        from = *close + 1;
    }
    return PAIR_FOUND;
}
