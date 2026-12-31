#include "labels.h"

#include "motion.h"

Labels labels;

static bool is_word_char(const Text *t, long pos)
{
    return char_kind(text_at(t, pos)) == CHAR_WORD;
}

static bool is_full(void)
{
    return labels.count == LABEL_LETTERS * LABEL_LETTERS;
}

// The next word of two characters or more after this one, or nothing.
static bool add_next(const Text *t, Range *at, long end)
{
    while (!is_full() && at->head < end) {
        *at = motion_word(t, *at, WORD_END_NEXT, false, 1);
        if (!is_word_char(t, at->head - 1) || !is_word_char(t, at->head - 2))
            continue;
        while (!is_word_char(t, at->anchor))
            at->anchor++;
        labels.words[labels.count++] = *at;
        return true;
    }
    return false;
}

static bool add_previous(const Text *t, Range *at, long start)
{
    while (!is_full() && at->head > start) {
        *at = motion_word(t, *at, WORD_START_PREV, false, 1);
        if (!is_word_char(t, at->head) || !is_word_char(t, at->head + 1))
            continue;
        while (!is_word_char(t, at->anchor - 1))
            at->anchor--;
        labels.words[labels.count++] = *at;
        return true;
    }
    return false;
}

void labels_find(const Text *t, long cursor, long start, long end)
{
    Range down = range_make(cursor, cursor), up = down;
    labels.count = 0;
    // The word under the cursor gets one only when the cursor isn't at its end.
    if (char_kind(text_at(t, cursor)) == CHAR_WORD || char_kind(text_at(t, cursor)) == CHAR_PUNCTUATION) {
        Range to_end = motion_word(t, down, WORD_END_NEXT, false, 1), to_start = motion_word(t, up, WORD_START_PREV, false, 1);
        if (to_end.anchor == cursor)
            down = to_end;
        if (to_start.anchor == text_next(t, cursor))
            up = to_start;
    }
    for (bool more = true; more;) {
        more = add_next(t, &down, end);
        more = add_previous(t, &up, start) || more;
    }
}
