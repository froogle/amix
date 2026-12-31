// The box with what a shell command said. It stays until Esc, while other keys
// go on working.
#ifndef OUTPUT_H
#define OUTPUT_H

#include "memory.h"

typedef struct {
    Buf text;    // without tabs
    long count;  // of lines
    long first;  // the highest one shown...
    long at;     // ...and where it starts in the text
    int width;   // of the longest line
} Output;

extern Output output;

bool output_is_open(void);
// Nothing opens when there is no text.
void output_show(const char *text, long len);
void output_close(void);
// Down, or up when below 0, but no further than the last line.
void output_scroll(long lines);

#endif
