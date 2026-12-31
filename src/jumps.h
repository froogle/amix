// The places a split was at before each long move, to go back to and forth.
#ifndef JUMPS_H
#define JUMPS_H

#include "document.h"

#define MAX_JUMPS 30

typedef struct {
    Jump *places[MAX_JUMPS]; // oldest first
    int count;
    int at; // the one we went back to, or `count` when we didn't
} JumpList;

// Remember the selection of the view that has the keyboard, or this one of its
// document. Any places after the one we went back to are forgotten.
void save_jump(void);
void save_jump_from(const Selection *selection);

// The place that many steps back or forth, which is where we are from now on.
// NULL when there are not so many.
const Jump *jump_before(long steps);
const Jump *jump_after(long steps);

// False when there was no memory; `to` is empty then.
bool jumps_copy(JumpList *to, const JumpList *from);
void jumps_clear(JumpList *list);
void jumps_forget(JumpList *list, const Document *doc);

#endif
