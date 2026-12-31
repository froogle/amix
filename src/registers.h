// Registers: named places that hold copied text, one value per selection.
#ifndef REGISTERS_H
#define REGISTERS_H

#include "memory.h"

#define DEFAULT_REGISTER '"'
#define SEARCH_REGISTER '/'
#define COMMAND_REGISTER ':'
#define MACRO_REGISTER '@'
#define SHELL_REGISTER '|'
// Both are what other programs see as the clipboard.
#define CLIPBOARD_REGISTER '+'
#define PRIMARY_CLIPBOARD_REGISTER '*'
#define NO_REGISTER '_' // throws away what is put in it

// These can only be read.
#define NUMBERS_REGISTER '#'  // 1, 2, 3... one for each selection
#define CONTENTS_REGISTER '.' // the text of the selections
#define NAME_REGISTER '%'     // the file's name

typedef struct {
    Buf text;  // every value, one after another
    Buf ends;  // where each value ends, as longs
} Values;

void values_add(Values *values, const char *text, long len);
long values_count(const Values *values);
const char *values_get(const Values *values, long index, long *len);
void values_free(Values *values);

// Takes over the values. False when they are incomplete; it keeps the old ones then.
bool register_set(int name, Values *values);
// Puts this value before those that are there, and forgets the oldest of many.
bool register_push(int name, const char *text, long len);
const Values *register_get(int name);
// What went wrong in the last register_set, register_push or register_get, or NULL.
const char *register_problem(void);
void registers_free(void);

#endif
