// Draws the whole editor as a grid of characters. The platform puts the ones
// that changed on screen.
#ifndef RENDER_H
#define RENDER_H

#include <stdbool.h>

typedef struct {
    unsigned char c;
    unsigned char fg, bg; // places in the theme's list of colours
    unsigned char mods;   // BOLD, ITALIC, UNDERLINED
} Cell;

typedef struct {
    Cell *cells; // row by row
    int width, height;
} Grid;

// What was in it is gone. False when there was no memory; it keeps its old size then.
bool grid_resize(Grid *grid, int width, int height);
void grid_free(Grid *grid);
void render(Grid *grid);

#endif
