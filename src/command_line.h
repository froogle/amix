// A typed command taken apart: `write "my file"` is write, with one word.
#ifndef COMMAND_LINE_H
#define COMMAND_LINE_H

#include "memory.h"

#define MOST_WORDS 30

typedef struct {
    bool force;                    // there was a ! after its name
    const char *words[MOST_WORDS]; // what came after that, as C strings
    int count;
    Buf text;                      // holds the words
} CommandLine;

// Where the name of the command ends.
long command_name_length(const char *text, long len);

// The word that is being typed at the end of the line, which may be empty.
typedef struct {
    long start; // where it begins in the line, with its quote
    int number; // how many words there are before it
    Buf text;   // without its quotes, and with nothing put in for %{...}
} LastWord;

void last_word_read(LastWord *word, const char *text, long len);

// Take the words after the name. Quotes ' " ` keep blanks in a word, and
// %{buffer_name} and such stand for something. A raw line is one word, quotes
// and all. Says false, with a message, when something is wrong.
bool command_line_read(CommandLine *line, const char *text, long len, bool is_raw);
void command_line_free(CommandLine *line);

#endif
