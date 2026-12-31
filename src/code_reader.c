#include "code_reader.h"

#include <string.h>

#include "motion.h"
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

bool is_program(const Document *doc)
{
    return doc->language->highlight != NULL;
}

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
    bool comments_need_a_mark = reader->doc->language != &language_m68k;
    reader->only_code = comments_need_a_mark && reader->start.in_code && text_find(t, reader->line_start, text_line_end(t, line), hides_code) < 0;
}

Reader reader_at(Document *doc, long pos)
{
    Reader reader = {.doc = doc};
    read_line(&reader, text_line_of(&doc->text, pos));
    return reader;
}

static void go_to(Reader *reader, long pos)
{
    if (pos < reader->line_start || pos >= reader->line_end)
        read_line(reader, text_line_of(&reader->doc->text, pos));
}

static const unsigned char *styles_of_line(Reader *reader)
{
    if (!reader->has_styles)
        reader->styles = highlight_line(reader->doc, reader->line);
    reader->has_styles = true;
    return reader->styles;
}

Part part_at(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    go_to(reader, pos);
    int c = text_at(t, pos);
    if (c < 0 || c == '\n' || c == '\r' || highlight_was_stopped())
        return CODE_TEXT;
    bool may_be_less_than = c == '<' || c == '>';
    if (reader->only_code && !may_be_less_than)
        return is_bracket(c) ? CODE_BRACKET : CODE_TEXT;
    const unsigned char *styles = styles_of_line(reader);
    if (!styles)
        return is_bracket(c) && !may_be_less_than ? CODE_BRACKET : CODE_TEXT;
    return part_of_style(styles[pos - reader->line_start], c);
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

// ---- Steps from one piece of code to the next

static const bool solid[256] = {['!' ... 255] = true};

long next_solid(Reader *reader, long pos, long end)
{
    return pos < end ? text_find(&reader->doc->text, pos, end, solid) : -1;
}

long next_code(Reader *reader, long pos, long end)
{
    while ((pos = next_solid(reader, pos, end)) >= 0 && part_at(reader, pos) == IN_COMMENT)
        pos = comment_at(reader, pos).to;
    return pos;
}

long code_before(Reader *reader, long pos)
{
    while (pos >= 0 && (pos = text_find(&reader->doc->text, pos, -1, solid)) >= 0 && part_at(reader, pos) == IN_COMMENT)
        pos = comment_at(reader, pos).from - 1;
    return pos;
}

long trim_end(const Text *t, long from, long to)
{
    long last = to > from ? text_find(t, to - 1, from - 1, solid) : -1;
    return last < 0 ? from : last + 1;
}

static bool line_starts_in_comment(Reader *reader, long line)
{
    if (line >= text_line_count(&reader->doc->text))
        return false;
    read_line(reader, line);
    return !reader->start.in_code;
}

Span comment_at(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    long first = pos;
    while (first > 0 && part_at(reader, first - 1) == IN_COMMENT)
        first--;
    long line = text_line_of(t, pos), last_line = line;
    bool goes_back = first == text_line_start(t, line) && line_starts_in_comment(reader, line);
    if (goes_back) {
        while (line > 0 && line_starts_in_comment(reader, line))
            line--;
        first = text_line_end(t, line);
        while (first > 0 && part_at(reader, first - 1) == IN_COMMENT)
            first--;
    }
    long end = pos;
    if (line_starts_in_comment(reader, last_line + 1)) {
        while (line_starts_in_comment(reader, last_line + 1))
            last_line++;
        end = text_line_start(t, last_line);
    }
    while (part_at(reader, end) == IN_COMMENT)
        end++;
    return (Span){first, end};
}

bool is_word_at(const Text *t, long pos, const char *word)
{
    if (char_kind(text_at(t, pos - 1)) == CHAR_WORD)
        return false;
    for (; *word; word++, pos++)
        if (text_at(t, pos) != *word)
            return false;
    return char_kind(text_at(t, pos)) != CHAR_WORD;
}

long word_start(const Text *t, long pos)
{
    while (char_kind(text_at(t, pos - 1)) == CHAR_WORD)
        pos--;
    return pos;
}

long word_end(const Text *t, long pos)
{
    while (char_kind(text_at(t, pos)) == CHAR_WORD)
        pos++;
    return pos;
}

int style_at(Reader *reader, long pos)
{
    go_to(reader, pos);
    const unsigned char *styles = styles_of_line(reader);
    return styles ? styles[pos - reader->line_start] : UI_TEXT;
}

bool is_keyword_at(Reader *reader, long pos)
{
    int style = style_at(reader, pos);
    return style >= SYN_KEYWORD && style <= SYN_STORAGE_TYPE;
}
