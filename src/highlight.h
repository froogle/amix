// Colours for a program's text, worked out line by line.
//
// How a line looks depends on what is still open from the lines above it: a
// comment, a string, brackets. That is its state. Each different one is kept
// once, and every line has the number of its own. After an edit, lines are
// worked out again only until one comes out as it was before.
#ifndef HIGHLIGHT_H
#define HIGHLIGHT_H

#include "line_state.h"
#include "memory.h"

typedef struct {
    LineState *states;
    long count, cap;
    unsigned short *table; // finds the number of a state; 0 is an empty place
    long table_size;       // a power of two
    bool failed;           // no memory for more, so no more colours
} LineStates;

void states_free(LineStates *states);

struct Document;

// Forget all that is known, as the language is another one.
void highlight_restart(struct Document *doc);
bool highlight_is_done(struct Document *doc);
// Work on lines that aren't done yet, until about this many bytes are.
void highlight_work(struct Document *doc, long bytes);
// Work on lines until this one is done, however long that takes. But Esc stops
// it: then it does nothing more until highlight_go_on.
void highlight_reach(struct Document *doc, long line);
bool highlight_was_stopped(void);
void highlight_go_on(void);
// False when it isn't known, as when there are no colours.
bool highlight_line_start(struct Document *doc, long line, LineStart *start);
// The style of each byte of a line, or NULL when it is plain. They stay good
// until the next call.
const unsigned char *highlight_line(struct Document *doc, long line);
// What the opening bracket of C or C++ at pos is for. Its line must be done.
BracketUse highlight_bracket_use(struct Document *doc, long pos);

#endif
