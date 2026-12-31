// The window split into parts, each showing a document.
//
// Splits form a tree: one either shows a view or holds others, laid out side
// by side or one above the other. It keeps a view for every document it has
// shown, so going back to one finds the cursor where it was.
#ifndef SPLITS_H
#define SPLITS_H

#include "document.h"
#include "jumps.h"

typedef struct Split {
    View *view;                // what it shows; NULL when it holds other splits
    bool side_by_side;         // how the ones it holds are laid out
    struct Split *parent, *first, *next;
    int x, y, width, height;   // a view's status line is the last row of these
    Document *last_doc;        // shown before this one, for goto-last-accessed-file
    Document *modified_docs[2]; // the two changed last here, newest first
    JumpList jumps;
} Split;

typedef enum { TO_LEFT, TO_RIGHT, TO_ABOVE, TO_BELOW } Direction;

// Say false when there was no memory.
bool splits_init(Document *doc, int width, int height);
void splits_free(void);
void splits_resize(int width, int height);

// Show the document in the split that has the keyboard, and remember the place
// it was at.
bool show_document(Document *doc);
// Go to a place that was remembered.
bool show_jump(const Jump *jump);
// Split that one in two. Both show the same place, and the new one gets the keyboard.
bool split_window(bool side_by_side);
void close_split(Split *split);
void focus_split(Split *split);
void swap_splits(Split *a, Split *b);
// Turn side by side into one above the other, or back.
void transpose_splits(Split *holder);

// Every split that shows a view, in reading order, NULL after the last.
Split *first_split(void);
Split *next_split(Split *split);
// The one next to the focused split on that side, or NULL.
Split *split_toward(Direction direction);

#endif
