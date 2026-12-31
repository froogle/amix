// The commands that are typed after a colon.
#ifndef TYPED_H
#define TYPED_H

#include "command_line.h"

typedef struct {
    const char *name;
    const char *aliases;    // with spaces between; NULL when there are none
    void (*run)(const CommandLine *line);
    int least, most;        // words after it; most is -1 when there is no end to them
    const char *help;
    const char *force_help; // with a ! after its name; NULL when that can't be
    bool is_raw;            // the rest of the line is one word
} TypedCommand;

// One of the lists in typed_files.c and typed_text.c. Its last has no name.
extern const TypedCommand file_commands[], text_commands[];

#endif
