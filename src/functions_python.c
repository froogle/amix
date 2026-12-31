// Functions and classes of Python, found from how far their lines go in.
#include "program_objects.h"

#include <limits.h>

#include "motion.h"

typedef enum { INNER_LINE, STATEMENT_LINE, COMMENT_LINE } LineKind; // an inner one goes on from above, or is empty

static LineKind kind_of_line(Document *doc, long line, int *indent)
{
    const Text *t = &doc->text;
    long first = first_nonblank(t, line);
    LineStart start;
    if (first == text_line_end(t, line))
        return INNER_LINE;
    highlight_reach(doc, line);
    if (!highlight_line_start(doc, line, &start) || start.depth > 0 || !start.in_code)
        return INNER_LINE;
    *indent = text_column(t, first, 8);
    return text_at(t, first) == '#' ? COMMENT_LINE : STATEMENT_LINE;
}

// The object of this kind that the line starts, or -1.
static long head_in_line(const Text *t, long line, int kind)
{
    long start = first_nonblank(t, line), def = start;
    if (kind == 't')
        return is_word_at(t, start, "class") ? start : -1;
    if (is_word_at(t, start, "async"))
        for (def = word_end(t, start); is_blank_char(text_at(t, def)); def++) {
        }
    if (!is_word_at(t, def, "def"))
        return -1;
    if (kind == 'f')
        return start;
    long name = def + 3;
    while (is_blank_char(text_at(t, name)))
        name++;
    for (const char *prefix = "test_"; *prefix; prefix++, name++)
        if (text_at(t, name) != *prefix)
            return -1;
    return start;
}

// The colon that ends the head, or -1.
static long end_of_head(Reader *reader, long head, int indent)
{
    static const bool wanted[256] = {['('] = true, ['['] = true, ['{'] = true, [':'] = true};
    Document *doc = reader->doc;
    const Text *t = &doc->text;
    long first_line = text_line_of(t, head);
    for (long pos = head; (pos = text_find(t, pos, text_len(t), wanted)) >= 0; pos++) {
        Part part = part_at(reader, pos);
        if (reader->line > first_line && kind_of_line(doc, reader->line, &indent) == STATEMENT_LINE)
            return -1;
        if (part == CODE_TEXT && text_at(t, pos) == ':')
            return pos;
        if (part == CODE_BRACKET && (pos = match_in_code(reader, pos)) < 0)
            return -1;
    }
    return -1;
}

// The last line of the statements that start in this one and go in this far.
static long last_line_of_body(Document *doc, long line, int indent, bool is_block)
{
    long last = line;
    bool may_be_over = !is_block; // comments that go in less only belong to it when more follows
    for (line++; line < text_line_count(&doc->text); line++) {
        int here;
        LineKind kind = kind_of_line(doc, line, &here);
        if (kind == STATEMENT_LINE && (here < indent || !is_block))
            break;
        if (kind == COMMENT_LINE && here < indent)
            may_be_over = true;
        if (kind == STATEMENT_LINE)
            may_be_over = false;
        bool is_empty = first_nonblank(&doc->text, line) == text_line_end(&doc->text, line);
        if (!is_empty && !(kind == COMMENT_LINE && may_be_over))
            last = line;
    }
    return last;
}

static bool object_at_head(Document *doc, long head, Object *object)
{
    const Text *t = &doc->text;
    Reader reader = reader_at(doc, head);
    int indent = text_column(t, head, 8), body_indent = indent;
    long colon = end_of_head(&reader, head, indent);
    if (colon < 0)
        return false;
    *object = (Object){{head, colon + 1}, NO_SPAN};
    long body = next_code(&reader, colon + 1, text_len(t));
    long body_line = body < 0 ? -1 : text_line_of(t, body);
    bool is_block = body_line > text_line_of(t, colon);
    if (body < 0)
        return true;
    if (is_block && (kind_of_line(doc, body_line, &body_indent) != STATEMENT_LINE || body_indent <= indent))
        return true;
    long last = last_line_of_body(doc, body_line, body_indent, is_block);
    long end = trim_end(t, body, text_line_end(t, last));
    *object = (Object){{head, end}, {body, end}};
    return true;
}

// Steps up through the statements that this line is part of.
typedef struct {
    Document *doc;
    long line;
    int indent; // of the last one
} Outwards;

// The next one that starts an object of this kind.
static bool next_object_out(Outwards *at, int kind, Object *object)
{
    for (; at->line >= 0 && at->indent > 0; at->line--) {
        int indent;
        if (kind_of_line(at->doc, at->line, &indent) != STATEMENT_LINE || indent >= at->indent)
            continue;
        at->indent = indent;
        long head = head_in_line(&at->doc->text, at->line, kind);
        if (head >= 0 && object_at_head(at->doc, head, object)) {
            at->line--;
            return true;
        }
    }
    return false;
}

Span python_object_round(Document *doc, long pos, int kind, bool around)
{
    Outwards at = {doc, text_line_of(&doc->text, pos), INT_MAX};
    Object object;
    while (next_object_out(&at, kind, &object)) {
        Span span = around ? object.around : object.inside;
        if (span_holds(span, pos))
            return span;
    }
    return NO_SPAN;
}

Span python_object_after(Document *doc, long pos, int kind)
{
    const Text *t = &doc->text;
    for (long line = text_line_of(t, pos); line < text_line_count(t); line++) {
        int indent;
        long head = head_in_line(t, line, kind);
        Object object;
        if (head > pos && kind_of_line(doc, line, &indent) == STATEMENT_LINE && object_at_head(doc, head, &object))
            return object.around;
    }
    return NO_SPAN;
}

Span python_object_before(Document *doc, long pos, int kind)
{
    const Text *t = &doc->text;
    for (long line = text_line_of(t, pos); line >= 0; line--) {
        int indent;
        long head = head_in_line(t, line, kind);
        Object object;
        if (head < 0 || kind_of_line(doc, line, &indent) != STATEMENT_LINE || !object_at_head(doc, head, &object) || object.around.to >= pos)
            continue;
        // One round it may end later, or at the same place.
        Span best = object.around;
        Outwards at = {doc, line - 1, indent};
        while (next_object_out(&at, kind, &object))
            if (object.around.to < pos)
                best = object.around;
        return best;
    }
    return NO_SPAN;
}

static void look_round(Document *doc, long line, long next_line, Surroundings *round)
{
    round->is_known = true;
    round->before = round->after = -1;
    for (long l = line; l >= 0 && kind_of_line(doc, l, &round->before) != STATEMENT_LINE; l--) {
    }
    for (long l = next_line; l < text_line_count(&doc->text) && kind_of_line(doc, l, &round->after) != STATEMENT_LINE; l++) {
    }
}

bool python_comments_go_together(Document *doc, long line, long next_line, Surroundings *round)
{
    int comment = 0, next_comment = 0;
    LineKind kind = kind_of_line(doc, line, &comment);
    kind_of_line(doc, next_line, &next_comment);
    if (!round->is_known)
        look_round(doc, line, next_line, round);
    bool ends_block = (kind != COMMENT_LINE || comment >= round->before) && next_comment < round->before && round->after < round->before;
    return !ends_block;
}
