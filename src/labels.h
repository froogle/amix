// The labels that `gw` puts on words: two letters over the first two of each.
#ifndef LABELS_H
#define LABELS_H

#include "selection.h"

#define LABEL_LETTERS 26

typedef struct {
    Range words[LABEL_LETTERS * LABEL_LETTERS]; // backward for those above the cursor
    long count; // 0 when they aren't shown
} Labels;

extern Labels labels;

// Label the words from `start` to `end`, the nearest to the cursor first.
void labels_find(const Text *t, long cursor, long start, long end);

#endif
