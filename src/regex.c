#include "regex.h"

#include <string.h>

#include "memory.h"
#include "motion.h"

// A pattern becomes a list of steps. Places to go on are relative, so a piece
// of the list can be copied or moved.
typedef enum { STEP_CHAR, STEP_SET, STEP_EITHER, STEP_JUMP, STEP_CHECK, STEP_MATCH } StepKind;

typedef enum {
    LINE_START,
    LINE_END,
    TEXT_START,
    TEXT_END,
    WORD_EDGE,
    NOT_WORD_EDGE,
    WORD_START,
    WORD_END,
} Check;

typedef struct {
    unsigned char kind;
    unsigned char a, b; // STEP_CHAR: the two that fit. STEP_CHECK: a Check
    short to;           // STEP_EITHER: tried first. STEP_JUMP: where. STEP_SET: which
    short or_to;        // STEP_EITHER: tried next
} Step;

typedef struct {
    unsigned char bits[32];
} Set;

// The places in the pattern that have been reached at one place in the text,
// best first, and where in the text each of them began.
typedef struct {
    unsigned short *step;
    long *start;
    int count;
    unsigned long *seen; // the round in which a step was last put in
    unsigned long round;
} Ways;

struct Regex {
    Step *steps;
    int count, cap;
    Set *sets;
    int set_count;
    bool is_plain; // characters one after another and nothing else
    bool can_skip; // a match can only start with one of...
    bool starts[256];
    Ways ways[2];
    Ways *now, *next; // those two, changing places at every character
    unsigned short *to_visit;
};

// ---- Sets of characters

static inline bool set_has(const Set *set, int c)
{
    static const unsigned char masks[8] = {1, 2, 4, 8, 16, 32, 64, 128};
    return set->bits[c >> 3] & masks[c & 7];
}

static void set_add(Set *set, int c)
{
    set->bits[c >> 3] |= 1 << (c & 7);
}

static void set_add_range(Set *set, int from, int to)
{
    for (int c = from; c <= to; c++)
        set_add(set, c);
}

static void set_invert(Set *set)
{
    for (int i = 0; i < 32; i++)
        set->bits[i] ^= 0xff;
}

static int other_case(int c)
{
    bool upper = (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7);
    bool lower = (c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7);
    return upper ? c + 32 : lower ? c - 32 : c;
}

static bool is_word(int c)
{
    return char_kind(c) == CHAR_WORD;
}

// The set that \d, \w or \s stands for, or \D, \W or \S.
static bool set_add_named(Set *set, int letter)
{
    Set named = {{0}};
    switch (letter) {
    case 'd':
    case 'D':
        set_add_range(&named, '0', '9');
        break;
    case 'w':
    case 'W':
        for (int c = 0; c < 256; c++)
            if (is_word(c))
                set_add(&named, c);
        break;
    case 's':
    case 'S':
        set_add_range(&named, '\t', '\r');
        set_add(&named, ' ');
        set_add(&named, 0x85);
        set_add(&named, 0xa0);
        break;
    default:
        return false;
    }
    if (letter < 'a')
        set_invert(&named);
    for (int i = 0; i < 32; i++)
        set->bits[i] |= named.bits[i];
    return true;
}

// ---- Reading a pattern

#define MOST_NESTED 40
#define ENDLESS (-1)

typedef struct {
    Regex *regex;
    const char *at, *end;
    const char *problem;
    int depth;
    // These can change inside the pattern, as with (?i).
    bool ignore_case, dot_takes_all, whole_text, lazy;
} Parser;

static void fail(Parser *p, const char *problem)
{
    if (!p->problem)
        p->problem = problem;
}

static int peek(const Parser *p)
{
    return p->at < p->end ? (unsigned char)*p->at : -1;
}

static bool take(Parser *p, const char *text)
{
    long len = strlen(text);
    if (p->end - p->at < len || memcmp(p->at, text, len) != 0)
        return false;
    p->at += len;
    return true;
}

static bool make_room(Parser *p, int extra)
{
    Regex *r = p->regex;
    // Twice, as repeating a piece makes the copies before the first one goes.
    if (r->count + extra > 2 * MAX_REGEX_SIZE) {
        fail(p, "it is too big");
        return false;
    }
    if (r->count + extra <= r->cap)
        return true;
    int cap = (r->count + extra) * 2;
    Step *steps = mem_resize(r->steps, cap * sizeof *steps);
    if (!steps) {
        fail(p, "out of memory");
        return false;
    }
    r->steps = steps;
    r->cap = cap;
    return true;
}

static void add_step(Parser *p, Step step)
{
    if (make_room(p, 1))
        p->regex->steps[p->regex->count++] = step;
}

static void add_char(Parser *p, int c)
{
    add_step(p, (Step){STEP_CHAR, c, p->ignore_case ? other_case(c) : c, 0, 0});
}

static void add_check(Parser *p, Check check)
{
    add_step(p, (Step){STEP_CHECK, check, 0, 0, 0});
}

static void add_set(Parser *p, const Set *set)
{
    Regex *r = p->regex;
    Set *sets = mem_resize(r->sets, (r->set_count + 1) * sizeof *sets);
    if (!sets) {
        fail(p, "out of memory");
        return;
    }
    r->sets = sets;
    sets[r->set_count] = *set;
    add_step(p, (Step){STEP_SET, 0, 0, r->set_count++, 0});
}

static int hex_digit(int c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

// After \x, \u or \U: this many digits, or any number between { and }.
static int read_hex(Parser *p, int digits)
{
    bool in_braces = take(p, "{");
    int value = 0, read = 0;
    for (int digit; (digit = hex_digit(peek(p))) >= 0 && (in_braces || read < digits); p->at++, read++)
        value = value > 255 ? value : value * 16 + digit;
    if (read == 0 || (in_braces ? !take(p, "}") : read < digits))
        fail(p, "a character's number is wrong");
    else if (value > 255)
        fail(p, "there is no such character on the Amiga");
    return value;
}

// The character that `letter` after a backslash stands for.
static int read_escaped_char(Parser *p, int letter)
{
    static const char letters[] = "ntrfva0", chars[] = "\n\t\r\f\v\a";
    const char *known = letter > 0 ? strchr(letters, letter) : NULL;
    if (known)
        return chars[known - letters];
    if (letter == 'x' || letter == 'u' || letter == 'U')
        return read_hex(p, letter == 'x' ? 2 : letter == 'u' ? 4 : 8);
    if (letter < 0)
        fail(p, "nothing follows the \\");
    else if (is_word(letter) && letter != '_')
        fail(p, "amix doesn't know what a letter after \\ means");
    return letter;
}

static int read_check(int letter)
{
    static const char letters[] = "bBAz<>";
    static const Check checks[] = {WORD_EDGE, NOT_WORD_EDGE, TEXT_START, TEXT_END, WORD_START, WORD_END};
    const char *known = letter > 0 ? strchr(letters, letter) : NULL;
    return known ? (int)checks[known - letters] : -1;
}

static void read_escape(Parser *p)
{
    int letter = peek(p);
    if (letter >= 0)
        p->at++;
    Set set = {{0}};
    int check = read_check(letter);
    if (check >= 0)
        add_check(p, check);
    else if (set_add_named(&set, letter))
        add_set(p, &set);
    else
        add_char(p, read_escaped_char(p, letter));
}

// [:alpha:] and so on, inside [].
static bool read_named_class(Parser *p, Set *set)
{
    static const struct {
        const char *name, *ranges;
    } classes[] = {
        {"alnum:]", "09AZaz"},   {"alpha:]", "AZaz"},   {"ascii:]", "\1\x7f"}, {"blank:]", "\t\t  "},
        {"cntrl:]", "\1\x1f\x7f\x7f"}, {"digit:]", "09"}, {"graph:]", "!~"},     {"lower:]", "az"},
        {"print:]", " ~"},       {"punct:]", "!/:@[`{~"}, {"space:]", "\t\r  "}, {"upper:]", "AZ"},
        {"word:]", "09AZaz__"},  {"xdigit:]", "09AFaf"},
    };
    if (!take(p, "[:"))
        return false;
    bool inverted = take(p, "^");
    Set named = {{0}};
    for (unsigned i = 0; i < sizeof classes / sizeof *classes; i++) {
        if (!take(p, classes[i].name))
            continue;
        for (const char *range = classes[i].ranges; *range; range += 2)
            set_add_range(&named, range[0], range[1]);
        if (inverted)
            set_invert(&named);
        for (int b = 0; b < 32; b++)
            set->bits[b] |= named.bits[b];
        return true;
    }
    fail(p, "amix doesn't know that [: :] name");
    return true;
}

// One character inside []. -1 when it was a whole set, such as \w.
static int read_set_char(Parser *p, Set *set)
{
    int c = peek(p);
    p->at++;
    if (c != '\\')
        return c;
    int letter = peek(p);
    if (letter >= 0)
        p->at++;
    return set_add_named(set, letter) ? -1 : read_escaped_char(p, letter);
}

static void read_set(Parser *p)
{
    Set set = {{0}};
    bool inverted = take(p, "^");
    bool is_first = true;
    for (; !p->problem && (is_first || peek(p) != ']'); is_first = false) {
        if (peek(p) < 0) {
            fail(p, "a ] is missing");
            return;
        }
        if (read_named_class(p, &set))
            continue;
        if (peek(p) == '[' || take(p, "&&") || take(p, "~~")) {
            fail(p, "amix can't have a set inside [], write \\[ for the character");
            return;
        }
        int from = read_set_char(p, &set), to = from;
        bool is_range = peek(p) == '-' && p->at + 1 < p->end && p->at[1] != ']';
        if (is_range) {
            p->at++;
            to = read_set_char(p, &set);
            if (from < 0 || to < from)
                fail(p, "a range inside [] is the wrong way round");
        }
        if (from >= 0 && !p->problem)
            set_add_range(&set, from, to);
    }
    p->at++;
    for (int c = 0; c < 256 && p->ignore_case; c++)
        if (set_has(&set, c))
            set_add(&set, other_case(c));
    if (inverted)
        set_invert(&set);
    if (!p->problem)
        add_set(p, &set);
}

static void add_dot(Parser *p)
{
    Set set = {{0}};
    if (!p->dot_takes_all) {
        set_add(&set, '\n');
        set_add(&set, '\r');
    }
    set_invert(&set);
    add_set(p, &set);
}

static void read_alternatives(Parser *p);

// The letters of (?i) or (?s-i:...), up to and with the one that ends them.
static int read_flags(Parser *p)
{
    bool on = true;
    for (;;) {
        int c = peek(p);
        p->at++;
        if (c == '-')
            on = false;
        else if (c == 'i')
            p->ignore_case = on;
        else if (c == 's')
            p->dot_takes_all = on;
        else if (c == 'm')
            p->whole_text = !on;
        else if (c == 'U')
            p->lazy = on;
        else if (c == ':' || c == ')')
            return c;
        else if (c != 'u') {
            fail(p, "amix doesn't know what follows (?");
            return -1;
        }
    }
}

// False when it only changed the flags, so there is nothing to repeat.
static bool read_group(Parser *p)
{
    if (++p->depth > MOST_NESTED) {
        fail(p, "too many ( inside each other");
        return false;
    }
    Parser outside = *p;
    if (take(p, "?P<") || take(p, "?<")) {
        while (is_word(peek(p)))
            p->at++;
        if (!take(p, ">"))
            fail(p, "a group's name is wrong");
    } else if (take(p, "?") && read_flags(p) != ':') {
        p->depth--;
        return false;
    }
    read_alternatives(p);
    if (!take(p, ")"))
        fail(p, "a ) is missing");
    p->ignore_case = outside.ignore_case;
    p->dot_takes_all = outside.dot_takes_all;
    p->whole_text = outside.whole_text;
    p->lazy = outside.lazy;
    p->depth--;
    return true;
}

// One thing that can be repeated. False when there was none.
static bool read_piece(Parser *p)
{
    int c = peek(p);
    p->at++;
    switch (c) {
    case '(':
        return read_group(p);
    case '[':
        read_set(p);
        return true;
    case '\\':
        read_escape(p);
        return true;
    case '.':
        add_dot(p);
        return true;
    case '^':
        add_check(p, p->whole_text ? TEXT_START : LINE_START);
        return true;
    case '$':
        add_check(p, p->whole_text ? TEXT_END : LINE_END);
        return true;
    case '*':
    case '+':
    case '?':
    case '{':
        fail(p, "there is nothing to repeat");
        return false;
    }
    add_char(p, c);
    return true;
}

static int read_number(Parser *p)
{
    int value = -1;
    for (int c; (c = peek(p)) >= '0' && c <= '9'; p->at++) {
        value = (value < 0 ? 0 : value) * 10 + c - '0';
        if (value > MAX_REGEX_SIZE) {
            fail(p, "it is too big");
            return 0;
        }
    }
    return value;
}

static bool read_repeat(Parser *p, int *least, int *most)
{
    *least = 0;
    *most = ENDLESS;
    if (take(p, "*"))
        return true;
    if (take(p, "+")) {
        *least = 1;
        return true;
    }
    if (take(p, "?")) {
        *most = 1;
        return true;
    }
    if (!take(p, "{"))
        return false;
    *least = *most = read_number(p);
    if (take(p, ","))
        *most = peek(p) == '}' ? ENDLESS : read_number(p);
    bool wrong = *least < 0 || (*most != ENDLESS && *most < *least);
    if (!take(p, "}") || wrong)
        fail(p, "the numbers inside {} are wrong");
    return true;
}

static void add_copy(Parser *p, int from, int len)
{
    Regex *r = p->regex;
    memcpy(r->steps + r->count, r->steps + from, len * sizeof *r->steps);
    r->count += len;
}

// Go on with the next step, or leap past `len` of them. `lazy` prefers the leap.
static void add_choice(Parser *p, int len, bool lazy)
{
    Step either = {STEP_EITHER, 0, 0, lazy ? len : 1, lazy ? 1 : len};
    add_step(p, either);
}

// Put the steps from `from` on there as often as asked.
static void repeat_steps(Parser *p, int from, int least, int most, bool lazy)
{
    Regex *r = p->regex;
    int len = r->count - from;
    long copies = most == ENDLESS ? least + 1 : most;
    if (copies * (len + 2) > MAX_REGEX_SIZE) {
        fail(p, "it is too big");
        return;
    }
    if (!make_room(p, copies * (len + 2)))
        return;
    for (int i = 0; i < least; i++)
        add_copy(p, from, len);
    if (most == ENDLESS && least > 0) {
        add_step(p, (Step){STEP_EITHER, 0, 0, lazy ? 1 : -len, lazy ? -len : 1});
    } else if (most == ENDLESS) {
        add_choice(p, len + 2, lazy);
        add_copy(p, from, len);
        add_step(p, (Step){STEP_JUMP, 0, 0, -(len + 1), 0});
    }
    for (int left = most - least; most != ENDLESS && left > 0; left--) {
        add_choice(p, left * (len + 1), lazy);
        add_copy(p, from, len);
    }
    // The first one was only there to copy from.
    r->count -= len;
    memmove(r->steps + from, r->steps + from + len, (r->count - from) * sizeof *r->steps);
}

static void read_sequence(Parser *p)
{
    while (!p->problem && p->at < p->end && peek(p) != '|' && peek(p) != ')') {
        int from = p->regex->count, least, most;
        if (!read_piece(p))
            continue;
        while (!p->problem && read_repeat(p, &least, &most)) {
            bool lazy = take(p, "?") != p->lazy;
            if (!p->problem)
                repeat_steps(p, from, least, most, lazy);
        }
    }
}

static void insert_step(Parser *p, int at, Step step)
{
    Regex *r = p->regex;
    if (!make_room(p, 1))
        return;
    memmove(r->steps + at + 1, r->steps + at, (r->count - at) * sizeof *r->steps);
    r->steps[at] = step;
    r->count++;
}

static void read_alternatives(Parser *p)
{
    Regex *r = p->regex;
    int last_jump = -1; // each ends a finished alternative, and knows the one before it
    int from = r->count;
    read_sequence(p);
    while (!p->problem && take(p, "|")) {
        insert_step(p, from, (Step){STEP_EITHER, 0, 0, 1, r->count - from + 2});
        add_step(p, (Step){STEP_JUMP, 0, 0, last_jump, 0});
        last_jump = r->count - 1;
        from = r->count;
        read_sequence(p);
    }
    while (!p->problem && last_jump >= 0) {
        int before = r->steps[last_jump].to;
        r->steps[last_jump].to = r->count - last_jump;
        last_jump = before;
    }
}

// ---- Following every way at once

// What is on both sides of a place in the text; -1 past its ends.
typedef struct {
    const Text *text;
    long pos;
    int before, after;
} Place;

static bool holds(Check check, const Place *place)
{
    bool word_before = is_word(place->before), word_after = is_word(place->after);
    switch (check) {
    case LINE_START:
        return place->before < 0 || place->before == '\n';
    case LINE_END:
        if (place->after == '\n')
            return place->before != '\r';
        return place->after < 0 || (place->after == '\r' && text_at(place->text, place->pos + 1) == '\n');
    case TEXT_START:
        return place->before < 0;
    case TEXT_END:
        return place->after < 0;
    case WORD_EDGE:
        return word_before != word_after;
    case NOT_WORD_EDGE:
        return word_before == word_after;
    case WORD_START:
        return !word_before && word_after;
    case WORD_END:
        return word_before && !word_after;
    }
    return false;
}

static inline void forget_ways(Ways *ways)
{
    ways->count = 0;
    ways->round++;
}

static inline bool is_way(const Step *step)
{
    return step->kind == STEP_CHAR || step->kind == STEP_SET || step->kind == STEP_MATCH;
}

static inline void put_way(Ways *ways, int step, long start)
{
    ways->seen[step] = ways->round;
    ways->step[ways->count] = step;
    ways->start[ways->count++] = start;
}

// Add the ones this step leads to without taking a character. Without a place,
// every check holds.
static void __attribute__((noinline)) follow_steps(Regex *r, Ways *ways, int step, long start, const Place *place)
{
    int waiting = 0;
    r->to_visit[waiting++] = step;
    while (waiting > 0) {
        step = r->to_visit[--waiting];
        while (ways->seen[step] != ways->round) {
            const Step *s = &r->steps[step];
            if (is_way(s)) {
                put_way(ways, step, start);
                break;
            }
            ways->seen[step] = ways->round;
            if (s->kind == STEP_EITHER) {
                r->to_visit[waiting++] = step + s->or_to;
                step += s->to;
            } else if (s->kind == STEP_JUMP) {
                step += s->to;
            } else {
                if (place && !holds(s->a, place))
                    break;
                step++;
            }
        }
    }
}

// Most steps lead nowhere but to themselves, so those take no detour.
static inline void add_way(Regex *r, Ways *ways, int step, long start, const Place *place)
{
    if (ways->seen[step] == ways->round)
        return;
    if (is_way(&r->steps[step]))
        put_way(ways, step, start);
    else
        follow_steps(r, ways, step, start, place);
}

static inline bool takes(const Regex *r, const Step *step, int c)
{
    if (step->kind == STEP_CHAR)
        return c == step->a || c == step->b;
    return c >= 0 && set_has(&r->sets[step->to], c);
}

void regex_search_init(RegexSearch *s, Regex *regex, const Text *text, long from, long to)
{
    *s = (RegexSearch){.regex = regex, .text = text, .pos = from, .to = to, .last_end = -1};
}

// Go to the next character that a match can start with.
static void skip_to_start(RegexSearch *s, long *budget)
{
    const bool *starts = s->regex->starts;
    while (s->pos < s->to && *budget > 0) {
        long len, most = *budget * 8;
        const unsigned char *run = (const unsigned char *)text_run(s->text, s->pos, &len);
        if (len > s->to - s->pos)
            len = s->to - s->pos;
        if (len > most)
            len = most;
        const unsigned char *at = run, *end = run + len;
        while (at < end && !starts[*at])
            at++;
        s->pos += at - run;
        *budget -= (at - run) / 8 + 1;
        if (at < end)
            return;
    }
}

static SearchState find_plain(RegexSearch *s, long *budget)
{
    const Regex *r = s->regex;
    int len = r->count - 1;
    while (*budget > 0) {
        skip_to_start(s, budget);
        if (s->pos + len > s->to)
            return SEARCH_ENDED;
        int same = 0;
        while (same < len && takes(r, &r->steps[same], text_at(s->text, s->pos + same)))
            same++;
        *budget -= same + 1;
        if (same == len) {
            s->start = s->pos;
            s->end = s->pos + len;
            return SEARCH_FOUND;
        }
        s->pos++;
    }
    return SEARCH_GOING_ON;
}

// The bytes around a place, so that not every one has to be looked up.
typedef struct {
    const Text *text;
    const unsigned char *bytes;
    long from, to;
} Nearby;

static inline int byte_at(Nearby *near, long pos)
{
    if (pos >= near->from && pos < near->to)
        return near->bytes[pos - near->from];
    if (pos < 0 || pos >= text_len(near->text))
        return -1;
    long len;
    near->bytes = (const unsigned char *)text_run(near->text, pos, &len);
    near->from = pos;
    near->to = pos + len;
    return near->bytes[0];
}

// The loops here run for every character, so they are written for speed.
static SearchState find_any(RegexSearch *s, long *budget)
{
    Regex *r = s->regex;
    Nearby near = {.text = s->text};
    int before = byte_at(&near, s->pos - 1), here = byte_at(&near, s->pos);
    while (*budget > 0) {
        Ways *now = r->now, *next = r->next;
        if (now->count == 0 && !s->matched && r->can_skip) {
            skip_to_start(s, budget);
            if (s->pos == s->to)
                return SEARCH_ENDED;
            before = byte_at(&near, s->pos - 1);
            here = byte_at(&near, s->pos);
        }
        long pos = s->pos;
        int c = pos < s->to ? here : -1;
        bool can_start = !r->can_skip || (c >= 0 && r->starts[c]);
        if (!s->matched && can_start) {
            Place place = {s->text, pos, before, here};
            add_way(r, now, 0, pos, &place);
        }
        Place place = {s->text, pos + 1, here, byte_at(&near, pos + 1)};
        forget_ways(next);
        for (int i = 0; i < now->count; i++) {
            int step = now->step[i];
            if (r->steps[step].kind == STEP_MATCH) {
                // Better ones may go on; those after this are worse.
                s->matched = true;
                s->start = now->start[i];
                s->end = pos;
                break;
            }
            if (takes(r, &r->steps[step], c))
                add_way(r, next, step + 1, now->start[i], &place);
        }
        *budget -= now->count + 1;
        before = here;
        here = place.after;
        r->now = next;
        r->next = now;
        if (s->matched && next->count == 0)
            return SEARCH_FOUND;
        if (pos == s->to)
            return SEARCH_ENDED;
        s->pos++;
    }
    return SEARCH_GOING_ON;
}

// CR+LF is one character, so a match never ends inside it.
static void take_whole_line_break(RegexSearch *s)
{
    if (text_at(s->text, s->start) == '\n' && text_at(s->text, s->start - 1) == '\r')
        s->start--;
    if (s->end > s->start && text_at(s->text, s->end) == '\n' && text_at(s->text, s->end - 1) == '\r')
        s->end++;
}

SearchState regex_search_next(RegexSearch *s, long *budget)
{
    Regex *r = s->regex;
    for (;;) {
        if (s->pos > s->to)
            return SEARCH_ENDED;
        if (!s->begun) {
            forget_ways(r->now);
            s->begun = true;
            s->matched = false;
        }
        SearchState state = r->is_plain ? find_plain(s, budget) : find_any(s, budget);
        if (state == SEARCH_ENDED)
            s->pos = s->to + 1;
        if (state != SEARCH_FOUND)
            return state;
        s->begun = false;
        // Nothing, right behind the last match, isn't another one.
        bool is_new = s->start < s->end || s->end != s->last_end;
        if (!is_new) {
            s->pos = s->end + 1;
            continue;
        }
        s->last_end = s->end;
        take_whole_line_break(s);
        s->pos = s->end;
        return SEARCH_FOUND;
    }
}

// ---- Making one

static bool make_ways(Ways *ways, int count)
{
    ways->step = mem_get(count * sizeof *ways->step);
    ways->start = mem_get(count * sizeof *ways->start);
    ways->seen = mem_get(count * sizeof *ways->seen);
    if (!ways->step || !ways->start || !ways->seen)
        return false;
    memset(ways->seen, 0, count * sizeof *ways->seen);
    return true;
}

static void free_ways(Ways *ways)
{
    mem_free(ways->step);
    mem_free(ways->start);
    mem_free(ways->seen);
}

// Which characters can a match start with? Any, if it can be empty.
static void find_starts(Regex *r)
{
    r->is_plain = r->count > 1;
    for (int i = 0; i < r->count - 1; i++)
        r->is_plain = r->is_plain && (r->steps[i].kind == STEP_CHAR || r->steps[i].kind == STEP_SET);
    r->can_skip = true;
    forget_ways(r->now);
    add_way(r, r->now, 0, 0, NULL);
    for (int i = 0; i < r->now->count; i++) {
        const Step *step = &r->steps[r->now->step[i]];
        if (step->kind == STEP_MATCH)
            r->can_skip = false;
        for (int c = 0; c < 256 && step->kind != STEP_MATCH; c++)
            r->starts[c] = r->starts[c] || takes(r, step, c);
    }
}

Regex *regex_new(const char *pattern, long len, bool ignore_case, const char **problem)
{
    Regex *r = mem_get(sizeof *r);
    *problem = "out of memory";
    if (!r)
        return NULL;
    memset(r, 0, sizeof *r);
    r->now = &r->ways[0];
    r->next = &r->ways[1];
    Parser p = {.regex = r, .at = pattern, .end = pattern + len, .ignore_case = ignore_case};
    read_alternatives(&p);
    if (p.at < p.end)
        fail(&p, "there is a ) without a (");
    add_step(&p, (Step){STEP_MATCH, 0, 0, 0, 0});
    if (r->count > MAX_REGEX_SIZE)
        fail(&p, "it is too big");
    if (!p.problem) {
        r->to_visit = mem_get(r->count * sizeof *r->to_visit);
        if (!r->to_visit || !make_ways(&r->ways[0], r->count) || !make_ways(&r->ways[1], r->count))
            fail(&p, "out of memory");
    }
    if (p.problem) {
        *problem = p.problem;
        regex_free(r);
        return NULL;
    }
    find_starts(r);
    return r;
}

void regex_free(Regex *regex)
{
    if (!regex)
        return;
    free_ways(&regex->ways[0]);
    free_ways(&regex->ways[1]);
    mem_free(regex->to_visit);
    mem_free(regex->steps);
    mem_free(regex->sets);
    mem_free(regex);
}

bool regex_crosses_lines(const Regex *regex)
{
    for (int i = 0; i < regex->count; i++) {
        const Step *step = &regex->steps[i];
        if ((step->kind == STEP_CHAR || step->kind == STEP_SET) && takes(regex, step, '\n'))
            return true;
    }
    return false;
}
