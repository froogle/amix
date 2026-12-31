// The editor's window on the Workbench screen.
#ifndef WINDOW_H
#define WINDOW_H

#include <intuition/intuition.h>
#include <stdbool.h>

// Says false, with nothing left open, when there is no room or memory.
bool window_open(void);
void window_close(void);

// Its size in characters.
int window_columns(void);
int window_rows(void);

// Find pens for the colours of the theme. Needed whenever that changes.
void window_use_theme(void);
// Fit the grid to the window after its size changed.
void window_resized(void);
void window_draw(void);

struct Window *window_get(void);
// Get a message ten times a second, or no longer.
void window_want_ticks(bool wanted);
// Which character is at this place. May be outside the window.
void window_cell_at(int mouse_x, int mouse_y, int *x, int *y);

#endif
