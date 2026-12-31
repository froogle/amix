// Selections: one or more ranges of text. As in Helix, a range runs from its
// anchor to its head, both are gaps between characters, and the cursor is the
// last character on the head's side.
#ifndef SELECTION_H
#define SELECTION_H

#include <stdbool.h>

#include "text.h"

#define MAX_RANGES 10000
#define NO_COLUMN (-1)

typedef struct {
    long anchor, head;
    long column; // column that up and down aim for, or NO_COLUMN
} Range;

typedef struct {
    Range *ranges;
    long count, cap;
    long primary;
    bool failed; // out of memory, or more than MAX_RANGES
} Selection;

long range_from(Range r);
long range_to(Range r);
bool range_is_forward(Range r);
// The start of the character under the cursor.
long range_cursor(const Text *t, Range r);
Range range_make(long anchor, long head);
// The same span as from..to, facing the same way as `like`.
Range range_facing(long from, long to, Range like);
// One range over both. Backward only if both were.
Range range_merge(Range a, Range b);
// Move the cursor onto the character at pos. When extending, the anchor stays.
Range range_put_cursor(const Text *t, Range r, long pos, bool extend);

void selection_add(Selection *s, Range r);
bool selection_is_same(const Selection *a, const Selection *b);
bool selection_copy(Selection *to, const Selection *from);
void selection_free(Selection *s);
// Make every range at least one character wide, sorted and apart.
void selection_tidy(Selection *s, const Text *t);
Range selection_primary(const Selection *s);

#endif
