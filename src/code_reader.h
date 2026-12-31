// Reading a program: which characters are code, and which bracket belongs to
// which.
#ifndef CODE_READER_H
#define CODE_READER_H

#include "document.h"

// The two characters that go round something. For most they are the same.
typedef struct {
    int open, close;
} Pair;

// The pair that has this character on either side.
Pair pair_of(int c);

#define BRACKET_KINDS 5
extern const unsigned char brackets[]; // the BRACKET_KINDS pairs, one after another

bool is_opening(int c);
bool is_bracket(int c);

typedef enum { CODE_TEXT, CODE_BRACKET, IN_STRING, IN_COMMENT } Part;

// It keeps the line it is on, as going from one to the next takes work.
typedef struct {
    Document *doc;
    long line_start, line_end;
    long line;
    LineStart start;
    bool only_code; // nothing in it can be a string or a comment
    bool has_styles;
    const unsigned char *styles; // only when they were needed
} Reader;

Reader reader_at(Document *doc, long pos);
Part part_at(Reader *reader, long pos);

// From a bracket to its partner, or -1.
long match_in_code(Reader *reader, long pos);
// The bracket that closes the innermost pair round pos.
long closing_bracket_after(Reader *reader, long pos);

#endif
