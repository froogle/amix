// Finding the other half of brackets and quotes.
#ifndef BRACKETS_H
#define BRACKETS_H

#include "code_reader.h"
#include "document.h"

// In C and Python, where the ] is of the index that follows the name at pos, as
// that of a.b[1] from any of a.b, or -1.
long end_of_index_after(Document *doc, long pos);

// Where the other bracket or quote is, or -1. In a program, brackets in strings
// and comments don't count, and with `from_inside` a place between two of them
// leads to the closing one.
long matching_bracket(Document *doc, long pos, bool from_inside);

typedef enum { PAIR_FOUND, PAIR_NOT_FOUND, PAIR_AT_END_OF_TEXT, PAIR_IS_UNCLEAR } PairResult;

// The nth pair of this character round the range, counting outwards.
PairResult find_pair(const Text *t, int c, Range r, long nth, long *open, long *close);
// The same, whichever brackets they are.
PairResult find_closest_pair(Document *doc, Range r, long nth, long *open, long *close);

#endif
