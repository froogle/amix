// Draws the whole editor as a grid of characters. The platform puts the ones
// that changed on screen.
#ifndef RENDER_H
#define RENDER_H

#include <stdbool.h>

// Aligned so that the 68000 moves a whole one at a time, not four bytes.
typedef struct __attribute__((aligned(4))) {
    unsigned char c;
    unsigned char fg, bg; // places in the theme's list of colours
    unsigned char mods;   // BOLD, ITALIC, UNDERLINED
} Cell;

// The same four bytes, for copying and comparing in one go.
typedef unsigned int __attribute__((may_alias)) WholeCell;

typedef struct {
    Cell *cells; // row by row
    int width, height;
    long room;   // how many cells it has memory for
} Grid;

// What was in it is gone. False when there was no memory; it keeps its old size
// then. Making it smaller always works.
bool grid_resize(Grid *grid, int width, int height);
void grid_free(Grid *grid);
void render(Grid *grid);

#endif
