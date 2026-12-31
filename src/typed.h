// The commands that are typed after a colon.
#ifndef TYPED_H
#define TYPED_H

#include "command_line.h"

// What Tab offers for the words of a command.
typedef enum { WORDS_NONE, WORDS_FILES, WORDS_FOLDERS, WORDS_BUFFERS, WORDS_THEMES, WORDS_LANGUAGES, WORDS_SETTINGS } WordKind;

typedef struct {
    const char *name;
    const char *aliases;    // with spaces between; NULL when there are none
    void (*run)(const CommandLine *line);
    int least, most;        // words after it; most is -1 when there is no end to them
    const char *help;
    const char *force_help; // with a ! after its name; NULL when that can't be
    bool is_raw;            // the rest of the line is one word
    WordKind words;
} TypedCommand;

// One of the lists in typed_files.c, typed_text.c and commands_shell.c. Its last has no name.
extern const TypedCommand file_commands[], text_commands[], shell_commands[];
// Those lists, and then NULL.
extern const TypedCommand *const command_lists[];

// By its name or one of its aliases, with a ! after it if it can have one.
// NULL when there is none.
const TypedCommand *find_typed_command(const char *name, long len);
bool has_alias(const TypedCommand *command, const char *name, long len);

#endif
