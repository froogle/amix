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

bool is_program(const Document *doc);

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

// Once Esc has stopped the reading, everything is CODE_TEXT.
Reader reader_at(Document *doc, long pos);
Part part_at(Reader *reader, long pos);

// From a bracket to its partner, or -1.
long match_in_code(Reader *reader, long pos);
// The bracket that closes the innermost pair round pos.
long closing_bracket_after(Reader *reader, long pos);

// ---- Steps from one piece of code to the next

// The first place from pos up to `end` with something in it, or -1. That may be
// a comment, or a comment is a blank too.
long next_solid(Reader *reader, long pos, long end);
long next_code(Reader *reader, long pos, long end);
// The last code at or before pos, or -1.
long code_before(Reader *reader, long pos);
// Just after the last thing that isn't a blank in from..to.
long trim_end(const Text *t, long from, long to);

typedef struct {
    long from, to;
} Span;

// The comment that pos is in.
Span comment_at(Reader *reader, long pos);

// Whether exactly this word starts at pos.
bool is_word_at(const Text *t, long pos, const char *word);
long word_start(const Text *t, long pos);
long word_end(const Text *t, long pos);
// The style of the character there.
int style_at(Reader *reader, long pos);
bool is_keyword_at(Reader *reader, long pos);

#endif
