// Finds a pen for each colour of the theme among the ones the screen has. A
// Workbench may have only four, so different colours can end up the same;
// what must be told apart still is.
#ifndef PENS_H
#define PENS_H

#include "theme.h"

// `screen` holds the colour of each of the screen's pens, as 0xRRGGBB.
// pens[i] becomes the pen for theme.colors[i].
void choose_pens(const long *screen, int count, unsigned char pens[MAX_COLORS]);
// The pen for text of colour `fg` on `bg`: never the same as the background's.
int text_pen(const unsigned char pens[MAX_COLORS], int fg, int bg);

#endif
