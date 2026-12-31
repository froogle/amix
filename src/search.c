#include "search.h"

#include <string.h>

// ---- Backward

// Look for the last match between these two places. When no match can cross a
// line, going up line by line finds it soonest.
static void begin_backward(Search *s, long from, long to)
{
    s->low = from;
    s->line = regex_crosses_lines(s->regex) ? -1 : text_line_of(s->text, to);
    long line_start = s->line < 0 ? from : text_line_start(s->text, s->line);
    regex_search_init(&s->at, s->regex, s->text, line_start > from ? line_start : from, to);
}

static bool go_up_a_line(Search *s)
{
    if (s->line < 0 || text_line_start(s->text, s->line) <= s->low)
        return false;
    long to = text_line_start(s->text, s->line) - 1; // before the line break
    long from = text_line_start(s->text, --s->line);
    regex_search_init(&s->at, s->regex, s->text, from > s->low ? from : s->low, to);
    return true;
}

// ---- One match

static void finish_with_match(Search *s)
{
    const Selection *from = s->from;
    bool is_worth_it = s->found && s->found_end > 0;
    if (!is_worth_it)
        return;
    Range match = range_facing(s->found_start, s->found_end, selection_primary(from));
    if (!selection_copy(&s->result, from)) {
        s->result.failed = true;
        return;
    }
    if (!s->extend) {
        s->result.ranges[from->primary] = match;
        return;
    }
    selection_add(&s->result, match);
    s->result.primary = s->result.count - 1;
}

// All matches come by; the last one counts, or going forward the first.
static bool found_one(Search *s)
{
    s->found = true;
    s->found_start = s->at.start;
    s->found_end = s->at.end;
    return s->kind == FIND_NEXT;
}

static bool part_is_done(Search *s)
{
    long len = text_len(s->text);
    if (s->found)
        return true;
    if (s->kind == FIND_PREVIOUS && go_up_a_line(s))
        return false;
    if (s->wrapped || !s->may_wrap)
        return true;
    s->wrapped = true;
    if (s->kind == FIND_NEXT)
        regex_search_init(&s->at, s->regex, s->text, 0, len);
    else
        begin_backward(s, range_from(selection_primary(s->from)), len);
    return false;
}

// ---- Every selection

static void begin_range(Search *s)
{
    Range r = s->from->ranges[s->range];
    s->piece_start = range_from(r);
    regex_search_init(&s->at, s->regex, s->text, range_from(r), range_to(r));
}

// True when the rest of this selection doesn't matter.
static bool found_in_range(Search *s)
{
    Range r = s->from->ranges[s->range];
    switch (s->kind) {
    case SELECT_MATCHES:
        // Nothing at the very end is outside the selection, really.
        if (s->at.start < range_to(r) || s->at.end > s->at.start)
            selection_add(&s->result, range_make(s->at.start, s->at.end));
        break;
    case SPLIT_ON_MATCHES:
        selection_add(&s->result, range_make(s->piece_start, s->at.start));
        s->piece_start = s->at.end;
        break;
    default:
        s->found = true;
        return true;
    }
    return s->result.failed;
}

static bool range_is_done(Search *s)
{
    Range r = s->from->ranges[s->range];
    bool is_empty = r.anchor == r.head;
    if (s->kind == SPLIT_ON_MATCHES && (s->piece_start < range_to(r) || is_empty))
        selection_add(&s->result, range_make(s->piece_start, range_to(r)));
    if ((s->kind == KEEP_MATCHING && s->found) || (s->kind == REMOVE_MATCHING && !s->found))
        selection_add(&s->result, r);
    s->found = false;
    if (++s->range == s->from->count || s->result.failed)
        return true;
    begin_range(s);
    return false;
}

// ---- All of them

static bool is_find(const Search *s)
{
    return s->kind == FIND_NEXT || s->kind == FIND_PREVIOUS;
}

void search_begin(Search *s, SearchKind kind, bool extend, Regex *regex, const Text *text, const Selection *from)
{
    *s = (Search){.kind = kind, .extend = extend, .regex = regex, .text = text, .from = from};
    Range primary = selection_primary(from);
    if (kind == FIND_NEXT)
        regex_search_init(&s->at, regex, text, range_to(primary), text_len(text));
    else if (kind == FIND_PREVIOUS)
        begin_backward(s, 0, range_from(primary));
    else
        begin_range(s);
}

bool search_continue(Search *s, long budget)
{
    while (budget > 0) {
        SearchState state = regex_search_next(&s->at, &budget);
        budget--; // so that many empty lines count too
        if (state == SEARCH_GOING_ON)
            return false;
        bool enough = state == SEARCH_ENDED;
        if (state == SEARCH_FOUND)
            enough = is_find(s) ? found_one(s) : found_in_range(s);
        if (!enough)
            continue;
        if (is_find(s) ? part_is_done(s) : range_is_done(s)) {
            if (is_find(s))
                finish_with_match(s);
            return true;
        }
    }
    return false;
}
