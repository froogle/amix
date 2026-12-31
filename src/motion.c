#include "motion.h"

CharKind char_kind(int c)
{
    if (c < 0)
        return CHAR_END;
    if (c == '\n' || c == '\r')
        return CHAR_LINE_END;
    if (c == ' ' || c == '\t' || c == '\f' || c == '\v' || c == 0xa0)
        return CHAR_BLANK;
    bool letter = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
    bool accented = (c >= 0xc0 && c != 0xd7 && c != 0xf7) || c == 0xaa || c == 0xb5 || c == 0xba;
    return letter || accented ? CHAR_WORD : CHAR_PUNCTUATION;
}

bool is_blank_char(int c)
{
    return char_kind(c) == CHAR_BLANK;
}

int lower_case(int c)
{
    bool capital = (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7);
    return capital ? c + 32 : c;
}

int upper_case(int c)
{
    bool small = (c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7);
    return small ? c - 32 : c;
}

int other_case(int c)
{
    return lower_case(c) != c ? lower_case(c) : upper_case(c);
}

static bool is_boundary(CharKind a, CharKind b, bool big)
{
    bool both_solid = (a == CHAR_WORD || a == CHAR_PUNCTUATION) && (b == CHAR_WORD || b == CHAR_PUNCTUATION);
    return big && both_solid ? false : a != b;
}

// Are we at the target, having just passed `passed` with `ahead` coming up?
static bool reached(WordTarget target, bool big, CharKind passed, CharKind ahead)
{
    if (!is_boundary(passed, ahead, big))
        return false;
    if (target == WORD_START_NEXT || target == WORD_END_PREV)
        return ahead != CHAR_BLANK;
    return passed != CHAR_BLANK || ahead == CHAR_LINE_END;
}

// One word on, the way Helix does it: the anchor moves up to where the word
// movement really begins, so the result selects just that word.
static Range one_word(const Text *t, Range r, WordTarget target, bool big)
{
    bool back = target == WORD_START_PREV || target == WORD_END_PREV;
    long anchor = r.anchor, head = r.head;
    CharKind passed = char_kind(back ? text_at(t, head) : text_at(t, head - 1));

#define AHEAD() char_kind(back ? text_at(t, head - 1) : text_at(t, head))
#define STEP() (back ? text_prev(t, head) : text_next(t, head))
    while (AHEAD() == CHAR_LINE_END) {
        passed = CHAR_LINE_END;
        head = STEP();
    }
    if (passed == CHAR_LINE_END)
        anchor = head;
    long started_at = head;
    for (CharKind ahead; (ahead = AHEAD()) != CHAR_END; head = STEP()) {
        if (passed == CHAR_END || reached(target, big, passed, ahead)) {
            if (head != started_at)
                break;
            anchor = head;
        }
        passed = ahead;
    }
#undef AHEAD
#undef STEP
    return range_make(anchor, head);
}

Range motion_word(const Text *t, Range r, WordTarget target, bool big, long count)
{
    bool back = target == WORD_START_PREV || target == WORD_END_PREV;
    if (back ? r.head == 0 : r.head == text_len(t))
        return r;
    long cursor = range_cursor(t, r);
    long after = text_next(t, cursor);
    Range now = back ? range_make(after, cursor) : range_make(cursor, after);
    for (; count > 0; count--) {
        Range next = one_word(t, now, target, big);
        if (next.anchor == now.anchor && next.head == now.head)
            break;
        now = next;
    }
    return now;
}

static bool is_wanted(const Text *t, long pos, int wanted)
{
    int c = text_at(t, pos);
    return wanted == '\n' ? c == '\n' || (c == '\r' && text_at(t, pos + 1) == '\n') : c == wanted;
}

long motion_find(const Text *t, long cursor, FindChar find, long count)
{
    long pos = cursor;
    // When the wanted character is right beside us, "till" looks past it.
    long beside = find.forward ? text_next(t, cursor) : text_prev(t, cursor);
    if (!find.onto && is_wanted(t, beside, find.wanted))
        count++;
    while (count > 0) {
        long next = find.forward ? text_next(t, pos) : text_prev(t, pos);
        if (next == pos || next >= text_len(t))
            return -1;
        pos = next;
        if (is_wanted(t, pos, find.wanted))
            count--;
    }
    if (find.onto)
        return pos;
    return find.forward ? text_prev(t, pos) : text_next(t, pos);
}

void range_lines(const Text *t, Range r, long *first, long *last)
{
    long from = range_from(r), to = range_to(r);
    *first = text_line_of(t, from);
    *last = text_line_of(t, to > from ? text_prev(t, to) : to);
}

long first_nonblank(const Text *t, long line)
{
    long pos = text_line_start(t, line);
    while (is_blank_char(text_at(t, pos)))
        pos++;
    return pos;
}

bool line_is_blank(const Text *t, long line)
{
    return first_nonblank(t, line) == text_line_end(t, line);
}

long last_real_line(const Text *t)
{
    long last = text_line_count(t) - 1;
    return last > 0 && text_line_start(t, last) == text_len(t) ? last - 1 : last;
}
