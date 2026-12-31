// Regular expressions, written as in Helix, over the bytes of a text.
//
// Every way a pattern can match is followed at the same time, so no pattern
// can take more than its size times the length of the text. Of several matches
// at one place it takes the one that Helix would: `a|ab` finds `a`.
#ifndef REGEX_H
#define REGEX_H

#include "text.h"

// A pattern can't be bigger than this many steps.
#define MAX_REGEX_SIZE 4000

typedef struct Regex Regex;

// NULL when the pattern is wrong or there is no memory; `problem` says what.
// `^` and `$` are the ends of every line.
Regex *regex_new(const char *pattern, long len, bool ignore_case, const char **problem);
void regex_free(Regex *regex);
// False when no match can have a line break inside it.
bool regex_crosses_lines(const Regex *regex);

typedef enum { SEARCH_GOING_ON, SEARCH_FOUND, SEARCH_ENDED } SearchState;

typedef struct {
    Regex *regex; // can do one search at a time
    const Text *text;
    long to;
    long pos;      // how far it got
    bool begun;    // it is on its way to the next match
    bool matched;  // start..end is a match, but a better one may be coming
    long start, end;
    long last_end; // of the match before, or -1
} RegexSearch;

// Looks for matches between these two places. What is around them still counts
// for `^`, `$` and `\b`.
void regex_search_init(RegexSearch *s, Regex *regex, const Text *text, long from, long to);
// Finds the next one, as start..end. It never overlaps the one before. It
// stops halfway when the budget is used up; call it again to go on.
SearchState regex_search_next(RegexSearch *s, long *budget);

#endif
