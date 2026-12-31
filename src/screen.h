// Works out the least drawing that turns what the screen shows into what it
// should show, and has the platform do it.
#ifndef SCREEN_H
#define SCREEN_H

#include "render.h"

typedef struct {
    int x, y, width, height;
} Area;

typedef struct {
    // Move what is in the area up by this many rows, or down if negative.
    void (*scroll)(Area area, int rows);
    // Characters that share the colours and lettering of `style`.
    void (*text)(int x, int y, const char *text, int len, Cell style);
    // The background alone.
    void (*blank)(int x, int y, int len, Cell style);
} Painter;

// `shown` becomes the same as `next`, which must be the same size. A cell of
// `shown` that is all zero is not known, and is always drawn.
void screen_update(Grid *shown, const Grid *next, const Painter *painter);

#endif
