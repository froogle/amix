#include "highlight.h"

#include <string.h>

#include "document.h"

// An empty line takes time too.
#define COST_OF_A_LINE 20

// ---- The different states

void states_free(LineStates *states)
{
    mem_free(states->states);
    mem_free(states->table);
    memset(states, 0, sizeof *states);
}

static unsigned long hash_of(const LineState *state)
{
    const unsigned char *bytes = (const unsigned char *)state;
    unsigned long hash = 0;
    for (unsigned i = 0; i < sizeof *state; i++)
        hash = (hash << 5) + hash + bytes[i];
    return hash ^ hash >> 15;
}

// Where in the table this state is, or the empty place where it belongs.
static unsigned short *place_of(const LineStates *states, const LineState *state)
{
    long at = hash_of(state) & (states->table_size - 1);
    while (states->table[at] && memcmp(&states->states[states->table[at]], state, sizeof *state) != 0)
        at = (at + 1) & (states->table_size - 1);
    return &states->table[at];
}

static void fill_table(LineStates *states)
{
    memset(states->table, 0, states->table_size * sizeof *states->table);
    for (long i = 1; i < states->count; i++)
        *place_of(states, &states->states[i]) = i;
}

static bool grow(LineStates *states)
{
    long cap = states->cap ? states->cap * 2 : 64;
    LineState *bigger = mem_resize(states->states, cap * sizeof *bigger);
    if (!bigger)
        return false;
    states->states = bigger;
    unsigned short *table = mem_get(cap * 2 * sizeof *table);
    if (!table)
        return false;
    mem_free(states->table);
    states->table = table;
    states->table_size = cap * 2;
    states->cap = cap;
    fill_table(states);
    return true;
}

// Forgets the states that no line has any more, as typing leaves many behind.
// The others get new numbers. This takes no memory, so it helps when there is
// none left.
static void drop_unused(Document *doc)
{
    LineStates *states = &doc->states;
    unsigned short *numbers = states->table; // it is filled again below
    memset(numbers, 0, states->table_size * sizeof *numbers);
    for (long line = 1; line < text_line_count(&doc->text); line++)
        if (text_state(&doc->text, line) != STATE_UNKNOWN)
            numbers[text_state(&doc->text, line)] = 1;
    int kept = 1;
    for (long i = 1; i < states->count; i++)
        if (numbers[i]) {
            states->states[kept] = states->states[i];
            numbers[i] = kept++;
        }
    numbers[0] = 0;
    text_renumber_states(&doc->text, numbers);
    states->count = kept;
    fill_table(states);
}

static bool make_room(Document *doc)
{
    LineStates *states = &doc->states;
    if (states->count > 0)
        drop_unused(doc);
    bool is_nearly_full = states->count >= states->cap / 2 && states->cap <= MAX_STATES;
    if (is_nearly_full)
        grow(states);
    return states->count < states->cap && states->count < MAX_STATES;
}

// Its number, or -1 when there is no room for another.
static int number_of(Document *doc, const LineState *state)
{
    LineStates *states = &doc->states;
    static const LineState start;
    if (memcmp(state, &start, sizeof start) == 0)
        return 0;
    if ((states->count == states->cap || states->count == MAX_STATES) && !make_room(doc))
        return -1;
    if (states->count == 0)
        states->states[states->count++] = start;
    unsigned short *place = place_of(states, state);
    if (*place == 0) {
        states->states[states->count] = *state;
        *place = states->count++;
    }
    return *place;
}

static const LineState *state_numbered(const LineStates *states, int number)
{
    static const LineState start;
    return number == 0 ? &start : &states->states[number];
}

// Four bytes at a time is quicker on a 68000. What these two get must start on
// a whole word, and what is after its end up to the next one counts too.
typedef unsigned int __attribute__((may_alias)) FourBytes;

static bool is_same(const void *a, const void *b, int len)
{
    const FourBytes *x = a, *y = b;
    for (int left = len; left > 0; left -= sizeof(FourBytes))
        if (*x++ != *y++)
            return false;
    return true;
}

// ---- Lines

void highlight_restart(Document *doc)
{
    states_free(&doc->states);
    text_forget_states(&doc->text);
}

static bool has_colours(const Document *doc)
{
    return doc->language->highlight && !doc->states.failed;
}

static unsigned char styles[MOST_OF_A_LINE];

// ---- Lines seen lately
//
// Most of a window stays as it is from one drawing to the next, and working
// out a line's colours takes much longer than comparing its text.

#define MOST_KEPT 128 // a power of two
#define PLACES 4 // where each line may be, so that a few alike don't push each other out
#define LONGEST_KEPT 120

typedef struct {
    HighlightLine *highlight; // of its language; NULL when nothing is kept here
    unsigned long last_used;
    LineState before;
    int len;
    char __attribute__((aligned(4))) text[LONGEST_KEPT];
    unsigned char styles[LONGEST_KEPT];
} KeptLine;

static KeptLine kept_lines[MOST_KEPT];

// The first of the PLACES next to each other where this line may be kept.
static KeptLine *places_for(const char *text, int len)
{
    const FourBytes *from = (const FourBytes *)text;
    unsigned int hash = 0;
    for (int left = len; left > 0; left -= sizeof *from)
        hash = (hash << 5) + hash + *from++;
    unsigned short mixed = (hash ^ hash >> 16) * 40503u;
    return &kept_lines[(mixed >> 8) & (MOST_KEPT - PLACES)];
}

static char __attribute__((aligned(4))) text[MOST_OF_A_LINE + 4];

// Puts the line in `text`, and gives how much of it.
static int copy_line(const Document *doc, long line)
{
    long start = text_line_start(&doc->text, line), len = text_line_end(&doc->text, line) - start;
    if (len > MOST_OF_A_LINE)
        len = MOST_OF_A_LINE;
    text_copy(&doc->text, start, len, text);
    memset(text + len, 0, 4); // for is_same
    return len;
}

static const LineState *state_before(const Document *doc, long line)
{
    return state_numbered(&doc->states, text_state(&doc->text, line));
}

bool highlight_is_done(Document *doc)
{
    return !has_colours(doc) || text_first_stale(&doc->text) == text_line_count(&doc->text);
}

void highlight_work(Document *doc, long bytes)
{
    Text *t = &doc->text;
    while (bytes > 0 && !highlight_is_done(doc)) {
        long line = text_first_stale(t);
        LineState state = *state_before(doc, line - 1);
        int len = copy_line(doc, line - 1);
        doc->language->highlight(&state, text, len, styles);
        int number = number_of(doc, &state);
        if (number < 0) {
            states_free(&doc->states);
            doc->states.failed = true;
            return;
        }
        text_set_state(t, line, number);
        bytes -= COST_OF_A_LINE + len;
    }
}

static bool was_stopped;

bool highlight_was_stopped(void)
{
    return was_stopped;
}

void highlight_go_on(void)
{
    was_stopped = false;
}

void highlight_reach(Document *doc, long line)
{
    // An Esc typed ahead of a search that is quick doesn't stop it.
    while (!was_stopped && !highlight_is_done(doc) && text_first_stale(&doc->text) <= line) {
        was_stopped = platform_escape_is_waiting();
        if (!was_stopped)
            highlight_work(doc, 1);
    }
}

bool highlight_line_start(Document *doc, long line, LineStart *start)
{
    if (!has_colours(doc) || text_state(&doc->text, line) == STATE_UNKNOWN)
        return false;
    const LineState *state = state_before(doc, line);
    if (doc->language->highlight == highlight_python)
        *start = python_line_start(&state->python);
    else if (doc->language->highlight == highlight_m68k)
        *start = m68k_line_start(&state->m68k);
    else
        *start = c_line_start(&state->c);
    return true;
}

const unsigned char *highlight_line(Document *doc, long line)
{
    if (!has_colours(doc) || text_state(&doc->text, line) == STATE_UNKNOWN)
        return NULL;
    long whole = text_line_end(&doc->text, line) - text_line_start(&doc->text, line);
    if (whole > MOST_OF_A_LINE)
        return NULL;
    const LineState *before = state_before(doc, line);
    LineState state = *before;
    int len = copy_line(doc, line);
    HighlightLine *highlight = doc->language->highlight;
    if (len > LONGEST_KEPT) {
        highlight(&state, text, len, styles);
        return styles;
    }
    static unsigned long uses;
    KeptLine *places = places_for(text, len), *kept = NULL;
    for (int i = 0; i < PLACES && !kept; i++) {
        KeptLine *place = &places[i];
        if (place->highlight == highlight && place->len == len && is_same(place->text, text, len) && is_same(&place->before, before, sizeof state))
            kept = place;
    }
    if (!kept) {
        kept = places;
        for (int i = 1; i < PLACES; i++)
            if (places[i].last_used < kept->last_used)
                kept = &places[i];
        kept->highlight = highlight;
        kept->before = *before;
        kept->len = len;
        memcpy(kept->text, text, (len + 3) & ~3);
        highlight(&state, text, len, kept->styles);
    }
    kept->last_used = ++uses;
    return kept->styles;
}

BracketUse highlight_bracket_use(Document *doc, long pos)
{
    long line = text_line_of(&doc->text, pos), at = pos - text_line_start(&doc->text, line);
    if (!has_colours(doc) || text_state(&doc->text, line) == STATE_UNKNOWN || at >= MOST_OF_A_LINE)
        return OTHER_USE;
    int len = copy_line(doc, line);
    return c_bracket_use(state_before(doc, line), text, len, doc->language->highlight == highlight_cpp, at);
}
