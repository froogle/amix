// Finds a pen for each colour of the theme among the ones the screen has. A
// Workbench may have only four, so different colours can end up the same;
// what must be told apart still is.
#ifndef PENS_H
#define PENS_H

#include "theme.h"

typedef struct {
    unsigned char pen[MAX_COLORS]; // for each of theme.colors
    long looks[MAX_COLORS];        // the colour that pen really has
} Pens;

// `screen` holds the colour of each of the screen's pens, as 0xRRGGBB.
void choose_pens(const long *screen, int count, Pens *pens);
// The pen for text of colour `fg` on `bg`. Another one than usual when the
// two pens are too much alike to read.
int text_pen(const Pens *pens, int fg, int bg);

#endif
