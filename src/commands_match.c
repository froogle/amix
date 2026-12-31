// Brackets, quotes and other pairs, and selecting what is in them.
#include <stdlib.h>
#include <string.h>

#include "brackets.h"
#include "commands.h"
#include "objects.h"
#include "program_objects.h"

static Range to_matching_bracket(Range r)
{
    Text *t = current_text();
    long cursor = range_cursor(t, r), match = end_of_index_after(ed.view->doc, cursor);
    if (match < 0)
        match = matching_bracket(ed.view->doc, cursor, true);
    return match < 0 ? r : range_put_cursor(t, r, match, is_extending());
}

void match_brackets(void)
{
    map_ranges(to_matching_bracket);
}

// ---- Putting something round each selection

static const Hint pair_hints[] = {
    {"m", "Nearest matching pair"},
    {"( or )", "Parentheses"},
    {"{ or }", "Curly braces"},
    {"< or >", "Angled brackets"},
    {"[ or ]", "Square brackets"},
    {"", "... or any character"},
};
#define PAIR_HINTS (int)(sizeof pair_hints / sizeof *pair_hints)

static const HintList add_hints = {"Surround selections with", pair_hints + 1, PAIR_HINTS - 1};
static const HintList replace_hints = {"Replace surrounding pair of", pair_hints, PAIR_HINTS};
static const HintList replace_with_hints = {"Replace with a pair of", pair_hints + 1, PAIR_HINTS - 1};
static const HintList delete_hints = {"Delete surrounding pair of", pair_hints, PAIR_HINTS};

static void surround_with(int key)
{
    if (key > 255 || key == KEY_TAB)
        return;
    Pair pair = pair_of(key);
    char open = pair.open, close = pair.close;
    bool is_line_break = key == KEY_ENTER;
    const char *before = is_line_break ? line_ending() : &open, *after = is_line_break ? line_ending() : &close;
    long len = is_line_break ? (long)strlen(line_ending()) : 1;
    const Selection *s = &ed.view->selection;
    EditList edits = {0};
    Selection next = {.primary = s->primary};
    for (long i = 0; i < s->count; i++) {
        Range r = s->ranges[i];
        long moved = 2 * len * i;
        edit_add(&edits, range_from(r), range_from(r), before, len);
        edit_add(&edits, range_to(r), range_to(r), after, len);
        selection_add(&next, range_facing(range_from(r) + moved, range_to(r) + moved + 2 * len, r));
    }
    apply_edits(&edits, &next);
    exit_select_mode();
}

void surround_add(void)
{
    ed.on_key = surround_with;
    ed.on_key_hints = &add_hints;
}

// ---- Replacing and deleting what is round it

// One side of a pair that was found.
typedef struct {
    long pos;
    bool closes;
} Side;

static Buf sides; // of every selection, in the order of the text

static int by_place(const void *a, const void *b)
{
    long x = ((const Side *)a)->pos, y = ((const Side *)b)->pos;
    return x < y ? -1 : x > y;
}

static PairResult find_round(int key, Range r, long nth, long *open, long *close)
{
    if (key == 'm')
        return find_closest_pair(ed.view->doc, r, nth, open, close);
    return find_pair(current_text(), key, r, nth, open, close);
}

static const char *problem_with(PairResult result)
{
    switch (result) {
    case PAIR_AT_END_OF_TEXT:
        return "Cursor range exceeds text length";
    case PAIR_IS_UNCLEAR:
        return "Cursor on ambiguous surround pair";
    default:
        return "Surround pair not found around all cursors";
    }
}

// False, with a message, when any selection has none.
static bool find_sides(int key)
{
    const Selection *s = &ed.view->selection;
    buf_clear(&sides);
    for (long i = 0; i < s->count; i++) {
        long open, close;
        PairResult result = find_round(key, s->ranges[i], repeat_count(), &open, &close);
        if (result != PAIR_FOUND) {
            show_error("%s", problem_with(result));
            return false;
        }
        buf_add(&sides, &(Side){open, false}, sizeof(Side));
        buf_add(&sides, &(Side){close, true}, sizeof(Side));
    }
    if (sides.failed) {
        show_error("Out of memory");
        return false;
    }
    Side *all = (Side *)sides.data;
    long count = sides.len / sizeof(Side);
    qsort(all, count, sizeof *all, by_place);
    for (long i = 1; i < count; i++)
        if (all[i].pos == all[i - 1].pos) {
            show_error("Cursors overlap for a single surround pair range");
            return false;
        }
    return true;
}

// With no pair, they are taken out.
static void change_sides(const Pair *pair)
{
    const Side *all = (const Side *)sides.data;
    EditList edits = {0};
    for (long i = 0; i < (long)(sides.len / sizeof(Side)); i++) {
        char c = pair ? (all[i].closes ? pair->close : pair->open) : 0;
        edit_add(&edits, all[i].pos, all[i].pos + 1, &c, pair ? 1 : 0);
    }
    apply_edits(&edits, NULL);
    exit_select_mode();
    buf_free(&sides);
}

static Selection before_replacing;

static void select_as_before(void)
{
    set_selection(&before_replacing);
    before_replacing = (Selection){0};
}

static void replace_sides_with(int key)
{
    select_as_before();
    if (key > 255 || key == KEY_ENTER || key == KEY_TAB)
        return;
    Pair pair = pair_of(key);
    change_sides(&pair);
}

static void replace_sides_of(int key)
{
    if (key > 255 || !find_sides(key))
        return;
    // Show what will be replaced.
    Selection found = {.primary = 2 * ed.view->selection.primary};
    const Side *all = (const Side *)sides.data;
    for (long i = 0; i < (long)(sides.len / sizeof(Side)); i++)
        selection_add(&found, range_make(all[i].pos, all[i].pos + 1));
    if (!selection_copy(&before_replacing, &ed.view->selection)) {
        selection_free(&found);
        show_error("Out of memory");
        return;
    }
    set_selection(&found);
    ed.on_key = replace_sides_with;
    ed.on_escape = select_as_before;
    ed.on_key_hints = &replace_with_hints;
}

void surround_replace(void)
{
    ed.on_key = replace_sides_of;
    ed.on_key_hints = &replace_hints;
}

static void delete_sides_of(int key)
{
    if (key <= 255 && find_sides(key))
        change_sides(NULL);
}

void surround_delete(void)
{
    ed.on_key = delete_sides_of;
    ed.on_key_hints = &delete_hints;
}

// ---- Selecting what is in or around something

static int object_key;
static bool with_around;

static Range pair_object(Range r)
{
    long open, close;
    Text *t = current_text();
    if (find_round(object_key, r, repeat_count(), &open, &close) != PAIR_FOUND)
        return r;
    if (with_around)
        return range_facing(open, text_next(t, close), r);
    return range_facing(text_next(t, open), close, r);
}

static Range part_of_program(Range r)
{
    Document *doc = ed.view->doc;
    if (!is_program(doc))
        return r;
    Span found = object_round(doc, range_cursor(&doc->text, r), object_key, with_around);
    return found.from < 0 ? r : range_make(found.from, found.to);
}

static Range object_at(Range r)
{
    Text *t = current_text();
    switch (object_key) {
    case 'f':
    case 't':
    case 'a':
    case 'c':
    case 'T':
    case 'e':
        return part_of_program(r);
    case 'w':
        return object_word(t, r, false, with_around);
    case 'W':
        return object_word(t, r, true, with_around);
    case 'p':
        return object_paragraph(t, r, with_around, repeat_count());
    default:
        return object_key == 'm' || char_kind(object_key) == CHAR_PUNCTUATION ? pair_object(r) : r;
    }
}

static void select_object(int key)
{
    if (key > 255)
        return;
    object_key = key;
    map_ranges(object_at);
}

static const Hint object_hints[] = {
    {"w", "Word"},
    {"W", "WORD"},
    {"p", "Paragraph"},
    {"t", "Type definition"},
    {"f", "Function"},
    {"a", "Argument/parameter"},
    {"c", "Comment"},
    {"T", "Test"},
    {"e", "Data structure entry"},
    {"m", "Closest surrounding pair"},
    {"", "... or any character acting as a pair"},
};
#define OBJECT_HINTS (int)(sizeof object_hints / sizeof *object_hints)

static const HintList around_hints = {"Match around", object_hints, OBJECT_HINTS};
static const HintList inside_hints = {"Match inside", object_hints, OBJECT_HINTS};

void select_around(void)
{
    ed.on_key_hints = &around_hints;
    with_around = true;
    ed.on_key = select_object;
}

void select_inside(void)
{
    ed.on_key_hints = &inside_hints;
    with_around = false;
    ed.on_key = select_object;
}

// ---- Going to the next or previous one

static Range to_next_paragraph(Range r)
{
    return next_paragraph(current_text(), r, ed.last_motion_count, is_extending());
}

static Range to_previous_paragraph(Range r)
{
    return previous_paragraph(current_text(), r, ed.last_motion_count, is_extending());
}

void goto_next_paragraph(void)
{
    move_repeatably(to_next_paragraph);
}

void goto_previous_paragraph(void)
{
    move_repeatably(to_previous_paragraph);
}

static int part_key; // which part of a program to go to

static Range to_part_of_program(Range r, Span (*find)(Document *doc, long pos, int kind), bool forward)
{
    Document *doc = ed.view->doc;
    long cursor = range_cursor(&doc->text, r);
    Span found = NO_SPAN;
    for (long i = 0; i < ed.last_motion_count; i++) {
        Span next = find(doc, cursor, part_key);
        if (next.from < 0)
            break;
        found = next;
        cursor = text_prev(&doc->text, found.to);
    }
    if (found.from < 0)
        return r;
    if (is_extending())
        return range_make(r.anchor, found.to < r.anchor ? found.from : found.to);
    return forward ? range_make(found.from, found.to) : range_make(found.to, found.from);
}

static Range to_next_part(Range r)
{
    return to_part_of_program(r, object_after, true);
}

static Range to_previous_part(Range r)
{
    return to_part_of_program(r, object_before, false);
}

static void goto_part(int key, Range (*move)(Range r))
{
    if (!is_program(ed.view->doc)) {
        show_status("Syntax-tree is not available in current buffer");
        return;
    }
    part_key = key;
    move_repeatably(move);
}

void goto_next_function(void)
{
    goto_part('f', to_next_part);
}

void goto_next_class(void)
{
    goto_part('t', to_next_part);
}

void goto_next_argument(void)
{
    goto_part('a', to_next_part);
}

void goto_next_comment(void)
{
    goto_part('c', to_next_part);
}

void goto_next_test(void)
{
    goto_part('T', to_next_part);
}

void goto_next_entry(void)
{
    goto_part('e', to_next_part);
}

void goto_previous_function(void)
{
    goto_part('f', to_previous_part);
}

void goto_previous_class(void)
{
    goto_part('t', to_previous_part);
}

void goto_previous_argument(void)
{
    goto_part('a', to_previous_part);
}

void goto_previous_comment(void)
{
    goto_part('c', to_previous_part);
}

void goto_previous_test(void)
{
    goto_part('T', to_previous_part);
}

void goto_previous_entry(void)
{
    goto_part('e', to_previous_part);
}

static void add_empty_lines(bool below)
{
    Text *t = current_text();
    const Selection *s = &ed.view->selection;
    EditList edits = {0};
    for (long i = 0; i < s->count; i++) {
        long first, last;
        range_lines(t, s->ranges[i], &first, &last);
        long pos = text_line_start(t, below ? last + 1 : first);
        Buf added = {0};
        for (long n = repeat_count(); n > 0 && !added.failed; n--)
            buf_add_string(&added, line_ending());
        edits.failed = edits.failed || added.failed;
        edit_add(&edits, pos, pos, added.data, added.len);
        buf_free(&added);
    }
    apply_edits(&edits, NULL);
}

void add_line_above(void)
{
    add_empty_lines(false);
}

void add_line_below(void)
{
    add_empty_lines(true);
}
