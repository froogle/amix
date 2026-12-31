// Tests that press keys and look at the text and selections, written as in
// Helix's own tests: #[one|]# is the primary selection with its cursor at the
// end, #[|one]# has it at the start, and #(two|)# is another selection.
#ifndef TYPING_H
#define TYPING_H

#include "editor.h"
#include "harness.h"

#define check_keys(before, keys, after) check_typing((before), (keys), (after), __FILE__, __LINE__)

void open_marked(const char *marked);
void press(const char *keys);
const char *marked_text(void);
void close_editor(void);
void check_typing(const char *before, const char *keys, const char *after, const char *file, int line);

#endif
