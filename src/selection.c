#include "selection.h"

#include <stdlib.h>
#include <string.h>

#include "memory.h"

long range_from(Range r)
{
    return r.anchor < r.head ? r.anchor : r.head;
}

long range_to(Range r)
{
    return r.anchor < r.head ? r.head : r.anchor;
}

bool range_is_forward(Range r)
{
    return r.head >= r.anchor;
}

long range_cursor(const Text *t, Range r)
{
    return r.head > r.anchor ? text_prev(t, r.head) : r.head;
}

Range range_make(long anchor, long head)
{
    return (Range){anchor, head, NO_COLUMN};
}

Range range_facing(long from, long to, Range like)
{
    return range_is_forward(like) ? range_make(from, to) : range_make(to, from);
}

Range range_put_cursor(const Text *t, Range r, long pos, bool extend)
{
    if (!extend)
        return range_make(pos, text_next(t, pos));
    long anchor = r.anchor;
    if (r.head >= r.anchor && pos < r.anchor)
        anchor = text_next(t, anchor);
    else if (r.head < r.anchor && pos >= r.anchor)
        anchor = text_prev(t, anchor);
    return range_make(anchor, anchor <= pos ? text_next(t, pos) : pos);
}

void selection_add(Selection *s, Range r)
{
    if (s->failed)
        return;
    if (s->count >= MAX_RANGES) {
        s->failed = true;
        return;
    }
    if (s->count == s->cap) {
        long cap = s->cap ? s->cap * 2 : 1;
        Range *ranges = mem_resize(s->ranges, cap * sizeof *ranges);
        if (!ranges) {
            s->failed = true;
            return;
        }
        s->ranges = ranges;
        s->cap = cap;
    }
    s->ranges[s->count++] = r;
}

bool selection_is_same(const Selection *a, const Selection *b)
{
    if (a->count != b->count || a->primary != b->primary)
        return false;
    for (long i = 0; i < a->count; i++)
        if (a->ranges[i].anchor != b->ranges[i].anchor || a->ranges[i].head != b->ranges[i].head)
            return false;
    return true;
}

bool selection_copy(Selection *to, const Selection *from)
{
    memset(to, 0, sizeof *to);
    to->ranges = mem_get(from->count * sizeof *to->ranges);
    if (!to->ranges)
        return false;
    memcpy(to->ranges, from->ranges, from->count * sizeof *to->ranges);
    to->count = to->cap = from->count;
    to->primary = from->primary;
    return true;
}

void selection_free(Selection *s)
{
    mem_free(s->ranges);
    memset(s, 0, sizeof *s);
}

static Range at_least_one_wide(const Text *t, Range r)
{
    long len = text_len(t);
    if (r.anchor > len)
        r.anchor = len;
    if (r.head > len)
        r.head = len;
    if (r.anchor == r.head)
        r.head = text_next(t, r.head);
    return r;
}

static int by_start(const void *a, const void *b)
{
    long x = range_from(*(const Range *)a), y = range_from(*(const Range *)b);
    return x < y ? -1 : x > y;
}

static bool is_sorted(const Selection *s)
{
    for (long i = 1; i < s->count; i++)
        if (range_from(s->ranges[i - 1]) > range_from(s->ranges[i]))
            return false;
    return true;
}

static bool overlap(Range a, Range b)
{
    return range_from(a) == range_from(b) || (range_to(a) > range_from(b) && range_to(b) > range_from(a));
}

Range range_merge(Range a, Range b)
{
    long from = range_from(a) < range_from(b) ? range_from(a) : range_from(b);
    long to = range_to(a) > range_to(b) ? range_to(a) : range_to(b);
    bool both_backward = !range_is_forward(a) && !range_is_forward(b);
    return both_backward ? range_make(to, from) : range_make(from, to);
}

void selection_tidy(Selection *s, const Text *t)
{
    for (long i = 0; i < s->count; i++)
        s->ranges[i] = at_least_one_wide(t, s->ranges[i]);
    long primary_from = range_from(s->ranges[s->primary]);
    if (!is_sorted(s))
        qsort(s->ranges, s->count, sizeof *s->ranges, by_start);

    long kept = 0;
    for (long i = 1; i < s->count; i++) {
        if (overlap(s->ranges[kept], s->ranges[i]))
            s->ranges[kept] = range_merge(s->ranges[kept], s->ranges[i]);
        else
            s->ranges[++kept] = s->ranges[i];
    }
    s->count = kept + 1;
    s->primary = 0;
    while (s->primary + 1 < s->count && range_from(s->ranges[s->primary + 1]) <= primary_from)
        s->primary++;
}

Range selection_primary(const Selection *s)
{
    return s->ranges[s->primary];
}
