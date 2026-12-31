// The box that says which keys can follow the one that was typed.
#ifndef HINTS_H
#define HINTS_H

#include <stdbool.h>

typedef struct {
    const char *keys, *help;
} Hint;

typedef struct HintList {
    const char *title;
    const Hint *hints;
    int count;
} HintList;

#define MAX_HINTS 32

typedef struct {
    const char *title;
    struct {
        char keys[24];
        const char *help;
    } rows[MAX_HINTS];
    int count;
} Hints;

// Whether a key is being waited for of which something is known.
bool hints_exist(void);
void hints_make(Hints *hints);

#endif
