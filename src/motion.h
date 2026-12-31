// Where movements lead. Nothing here changes text or knows about keys.
#ifndef MOTION_H
#define MOTION_H

#include "selection.h"
#include "text.h"

typedef enum { CHAR_END, CHAR_LINE_END, CHAR_BLANK, CHAR_WORD, CHAR_PUNCTUATION } CharKind;

CharKind char_kind(int c);
bool is_blank_char(int c); // space, tab, other blanks; not line endings
// Letters of Latin-1. Anything else stays as it is.
int lower_case(int c);
int upper_case(int c);
int other_case(int c);

typedef enum { WORD_START_NEXT, WORD_END_NEXT, WORD_START_PREV, WORD_END_PREV } WordTarget;

// `big` words are split by blanks only.
Range motion_word(const Text *t, Range r, WordTarget target, bool big, long count);

typedef struct {
    int wanted;
    bool forward;
    bool onto; // land on it (f), not just before it (t)
} FindChar;

// Where the cursor goes, or -1 when there aren't `count` of them.
long motion_find(const Text *t, long cursor, FindChar find, long count);

// First and last line the range touches.
void range_lines(const Text *t, Range r, long *first, long *last);
long first_nonblank(const Text *t, long line);
bool line_is_blank(const Text *t, long line); // nothing on it, or only blanks
// The last line with text on it, ignoring the empty one after a final newline.
long last_real_line(const Text *t);

#endif
