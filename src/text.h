// The text of one file: a run of bytes and a table of where its lines start.
//
// Both are gap buffers. A line that starts after the gap is held as its
// distance from the end of the text, so typing never has to renumber the
// lines below it.
//
// CR+LF counts as one character: text_next and text_prev step over both bytes.
#ifndef TEXT_H
#define TEXT_H

#include <stdbool.h>

#include "memory.h"

// The highlighter's state at the start of a line is kept with the line. It is
// stale when the lines above have changed since it was worked out.
#define STATE_UNKNOWN 0x7fff
#define MAX_STATES 0x7fff

typedef struct {
    long start;
    unsigned short state : 15;
    unsigned short stale : 1;
} Line;

typedef struct {
    char *bytes;
    long cap, gap, gap_len;
    Line *lines;
    long line_cap, line_gap, line_gap_len;
    long stale_count; // lines whose state is stale...
    long first_stale; // ...and none of them comes before this one
} Text;

bool text_init(Text *t, const char *data, long len);
void text_free(Text *t);

long text_len(const Text *t);
// Always at least 1: a file that ends in a newline has an empty last line.
long text_line_count(const Text *t);
// The byte at pos, or -1 outside the text.
int text_at(const Text *t, long pos);
void text_copy(const Text *t, long pos, long len, char *to);
void text_add_to(Buf *to, const Text *t, long from, long until);
// The bytes from pos up to the gap or the end, without copying.
const char *text_run(const Text *t, long pos, long *len);

// The first byte that is wanted, going from pos up or down to just before `end`,
// or -1. Much quicker than asking for each.
long text_find(const Text *t, long pos, long end, const bool wanted[256]);

long text_next(const Text *t, long pos);
long text_prev(const Text *t, long pos);

bool text_uses_crlf(const Text *t);

long text_line_of(const Text *t, long pos);
long text_line_start(const Text *t, long line);
// Where the line's ending begins: the CR or LF, or the end of the text.
long text_line_end(const Text *t, long line);
// A line of more than LONG_LINE bytes is never wrapped, and its tabs are one
// column wide, so nothing has to walk along it.
#define LONG_LINE 10000
bool text_line_is_long(const Text *t, long line);
// Screen column of pos, counting tabs.
long text_column(const Text *t, long pos, int tab_width);

// STATE_UNKNOWN if it was never worked out.
int text_state(const Text *t, long line);
// It isn't stale any more. If it is another than before, the line below is.
void text_set_state(Text *t, long line, int state);
// The first line whose state is stale, or how many lines there are.
long text_first_stale(Text *t);
// Every state but the first line's is unknown again. That one is always 0.
void text_forget_states(Text *t);
// Each state becomes the one at its place in the list.
void text_renumber_states(Text *t, const unsigned short *numbers);

// Room for a coming change. After it says yes, text_replace can't fail.
bool text_reserve(Text *t, long extra_bytes, long extra_lines);
void text_replace(Text *t, long pos, long old_len, const char *new_text, long new_len);

long count_newlines(const char *data, long len);

#endif
