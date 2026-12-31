// What the editor knows about each language, apart from its colours.
#ifndef LANGUAGE_H
#define LANGUAGE_H

#include <stdbool.h>

#include "line_state.h"

typedef struct {
    const char *name;
    const char *endings;            // of the names of its files, with spaces between
    const char *comment;            // toggled by C-c; NULL when there is none
    const char *more_comments[3];   // others a new line carries on; one that starts with another comes first
    int tab_width;                  // columns between tab stops
    int indent_width;               // spaces in one indent; 0 for a tab
    const char *indent_after;       // a line ending in one of these indents the next one
    HighlightLine *highlight;       // NULL when it has no colours
    bool has_no_blocks;             // of comment, as /* these */
} Language;

// Known by the file's name, or else plain text.
const Language *language_for(const char *path);

// NULL when there is none with this name.
const Language *language_named(const char *name);

// All of them. NULL after the last.
const Language *language_at(int number);

extern const Language language_text, language_c, language_cpp, language_python, language_m68k;

#endif
