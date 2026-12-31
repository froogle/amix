// Tests that press keys and look at the text and selections, written as in
// Helix's own tests: #[one|]# is the primary selection with its cursor at the
// end, #[|one]# has it at the start, and #(two|)# is another selection.
#ifndef TYPING_H
#define TYPING_H

#include "editor.h"
#include "harness.h"

#define check_keys(before, keys, after) check_typing((before), (keys), (after), __FILE__, __LINE__)

// The same in a program.
#define check_c(before, keys, after) check_typing_in(&language_c, (before), (keys), (after), __FILE__, __LINE__)
#define check_cpp(before, keys, after) check_typing_in(&language_cpp, (before), (keys), (after), __FILE__, __LINE__)
#define check_m68k(before, keys, after) check_typing_in(&language_m68k, (before), (keys), (after), __FILE__, __LINE__)
#define check_python(before, keys, after) check_typing_in(&language_python, (before), (keys), (after), __FILE__, __LINE__)

void open_marked(const char *marked);
void press(const char *keys);
const char *marked_text(void);
void close_editor(void);
int count_buffers(void);
void check_typing(const char *before, const char *keys, const char *after, const char *file, int line);
void check_typing_in(const Language *language, const char *before, const char *keys, const char *after, const char *file, int line);

// A file with this text, and the text of one ("(none)" when it isn't there).
void put_text(const char *path, const char *text);
const char *file_text(const char *path);

#endif
