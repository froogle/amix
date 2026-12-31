// Parts that the highlighters of different languages share.
#ifndef HIGHLIGHT_WORDS_H
#define HIGHLIGHT_WORDS_H

#include <stdbool.h>

#include "theme.h"

// Which letters can be where.
enum {
    LETTER = 1,
    DIGIT = 2,
    SPACE = 4,
    UPPER = 8,
    HEX = 16,
    ENDS_WORD = 32,     // of a comment
    ENDS_SENTENCE = 64, // so it isn't the end of a link
};
extern const unsigned char char_kinds[256];
#define IS(c, kinds) (char_kinds[(unsigned char)(c)] & (kinds))

// A word that means something to a language, and what it means to the code
// that reads statements.
typedef struct {
    const char *word;
    unsigned char style;
    unsigned char role;
} Word;

typedef struct {
    const Word *words;
    int count;
    unsigned char table[512]; // filled at the first use
    bool is_ready;
} WordList;

const Word *find_word(WordList *list, const char *word, int len);

void paint(unsigned char *styles, int from, int to, int style);
// A comment, with the words such as TODO and the links in it.
void paint_comment(unsigned char *styles, const char *line, int from, int to);
// HELLO_2 is a constant.
bool is_all_capitals(const char *word, int len);

#endif
