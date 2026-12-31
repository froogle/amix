#include "program_objects.h"

#include "brackets.h"
#include "motion.h"
#include "theme.h"

static bool is_python(const Document *doc)
{
    return doc->language == &language_python;
}

bool span_holds(Span span, long pos)
{
    return span.from >= 0 && span.from <= pos && pos < span.to;
}

Span smaller_span(Span a, Span b)
{
    if (a.from < 0)
        return b;
    if (b.from < 0)
        return a;
    return b.to - b.from < a.to - a.from ? b : a;
}

bool next_pair_out(Document *doc, long *from, Span *pair)
{
    long a = matching_bracket(doc, *from, true), b = a < 0 ? -1 : matching_bracket(doc, a, false);
    if (b < 0)
        return false;
    *pair = a < b ? (Span){a, b} : (Span){b, a};
    // With crossed brackets, the partner found may lie before where we began.
    if (pair->to < *from)
        return false;
    *from = pair->to + 1;
    return true;
}

// ---- Comments. Those with nothing but blanks between them go together.

static bool go_together(Reader *reader, Span comment, Span next, Surroundings *round)
{
    Document *doc = reader->doc;
    return !is_python(doc) || python_comments_go_together(doc, text_line_of(&doc->text, comment.from), text_line_of(&doc->text, next.from), round);
}

static long start_of_comments(Reader *reader, Span comment)
{
    const Text *t = &reader->doc->text;
    Surroundings round = {0};
    for (;;) {
        long before = trim_end(t, 0, comment.from) - 1;
        if (before < 0 || part_at(reader, before) != IN_COMMENT)
            return comment.from;
        Span previous = comment_at(reader, before);
        if (!go_together(reader, previous, comment, &round))
            return comment.from;
        comment = previous;
    }
}

static long end_of_comments(Reader *reader, Span comment)
{
    const Text *t = &reader->doc->text;
    Surroundings round = {0};
    for (;;) {
        long at = next_solid(reader, comment.to, text_len(t));
        if (at < 0 || part_at(reader, at) != IN_COMMENT)
            return comment.to;
        Span next = comment_at(reader, at);
        if (!go_together(reader, comment, next, &round))
            return comment.to;
        comment = next;
    }
}

static const bool *comment_signs(const Document *doc)
{
    static const bool slash[256] = {['/'] = true}, hash[256] = {['#'] = true}, any[256] = {['!' ... 255] = true};
    if (doc->language == &language_m68k)
        return any; // what follows the operands needs no mark
    return is_python(doc) ? hash : slash;
}

// Also on a line break in one.
static bool is_in_comment(Reader *reader, long pos)
{
    const Text *t = &reader->doc->text;
    if (pos >= text_len(t))
        return false;
    long end = trim_end(t, 0, pos + 1) - 1;
    return end >= 0 && part_at(reader, end) == IN_COMMENT && (end == pos || comment_at(reader, end).to > pos);
}

static Span comments_round(Document *doc, long pos, bool around)
{
    Reader reader = reader_at(doc, pos);
    if (!is_in_comment(&reader, pos))
        return NO_SPAN;
    Span comment = comment_at(&reader, trim_end(&doc->text, 0, pos + 1) - 1);
    if (around)
        comment.from = start_of_comments(&reader, comment);
    return comment;
}

static Span comments_after(Document *doc, long pos)
{
    const Text *t = &doc->text;
    Reader reader = reader_at(doc, pos);
    long at = pos;
    while (at < text_len(t) && (at = text_find(t, at, text_len(t), comment_signs(doc))) >= 0) {
        if (part_at(&reader, at) != IN_COMMENT) {
            at++;
            continue;
        }
        Span comment = comment_at(&reader, at);
        long first = start_of_comments(&reader, comment), end = end_of_comments(&reader, comment);
        if (first > pos)
            return (Span){first, end};
        at = end;
    }
    return NO_SPAN;
}

static Span comments_before(Document *doc, long pos)
{
    const Text *t = &doc->text;
    Reader reader = reader_at(doc, pos);
    long at = pos;
    while (at > 0 && (at = text_find(t, at - 1, -1, comment_signs(doc))) >= 0) {
        if (part_at(&reader, at) != IN_COMMENT)
            continue;
        Span comment = comment_at(&reader, at);
        if (comment.to < pos)
            return (Span){start_of_comments(&reader, comment), comment.to};
        at = comment.from;
    }
    return NO_SPAN;
}

// ---- What stands in brackets with commas between: arguments and entries

typedef struct {
    Span all;     // without the comma
    long comma;   // the one after it, or -1
    long divider; // the = or : in it, or -1
} Item;

// Goes through the items of one pair of brackets.
typedef struct {
    Reader *reader;
    long at, close;
    bool is_loop; // [a for a in b] has no items
    bool has_directives; // lines such as #ifdef may stand between them
} Items;

static Items items_in(Reader *reader, Span pair)
{
    return (Items){reader, pair.from + 1, pair.to, false, !is_python(reader->doc)};
}

// The : of a lambda of Python, or `end`.
static long colon_of_lambda(Reader *reader, long pos, long end)
{
    static const bool wanted[256] = {[':'] = true, ['('] = true, ['['] = true, ['{'] = true};
    const Text *t = &reader->doc->text;
    for (; (pos = text_find(t, pos, end, wanted)) >= 0; pos++) {
        Part part = part_at(reader, pos);
        if (part == CODE_TEXT)
            return pos;
        if (part == CODE_BRACKET && (pos = match_in_code(reader, pos)) < 0)
            break;
    }
    return end;
}

// Where the item that starts at `from` ends.
static long end_of_item(Items *items, long from, Item *item)
{
    static const bool wanted[256] = {['('] = true, ['['] = true, ['{'] = true, ['<'] = true, [','] = true, ['/'] = true,
        ['#'] = true, ['='] = true, [':'] = true, ['f'] = true, ['l'] = true};
    Reader *reader = items->reader;
    const Text *t = &reader->doc->text;
    bool python = is_python(reader->doc);
    for (long pos = from; pos < items->close && (pos = text_find(t, pos, items->close, wanted)) >= 0; pos++) {
        int c = text_at(t, pos);
        Part part = part_at(reader, pos);
        if (part == IN_COMMENT) {
            long next = next_code(reader, pos, items->close);
            if (next < 0 || text_at(t, next) == ',')
                return pos;
            pos = next - 1;
        } else if (part == CODE_BRACKET && is_opening(c)) {
            pos = match_in_code(reader, pos);
            if (pos < 0)
                return items->close;
        } else if (part == CODE_TEXT && c == '#' && items->has_directives && is_directive_line(reader, text_line_of(t, pos))) {
            return pos;
        } else if (part == CODE_TEXT && c == ',') {
            item->comma = pos;
            return pos;
        } else if (part == CODE_TEXT && c == (python ? ':' : '=') && item->divider < 0) {
            item->divider = pos;
        } else if (part == CODE_TEXT && python && is_word_at(t, pos, "lambda")) {
            pos = colon_of_lambda(reader, pos, items->close);
        } else if (part == CODE_TEXT && python && is_word_at(t, pos, "for")) {
            items->is_loop = true;
            return pos;
        }
    }
    return items->close;
}

// The next thing between the brackets, past any preprocessor lines.
static long start_of_item(Items *items)
{
    Reader *reader = items->reader;
    const Text *t = &reader->doc->text;
    long pos = next_solid(reader, items->at, items->close);
    bool skipped = false;
    while (pos >= 0 && items->has_directives && text_at(t, pos) == '#' && is_directive_line(reader, text_line_of(t, pos))) {
        long line = text_line_of(t, pos);
        while (is_directive_line(reader, line))
            line++;
        pos = next_solid(reader, text_line_start(t, line), items->close);
        skipped = true;
    }
    // The comma of the item above may come only now.
    return skipped && text_at(t, pos) == ',' ? next_solid(reader, pos + 1, items->close) : pos;
}

static bool next_item(Items *items, Item *item)
{
    Reader *reader = items->reader;
    const Text *t = &reader->doc->text;
    long from = items->is_loop ? -1 : start_of_item(items);
    if (from < 0)
        return false;
    *item = (Item){NO_SPAN, -1, -1};
    long end;
    if (part_at(reader, from) == IN_COMMENT) {
        end = comment_at(reader, from).to;
        long next = next_solid(reader, end, items->close);
        if (text_at(t, next) == ',')
            item->comma = next;
    } else {
        end = end_of_item(items, from, item);
    }
    item->all = (Span){from, trim_end(t, from, end)};
    items->at = item->comma >= 0 ? item->comma + 1 : end;
    return true;
}

// Whether the brackets of C at `open` hold items of this kind.
static bool c_has_items(Reader *reader, long open, int kind)
{
    const Text *t = &reader->doc->text;
    bool may_be = text_at(t, open) == (kind == 'e' ? '{' : '(') && !(kind == 'e' && follows_parens(reader, open));
    if (!may_be)
        return false;
    BracketUse use = highlight_bracket_use(reader->doc, open);
    if (kind == 'e')
        return use == ENUM_BODY || (use == VALUE_LIST && !is_lambda_body(reader, open) && !holds_statements(reader, open));
    if (use != EXPRESSION_PARENS)
        return use == ARGUMENT_LIST;
    long before = code_before(reader, open - 1);
    int last = text_at(t, before);
    if (last == ')') {
        // (*f)(these), but not (int)(this)
        long partner = match_in_code(reader, before);
        return partner >= 0 && highlight_bracket_use(reader->doc, partner) != OTHER_USE;
    }
    if (char_kind(last) != CHAR_WORD)
        return last == ']';
    long word = word_start(t, before);
    return !is_keyword_at(reader, before) && !is_word_at(t, word, "decltype") && !is_word_at(t, word, "static_assert");
}

static bool python_has_items(Reader *reader, Span pair, int kind)
{
    const Text *t = &reader->doc->text;
    int c = text_at(t, pair.from);
    long before = code_before(reader, pair.from - 1);
    part_at(reader, pair.from);
    bool starts_statement = before < reader->line_start && reader->start.depth == 0;
    int last = starts_statement ? -1 : text_at(t, before);
    bool follows_value = last == ')' || last == ']' || last == '}' || last == '"' || last == '\'' || (char_kind(last) == CHAR_WORD && !is_keyword_at(reader, before));
    bool is_replacement = c == '{' && style_at(reader, pair.from) == SYN_PUNCTUATION_SPECIAL; // f"{this}"
    bool may_be = kind == 'a' ? c == '(' && follows_value : c == '{' ? !is_replacement : !follows_value;
    if (!may_be)
        return false;
    long after = next_code(reader, pair.to + 1, text_len(t));
    bool is_target = kind == 'e' && starts_statement && text_at(t, after) == '=' && text_at(t, after + 1) != '='; // [a, b] = c
    if (is_target)
        return false;
    // (a) is no tuple, and [a for a in b] is no list. Helix takes the a: b of
    // {a: b for a in c} for an entry, though.
    Items items = items_in(reader, pair);
    Item item;
    while (next_item(&items, &item)) {
        if (items.is_loop)
            return c == '{' && item.divider >= 0;
        if (c != '(' || kind == 'a' || item.comma >= 0)
            return true;
    }
    return false;
}

static bool has_items(Reader *reader, Span pair, int kind)
{
    if (part_at(reader, pair.from) != CODE_BRACKET)
        return false;
    return is_python(reader->doc) ? python_has_items(reader, pair, kind) : c_has_items(reader, pair.from, kind);
}

// The key or the value of an entry, whichever holds pos.
static Span side_of_entry(Reader *reader, const Item *item, long pos)
{
    const Text *t = &reader->doc->text;
    if (pos < item->divider)
        return (Span){item->all.from, trim_end(t, item->all.from, item->divider)};
    long value = next_code(reader, item->divider + 1, item->all.to);
    return value < 0 ? NO_SPAN : (Span){value, item->all.to};
}

// Goes through those items that are objects.
typedef struct {
    Items items;
    int kind;
    bool is_enum;
    bool is_dict; // or a set
    bool skips_comments; // they count in a list of values, but not here
} List;

static bool is_spread(const Text *t, const Item *item)
{
    return text_at(t, item->all.from) == '*' && text_at(t, item->all.from + 1) == '*';
}

// A set holds something that has no key.
static bool is_set(Items items)
{
    const Text *t = &items.reader->doc->text;
    Item item;
    while (next_item(&items, &item))
        if (part_at(items.reader, item.all.from) != IN_COMMENT)
            return item.divider < 0 && !is_spread(t, &item);
    return false;
}

static bool open_list(Reader *reader, Span pair, int kind, List *list)
{
    if (!has_items(reader, pair, kind))
        return false;
    bool python = is_python(reader->doc);
    *list = (List){
        .items = items_in(reader, pair),
        .kind = kind,
        .is_enum = !python && highlight_bracket_use(reader->doc, pair.from) == ENUM_BODY,
        .is_dict = python && text_at(&reader->doc->text, pair.from) == '{',
    };
    list->skips_comments = list->is_enum || (list->is_dict && !is_set(list->items));
    return true;
}

static bool next_in_list(List *list, Item *item)
{
    const Text *t = &list->items.reader->doc->text;
    while (next_item(&list->items, item)) {
        if (list->kind == 'a' && item->comma >= 0)
            item->all.to = item->comma + 1;
        bool is_none = (list->is_dict && is_spread(t, item)) || (list->skips_comments && part_at(list->items.reader, item->all.from) == IN_COMMENT);
        if (!is_none)
            return true;
    }
    return false;
}

static Span inside_of_item(List *list, const Item *item, long pos)
{
    Reader *reader = list->items.reader;
    if (list->kind == 'a')
        return (Span){item->all.from, item->comma >= 0 ? trim_end(&reader->doc->text, item->all.from, item->comma) : item->all.to};
    if ((list->is_enum || list->is_dict) && item->divider >= 0)
        return side_of_entry(reader, item, pos);
    return list->is_enum ? item->all : NO_SPAN;
}

static Span item_round(Document *doc, long pos, int kind, bool around)
{
    Reader reader = reader_at(doc, pos);
    long from = pos;
    Span pair;
    while (next_pair_out(doc, &from, &pair)) {
        List list;
        Item item;
        if (!open_list(&reader, pair, kind, &list))
            continue;
        while (next_in_list(&list, &item) && item.all.from <= pos) {
            Span span = around ? item.all : inside_of_item(&list, &item, pos);
            if (span_holds(span, pos))
                return span;
        }
    }
    return NO_SPAN;
}

// The brackets that may have items of this kind.
static const bool *brackets_with(const Document *doc, int kind, bool opening)
{
    static const bool any[2][256] = {
        {[')'] = true, [']'] = true, ['}'] = true},
        {['('] = true, ['['] = true, ['{'] = true},
    };
    static const bool parens[2][256] = {{[')'] = true}, {['('] = true}}, braces[2][256] = {{['}'] = true}, {['{'] = true}};
    if (kind == 'a')
        return parens[opening];
    return is_python(doc) ? any[opening] : braces[opening];
}

static Span item_after(Document *doc, long pos, int kind)
{
    const Text *t = &doc->text;
    Reader reader = reader_at(doc, pos);
    Span best = NO_SPAN, pair;
    List list;
    Item item;
    long from = pos;
    while (best.from < 0 && next_pair_out(doc, &from, &pair))
        if (open_list(&reader, pair, kind, &list))
            while (best.from < 0 && next_in_list(&list, &item))
                if (item.all.from > pos)
                    best = item.all;
    // One in brackets that open before that comes first.
    long end = best.from < 0 ? text_len(t) : best.from;
    for (long open = pos + 1; open < end && (open = text_find(t, open, end, brackets_with(doc, kind, true))) >= 0; open++) {
        long close = part_at(&reader, open) == CODE_BRACKET ? match_in_code(&reader, open) : -1;
        if (close >= 0 && open_list(&reader, (Span){open, close}, kind, &list) && next_in_list(&list, &item))
            return item.all;
    }
    return best;
}

static Span item_before(Document *doc, long pos, int kind)
{
    const Text *t = &doc->text;
    Reader reader = reader_at(doc, pos);
    Span best = NO_SPAN, pair;
    List list;
    Item item;
    long from = pos;
    while (best.from < 0 && next_pair_out(doc, &from, &pair))
        if (open_list(&reader, pair, kind, &list))
            while (next_in_list(&list, &item) && item.all.to < pos)
                best = item.all;
    // One in brackets that close after that is nearer.
    long end = best.from < 0 ? -1 : best.to - 1;
    for (long close = pos; close - 1 > end && (close = text_find(t, close - 1, end, brackets_with(doc, kind, false))) >= 0;) {
        long open = part_at(&reader, close) == CODE_BRACKET ? match_in_code(&reader, close) : -1;
        if (open < 0 || !open_list(&reader, (Span){open, close}, kind, &list))
            continue;
        Span last = NO_SPAN;
        while (next_in_list(&list, &item))
            last = item.all;
        if (last.from >= 0)
            return last;
    }
    return best;
}

// ---- Any kind

bool has_objects(const Document *doc, int kind)
{
    return is_program(doc) && (kind == 'c' || doc->language != &language_m68k);
}

static Span find_round(Document *doc, long pos, int kind, bool around)
{
    if (!has_objects(doc, kind))
        return NO_SPAN;
    if (kind == 'c')
        return comments_round(doc, pos, around);
    if (kind == 'a' || kind == 'e')
        return item_round(doc, pos, kind, around);
    return is_python(doc) ? python_object_round(doc, pos, kind, around) : c_object_round(doc, pos, kind, around);
}

static Span find_after(Document *doc, long pos, int kind)
{
    if (!has_objects(doc, kind))
        return NO_SPAN;
    if (kind == 'c')
        return comments_after(doc, pos);
    if (kind == 'a' || kind == 'e')
        return item_after(doc, pos, kind);
    return is_python(doc) ? python_object_after(doc, pos, kind) : c_object_after(doc, pos, kind);
}

static Span find_before(Document *doc, long pos, int kind)
{
    if (!has_objects(doc, kind))
        return NO_SPAN;
    if (kind == 'c')
        return comments_before(doc, pos);
    if (kind == 'a' || kind == 'e')
        return item_before(doc, pos, kind);
    return is_python(doc) ? python_object_before(doc, pos, kind) : c_object_before(doc, pos, kind);
}

// What was found by a search that Esc stopped may not be the right one.
static Span unless_stopped(Span found)
{
    return highlight_was_stopped() ? NO_SPAN : found;
}

Span object_round(Document *doc, long pos, int kind, bool around)
{
    return unless_stopped(find_round(doc, pos, kind, around));
}

Span object_after(Document *doc, long pos, int kind)
{
    return unless_stopped(find_after(doc, pos, kind));
}

Span object_before(Document *doc, long pos, int kind)
{
    return unless_stopped(find_before(doc, pos, kind));
}
