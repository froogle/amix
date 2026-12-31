// Reads TOML, the format of Helix's themes and settings.
#ifndef TOML_H
#define TOML_H

#include "memory.h"

// Called for each value in the order of the file. The path is the names that
// lead to it with TOML_STEP between them, as names can have dots in them.
// `value` is the text of a string, a number or a boolean. It is NULL for a
// table or list, and what is in that comes next; what is in a list has the
// path of the list.
#define TOML_STEP '\n'
typedef void TomlValue(void *user, const char *path, const char *value, int line);

// Says false, with the line and what is wrong there, when the text is not
// right. What came before that has been given by then.
bool toml_read(const char *text, long len, TomlValue *each, void *user, Buf *problem);

#endif
