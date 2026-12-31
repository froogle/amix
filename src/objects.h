// Words and paragraphs, for `mi` and `ma`, and for `[p` and `]p`.
#ifndef OBJECTS_H
#define OBJECTS_H

#include "selection.h"
#include "text.h"

// `around` takes the blanks beside it too. `big` words are split by blanks only.
Range object_word(const Text *t, Range r, bool big, bool around);
Range object_paragraph(const Text *t, Range r, bool around, long count);

// From where the range is to the start of a paragraph.
Range next_paragraph(const Text *t, Range r, long count, bool extend);
Range previous_paragraph(const Text *t, Range r, long count, bool extend);

#endif
