// What Tab offers for a typed command: names of commands, files, settings...
// Looking for them waits for a short rest or for Tab, as a disk can be slow.
#ifndef COMPLETION_H
#define COMPLETION_H

#include "typed.h"

// The line at the bottom is another now, so what was found no longer counts.
void completion_restart(void);
// Nothing is offered until the next restart.
void completion_stop(void);

// Whether nobody has looked yet.
bool completion_is_wanted(void);
// Look. A folder is read piece by piece, while completion_has_work. This and
// completion_work say true once all is found.
bool completion_start(void);
bool completion_has_work(void);
bool completion_work(void);

// Put the next one in the line, or the one before.
void completion_step(int step);
// For Enter: when a folder was chosen, offer what is in it and say true.
bool completion_enters_folder(void);

typedef struct {
    int count;
    int chosen;                  // -1 when none is
    const TypedCommand *command; // the one in the line; NULL when it isn't one
    bool force;                  // with a !
} Completion;

// False when there is nothing to show.
bool completion_shown(Completion *shown);
const char *completion_name(int number);

#endif
