// The text beside a picker's list: of a buffer, or the start of a file.
#ifndef PREVIEW_H
#define PREVIEW_H

#include "document.h"

typedef struct {
    Document *doc;    // an open one, or NULL when `path` says which file
    const char *path; // NULL when there is nothing to see
    long line;        // to have in the middle and marked, or -1
} Place;

// Show this one. A file is only read after a short rest, a piece at a time.
void preview_show(Place place);
// Must come before the document it shows may go.
void preview_drop(void);

bool preview_waits_for_rest(void);
void preview_start(void);
bool preview_has_work(void);
// True when it is done and the window looks different.
bool preview_work(void);

// NULL when no text is there to see. The caller says where it goes.
View *preview_view(void);
bool preview_has_mark(void);
// Why there is none, or "".
const char *preview_note(void);

#endif
