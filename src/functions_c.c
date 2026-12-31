// Functions and classes of C and C++, found from their braces.
#include "program_objects.h"

#include "motion.h"

static const bool braces[256] = {['{'] = true, ['}'] = true};
static const bool braces_and_ends[256] = {['{'] = true, ['}'] = true, [';'] = true};
static const bool statement_edges[256] = {
    ['{'] = true, ['}'] = true, [';'] = true, [':'] = true, ['('] = true, [')'] = true, ['['] = true, [']'] = true, ['>'] = true};
static const bool closing_brace[256] = {['}'] = true};

bool is_directive_line(Reader *reader, long line)
{
    const Text *t = &reader->doc->text;
    part_at(reader, text_line_start(t, line));
    return reader->start.in_directive || (reader->start.in_code && text_at(t, first_nonblank(t, line)) == '#');
}

static bool is_access_word(const Text *t, long pos)
{
    long start = word_start(t, pos);
    return is_word_at(t, start, "public") || is_word_at(t, start, "protected") || is_word_at(t, start, "private");
}

// Past any comments and preprocessor lines.
static long next_statement_code(Reader *reader, long pos, long end)
{
    const Text *t = &reader->doc->text;
    while ((pos = next_code(reader, pos, end)) >= 0) {
        long line = text_line_of(t, pos);
        if (!is_directive_line(reader, line))
            return pos;
        pos = text_line_start(t, line + 1);
    }
    return -1;
}

// Where what comes before the statement ends, going back from the { at `open`.
static long end_of_previous_statement(Reader *reader, long open)
{
    const Text *t = &reader->doc->text;
    long pos = open;
    while ((pos = text_find(t, pos - 1, -1, statement_edges)) >= 0) {
        int c = text_at(t, pos);
        Part part = part_at(reader, pos);
        bool counts = part == CODE_BRACKET || (part == CODE_TEXT && (c == ';' || c == ':'));
        if (!counts || is_directive_line(reader, reader->line))
            continue;
        if (c == ':') {
            long before = code_before(reader, pos - 1);
            if (before >= 0 && is_access_word(t, before))
                return pos + 1;
            continue;
        }
        if (c == ';' || is_opening(c))
            return pos + 1;
        if (c == '}') {
            // One of the values given to a member, as in A() : b{1} {
            int next = text_at(t, next_code(reader, pos + 1, open + 1));
            if (next != '{' && next != ',')
                return pos + 1;
        }
        pos = match_in_code(reader, pos);
        if (pos < 0)
            return -1;
    }
    return 0;
}

// Past what Helix doesn't count as part of a function: template <...>,
// extern "C", and a macro on lines of its own that has no ; after it.
static long skip_prefixes(Reader *reader, long pos, long open)
{
    const Text *t = &reader->doc->text;
    for (;;) {
        long next = next_statement_code(reader, word_end(t, pos), open), after = -1;
        int c = text_at(t, next);
        if (is_word_at(t, pos, "template") && c == '<') {
            after = match_in_code(reader, next);
        } else if (is_word_at(t, pos, "extern") && c == '"') {
            after = next + 1;
            while (after < open && text_at(t, after) != '"')
                after++;
        } else if (c == '(' && word_end(t, pos) > pos) {
            long last = match_in_code(reader, next);
            long below = last < 0 ? -1 : next_statement_code(reader, last + 1, open);
            bool starts_a_line = below >= 0 && text_line_start(t, text_line_of(t, below)) == below;
            if (starts_a_line && char_kind(text_at(t, below)) == CHAR_WORD)
                after = last;
        }
        if (after < 0)
            return pos;
        pos = next_statement_code(reader, after + 1, open);
        if (pos < 0)
            return open;
    }
}

static long start_of_function(Reader *reader, long open)
{
    long pos = end_of_previous_statement(reader, open);
    pos = pos < 0 ? -1 : next_statement_code(reader, pos, open);
    return pos < 0 ? -1 : skip_prefixes(reader, pos, open);
}

// The first struct, class, union or enum that isn't in brackets.
static long start_of_class(Reader *reader, long open)
{
    static const char *const words[] = {"struct", "class", "union", "enum"};
    static const bool wanted[256] = {['s'] = true, ['c'] = true, ['u'] = true, ['e'] = true, ['('] = true, ['['] = true, ['<'] = true};
    const Text *t = &reader->doc->text;
    long pos = end_of_previous_statement(reader, open);
    while (pos >= 0 && pos < open && (pos = text_find(t, pos, open, wanted)) >= 0) {
        Part part = part_at(reader, pos);
        if (part == CODE_BRACKET) {
            pos = match_in_code(reader, pos);
            if (pos < 0)
                return -1;
        } else if (part == CODE_TEXT && !is_directive_line(reader, reader->line)) {
            for (int i = 0; i < 4; i++)
                if (is_word_at(t, pos, words[i]))
                    return pos;
        }
        pos++;
    }
    return -1;
}

// The [ that starts the lambda whose body opens here, or -1.
static long start_of_lambda(Reader *reader, long open)
{
    const Text *t = &reader->doc->text;
    long pos = open;
    if (reader->doc->language != &language_cpp)
        return -1;
    // Back over -> type, noexcept and such, and the parameters.
    while ((pos = code_before(reader, pos - 1)) >= 0) {
        int c = text_at(t, pos);
        bool is_bracket_here = part_at(reader, pos) == CODE_BRACKET;
        if (is_bracket_here && (c == ')' || c == ']' || c == '>')) {
            long close = pos;
            pos = match_in_code(reader, close);
            if (pos < 0)
                return -1;
            if (c == ']') {
                long before = code_before(reader, pos - 1);
                int last = text_at(t, before);
                bool follows_value = (char_kind(last) == CHAR_WORD && !is_keyword_at(reader, before)) || last == ')' || last == ']' || last == '[';
                return follows_value ? -1 : pos;
            }
        } else if (char_kind(c) == CHAR_WORD) {
            pos = word_start(t, pos);
        } else if (!(c == ':' || c == '*' || c == '&' || c == '>' || c == '-')) {
            return -1;
        }
    }
    return -1;
}

bool is_lambda_body(Reader *reader, long open)
{
    return start_of_lambda(reader, open) >= 0;
}

bool follows_parens(Reader *reader, long open)
{
    const Text *t = &reader->doc->text;
    long before = code_before(reader, open - 1);
    if (text_at(t, before) != ')' || text_at(t, before - 1) == ')')
        return false;
    // Not so after a type, as in a = (struct b){ 1 } or return (c){ 2 }.
    long name = code_before(reader, match_in_code(reader, before) - 1);
    return char_kind(text_at(t, name)) == CHAR_WORD && !is_word_at(t, word_start(t, name), "return");
}

bool holds_statements(Reader *reader, long open)
{
    static const bool wanted[256] = {[';'] = true, ['('] = true, ['['] = true, ['{'] = true, ['}'] = true};
    const Text *t = &reader->doc->text;
    for (long pos = open + 1; (pos = text_find(t, pos, text_len(t), wanted)) >= 0; pos++) {
        Part part = part_at(reader, pos);
        int c = text_at(t, pos);
        if (part == CODE_TEXT && c == ';')
            return true;
        if (part == CODE_BRACKET && (c == '}' || (pos = match_in_code(reader, pos)) < 0))
            return false;
    }
    return false;
}

// What the { at `open` belongs to, if that is of this kind.
static bool object_of_brace(Reader *reader, long open, int kind, Object *object)
{
    if (part_at(reader, open) != CODE_BRACKET || (kind == 't' && follows_parens(reader, open)))
        return false;
    BracketUse use = highlight_bracket_use(reader->doc, open);
    long start = -1;
    if (kind == 't')
        start = use == CLASS_BODY || use == ENUM_BODY ? start_of_class(reader, open) : -1;
    else if (kind == 'f' && use == FUNCTION_BODY)
        start = start_of_function(reader, open);
    else if (kind == 'f' && (use == OTHER_USE || use == VALUE_LIST))
        start = start_of_lambda(reader, open);
    bool follows_macro = kind == 'f' && start < 0 && use == VALUE_LIST && holds_statements(reader, open); // f() MACRO {
    if (follows_macro)
        start = start_of_function(reader, open);
    long close = start < 0 ? -1 : match_in_code(reader, open);
    if (close < 0)
        return false;
    *object = (Object){{start, close + 1}, {open, close + 1}};
    return true;
}

// The one that starts at `from` or before, and whose { is at pos or after.
static Span object_opening_after(Reader *reader, long pos, long from, int kind)
{
    const Text *t = &reader->doc->text;
    for (; (pos = text_find(t, pos, text_len(t), braces_and_ends)) >= 0; pos++) {
        Part part = part_at(reader, pos);
        if (text_at(t, pos) != '{') {
            if (part == CODE_TEXT || part == CODE_BRACKET)
                return NO_SPAN;
            continue;
        }
        Object object;
        if (object_of_brace(reader, pos, kind, &object))
            return object.around.from <= from ? object.around : NO_SPAN;
        long close = part == CODE_BRACKET ? match_in_code(reader, pos) : pos;
        if (close < 0)
            return NO_SPAN;
        pos = close;
    }
    return NO_SPAN;
}

Span c_object_round(Document *doc, long pos, int kind, bool around)
{
    Reader reader = reader_at(doc, pos);
    Span best = around ? object_opening_after(&reader, pos, pos, kind) : NO_SPAN;
    long from = pos;
    Span pair;
    while (next_pair_out(doc, &from, &pair)) {
        Object object;
        if (text_at(&doc->text, pair.from) != '{' || !object_of_brace(&reader, pair.from, kind, &object))
            continue;
        Span span = around ? object.around : object.inside;
        if (span_holds(span, pos))
            return smaller_span(best, span);
    }
    return best;
}

Span c_object_after(Document *doc, long pos, int kind)
{
    const Text *t = &doc->text;
    Reader reader = reader_at(doc, pos);
    for (long open = pos; (open = text_find(t, open, text_len(t), braces)) >= 0; open++) {
        Object object;
        if (text_at(t, open) != '{' || !object_of_brace(&reader, open, kind, &object) || object.around.from <= pos)
            continue;
        // A lambda may be in the head of a constructor.
        Span outer = object_opening_after(&reader, object.around.to, object.around.from, kind);
        return outer.from > pos ? outer : object.around;
    }
    return NO_SPAN;
}

Span c_object_before(Document *doc, long pos, int kind)
{
    const Text *t = &doc->text;
    Reader reader = reader_at(doc, pos);
    for (long close = pos - 1; close > 0 && (close = text_find(t, close - 1, -1, closing_brace)) >= 0;) {
        long open = part_at(&reader, close) == CODE_BRACKET ? match_in_code(&reader, close) : -1;
        Object object;
        if (open >= 0 && object_of_brace(&reader, open, kind, &object))
            return object.around;
    }
    return NO_SPAN;
}
