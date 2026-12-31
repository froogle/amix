// Looking for a pattern in the whole text or in the selections, a piece at a
// time, so that keys never wait for it.
#ifndef SEARCH_H
#define SEARCH_H

#include "regex.h"
#include "selection.h"

typedef enum {
    FIND_NEXT,
    FIND_PREVIOUS,
    SELECT_MATCHES,
    SPLIT_ON_MATCHES,
    KEEP_MATCHING,
    REMOVE_MATCHING,
} SearchKind;

typedef struct {
    SearchKind kind;
    bool extend; // a match found is added to the selections, not put in place of one
    Regex *regex;
    const Text *text;
    const Selection *from; // the selections as they were
    Selection result;      // with none in it, nothing was found
    bool may_wrap;         // set it after search_begin
    bool wrapped;          // the search went on at the other end of the text
    // How far it is.
    RegexSearch at;
    long range;       // the selection being looked through
    long piece_start; // of what comes before the next split
    long low, line;   // backward: how far up to look, and the line it is on; -1 for all at once
    bool found;
    long found_start, found_end;
} Search;

// `regex`, `text` and `from` must stay as they are until it is done.
void search_begin(Search *s, SearchKind kind, bool extend, Regex *regex, const Text *text, const Selection *from);
// True when it is done. `budget` is about how many characters to look at.
bool search_continue(Search *s, long budget);

#endif
