// The line at the bottom where a pattern or a command is typed.
#ifndef PROMPT_H
#define PROMPT_H

#include <stdbool.h>

#include "memory.h"

typedef struct {
    bool is_open;
    const char *label;
    int history;       // the register that keeps what was entered
    int history_at;    // which of those is shown; -1 when none is
    Buf line;
    long cursor;
    void (*changed)(void);            // the line is another now
    void (*closed)(bool entered);     // it is gone; `line` is still there
} Prompt;

extern Prompt prompt;

void prompt_open(const char *label, int history, void (*changed)(void), void (*closed)(bool entered));
void prompt_key(int key);
// For when Enter closed it: what was typed, or else the last thing that was
// before. It becomes the newest in the history. False when there is nothing.
bool prompt_take_entered(Buf *line);
// Put this in the line without saying that it changed.
void prompt_show_line(const Buf *line);
// As Esc does. Nothing happens when it isn't open.
void prompt_cancel(void);
// True when Alt with this letter is one of its keys.
bool prompt_takes_alt(int letter);

#endif
