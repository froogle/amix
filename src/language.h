// What the editor knows about each language, apart from its colours.
#ifndef LANGUAGE_H
#define LANGUAGE_H

#include <stdbool.h>

typedef struct {
    const char *name;
    const char *comment;            // toggled by C-c; NULL when there is none
    const char *more_comments[3];   // longer ones a new line carries on, longest first
    const char *indent_after;       // a line ending in one of these indents the next one
} Language;

extern const Language language_text, language_c, language_cpp, language_python;

#endif
