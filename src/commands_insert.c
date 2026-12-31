// Insert mode, repeating it, and macros.
#include <string.h>

#include "commands.h"
#include "registers.h"

// ---- Changing text at every cursor

// What to do at one cursor: replace start..end with `text` and leave the
// cursor `caret` characters into it.
typedef struct {
    long start, end;
    Buf text;
    long caret;
    bool paired; // a closing character went in after the cursor
} Typed;

// Where the range goes once its cursor has moved from `cursor` to `now`.
// `anchor` is where the anchor ended up.
static Range range_after(Range r, long cursor, long now, long anchor)
{
    long width = range_is_forward(r) ? r.head - cursor : 0;
    bool more_than_cursor = range_is_forward(r) && cursor > r.anchor;
    if (more_than_cursor)
        return range_make(anchor, now + width);
    if (range_is_forward(r))
        return range_make(now, now + width);
    return range_make(anchor, now);
}

static void at_each_cursor(void (*plan)(long cursor, Typed *typed))
{
    const Selection *s = &ed.view->selection;
    EditList edits = {0};
    Selection after = {.primary = s->primary};
    long moved = 0, done = 0;
    for (long i = 0; i < s->count; i++) {
        Range r = s->ranges[i];
        long cursor = range_cursor(current_text(), r);
        Typed typed = {.start = cursor, .end = cursor};
        plan(cursor, &typed);
        if (typed.start < done)
            typed.start = done; // two cursors deleting the same text
        if (typed.end < typed.start)
            typed.end = typed.start;
        long grown = typed.text.len - (typed.end - typed.start);
        long now = typed.start + moved + typed.caret;
        long anchor = r.anchor + moved;
        if (r.anchor < cursor && r.anchor > typed.start)
            anchor = typed.start + moved;
        else if (r.anchor >= cursor)
            anchor = (r.anchor > typed.end ? r.anchor : typed.end) + moved + grown;
        if (typed.end > typed.start || typed.text.len > 0)
            edit_add(&edits, typed.start, typed.end, typed.text.data, typed.text.len);
        edits.failed = edits.failed || typed.text.failed;
        bool one_char = range_from(r) == cursor && range_to(r) == text_next(current_text(), cursor);
        bool on_closer = typed.paired && one_char && !range_is_forward(r);
        selection_add(&after, on_closer ? range_make(now + 1, now) : range_after(r, cursor, now, anchor));
        buf_free(&typed.text);
        moved += grown;
        done = typed.end;
    }
    apply_edits(&edits, &after);
}

// ---- Entering and leaving

void enter_insert_mode(void)
{
    ed.mode = MODE_INSERT;
    ed.appending = false;
    ed.fresh_indent = false;
}

static Range face_backward(Range r)
{
    return range_make(range_to(r), range_from(r));
}

void insert_before(void)
{
    enter_insert_mode();
    map_ranges(face_backward);
}

static Range one_past(Range r)
{
    return range_make(range_from(r), text_next(current_text(), range_to(r)));
}

void insert_after(void)
{
    Text *t = current_text();
    const Selection *s = &ed.view->selection;
    Range last = s->ranges[s->count - 1];
    enter_insert_mode();
    ed.appending = true;
    if (range_to(last) == text_len(t) && range_from(last) < range_to(last)) {
        // There must be a character after the selection for the cursor to sit on.
        Selection same;
        EditList edits = {0};
        edit_add(&edits, text_len(t), text_len(t), "\n", 1);
        if (selection_copy(&same, s))
            apply_edits(&edits, &same);
        edit_free(&edits);
    }
    map_ranges(one_past);
}

static Range to_first_nonblank(Range r)
{
    long pos = first_nonblank(current_text(), text_line_of(current_text(), range_cursor(current_text(), r)));
    return range_make(pos, pos);
}

static Range to_line_end(Range r)
{
    long pos = text_line_end(current_text(), text_line_of(current_text(), range_cursor(current_text(), r)));
    return range_make(pos, pos);
}

void insert_at_line_start(void)
{
    enter_insert_mode();
    map_ranges(to_first_nonblank);
}

void insert_at_line_end(void)
{
    enter_insert_mode();
    map_ranges(to_line_end);
}

static void drop_blank_line_indent(long cursor, Typed *typed)
{
    long line = text_line_of(current_text(), cursor);
    if (first_nonblank(current_text(), line) == text_line_end(current_text(), line))
        typed->start = text_line_start(current_text(), line);
}

static Range step_back(Range r)
{
    long to = range_to(r);
    return range_make(range_from(r), to > range_from(r) ? text_prev(current_text(), to) : to);
}

void leave_insert_mode(void)
{
    // As Helix, an indent at the very end of the file is left alone.
    long cursor = range_cursor(current_text(), selection_primary(&ed.view->selection));
    if (ed.fresh_indent && cursor < text_len(current_text()))
        at_each_cursor(drop_blank_line_indent);
    if (ed.appending)
        map_ranges(step_back);
    ed.appending = false;
    ed.fresh_indent = false;
    ed.mode = MODE_NORMAL;
}

// ---- Indenting new lines

static void add_line_ending(Buf *to)
{
    long first_end = text_line_end(current_text(), 0);
    buf_add_string(to, text_at(current_text(), first_end) == '\r' ? "\r\n" : "\n");
}

static void add_indent_unit(Buf *to)
{
    const Document *doc = ed.view->doc;
    if (doc->indent_with_tabs)
        buf_add_char(to, '\t');
    for (int i = 0; !doc->indent_with_tabs && i < doc->indent_width; i++)
        buf_add_char(to, ' ');
}

// Copy the indent of `line`, as far as `limit`.
static void add_same_indent(Buf *to, long line, long limit)
{
    Text *t = current_text();
    long end = first_nonblank(t, line);
    for (long pos = text_line_start(t, line); pos < end && pos < limit; pos++)
        buf_add_char(to, text_at(t, pos));
}

// The last thing before pos on its line that isn't blank, or -1.
static int last_solid_before(long pos)
{
    Text *t = current_text();
    long start = text_line_start(t, text_line_of(t, pos));
    while (pos > start && is_blank_char(text_at(t, pos - 1)))
        pos--;
    return pos > start ? text_at(t, pos - 1) : -1;
}

static bool opens_a_block(int c)
{
    return c > 0 && strchr(ed.view->doc->language->indent_after, c) != NULL;
}

// The comment mark that starts the line, if a new line should carry it on.
static const char *comment_to_continue(long line)
{
    Text *t = current_text();
    const Language *language = ed.view->doc->language;
    const char *marks[] = {language->more_comments[0], language->more_comments[1], language->more_comments[2], language->comment};
    long start = first_nonblank(t, line);
    for (int i = 0; i < 4; i++) {
        long n = 0;
        while (marks[i] && marks[i][n] && text_at(t, start + n) == marks[i][n])
            n++;
        if (marks[i] && !marks[i][n])
            return marks[i];
    }
    return NULL;
}

static int closer_of(int c)
{
    static const char pairs[] = "()[]{}\"\"''``";
    for (const char *p = pairs; *p; p += 2)
        if (*p == c)
            return p[1];
    return 0;
}

static void new_line(long cursor, Typed *typed)
{
    Text *t = current_text();
    int next = text_at(t, cursor);
    bool in_pair = next > 0 && closer_of(text_at(t, cursor - 1)) == next;
    long line = text_line_of(t, cursor), line_start = text_line_start(t, line);
    if (first_nonblank(t, line) >= cursor) {
        // Only blanks before the cursor: they go along to the new line.
        add_line_ending(&typed->text);
        typed->caret = typed->text.len + cursor - line_start;
        typed->start = typed->end = line_start;
        return;
    }
    const char *comment = comment_to_continue(line);
    if (comment && cursor < first_nonblank(t, line) + (long)strlen(comment))
        comment = NULL;
    while (typed->start > line_start && is_blank_char(text_at(t, typed->start - 1)))
        typed->start--;
    add_line_ending(&typed->text);
    add_same_indent(&typed->text, line, cursor);
    int before = last_solid_before(cursor);
    if (comment) {
        buf_add_string(&typed->text, comment);
        buf_add_char(&typed->text, ' ');
    } else if (in_pair || opens_a_block(before)) {
        add_indent_unit(&typed->text);
    }
    typed->caret = typed->text.len;
    if (!comment && in_pair) {
        add_line_ending(&typed->text);
        add_same_indent(&typed->text, line, cursor);
    }
}

static void open_lines(bool below)
{
    Text *t = current_text();
    const Selection *s = &ed.view->selection;
    long count = repeat_count();
    EditList edits = {0};
    Selection after = {0};
    long moved = 0;
    for (long i = 0; i < s->count; i++) {
        long first, last;
        range_lines(t, s->ranges[i], &first, &last);
        long line = below ? last : first;
        if (below && line > 0 && range_from(s->ranges[i]) == text_len(t))
            line--; // on the empty line after the last line break
        // A new line goes in after the end of the line above it.
        bool at_top = !below && line == 0;
        long above = below ? line : line - 1;
        long place = at_top ? 0 : text_line_end(t, above);
        const char *comment = comment_to_continue(line);
        Buf indent = {0}, added = {0};
        add_same_indent(&indent, line, text_len(t));
        if (comment) {
            buf_add_string(&indent, comment);
            buf_add_char(&indent, ' ');
        } else if (below && opens_a_block(last_solid_before(text_line_end(t, line)))) {
            add_indent_unit(&indent);
        }
        if (i == s->primary)
            after.primary = after.count;
        for (long n = 0; n < count && !added.failed && !after.failed; n++) {
            if (!at_top)
                add_line_ending(&added);
            buf_add(&added, indent.data, indent.len);
            long cursor = place + moved + added.len;
            if (at_top)
                add_line_ending(&added);
            selection_add(&after, range_make(cursor, cursor));
        }
        edits.failed = edits.failed || indent.failed || added.failed;
        edit_add(&edits, place, place, added.data, added.len);
        moved += added.len;
        buf_free(&indent);
        buf_free(&added);
    }
    bool top_line = !below && text_line_of(t, range_from(s->ranges[0])) == 0;
    enter_insert_mode();
    apply_edits(&edits, &after);
    ed.fresh_indent = ed.view->selection.count == 1 && !top_line;
}

void open_below(void)
{
    open_lines(true);
}

void open_above(void)
{
    open_lines(false);
}

// ---- Typing

static int typed_char;

static bool is_closer(int c)
{
    return c > 0 && strchr(")]}\"'`", c) != NULL;
}

static bool is_word(int c)
{
    return char_kind(c) == CHAR_WORD;
}

static void type_char(long cursor, Typed *typed)
{
    int before = text_at(current_text(), cursor - 1), next = text_at(current_text(), cursor);
    int closer = closer_of(typed_char);
    typed->caret = 1;
    if (is_closer(typed_char) && next == typed_char) {
        // Step over the one that is there already.
        typed->start = typed->end = cursor + 1;
        typed->caret = 0;
        return;
    }
    buf_add_char(&typed->text, typed_char);
    bool same = closer == typed_char;
    typed->paired = closer && !is_word(next) && !(same && is_word(before));
    if (typed->paired)
        buf_add_char(&typed->text, closer);
}

static void type_tab(long cursor, Typed *typed)
{
    const Document *doc = ed.view->doc;
    if (doc->indent_with_tabs) {
        buf_add_char(&typed->text, '\t');
    } else {
        long column = text_column(current_text(), cursor, ed.view->doc->tab_width);
        for (int n = doc->indent_width - column % doc->indent_width; n > 0; n--)
            buf_add_char(&typed->text, ' ');
    }
    typed->caret = typed->text.len;
}

// ---- Deleting while typing

static void delete_back(long cursor, Typed *typed)
{
    Text *t = current_text();
    int before = text_at(t, cursor - 1);
    typed->start = text_prev(t, cursor);
    if (before > 0 && closer_of(before) && closer_of(before) == text_at(t, cursor)) {
        typed->end = cursor + 1;
        return;
    }
    long line_start = text_line_start(t, text_line_of(t, cursor));
    bool in_indent = cursor > line_start && first_nonblank(t, text_line_of(t, cursor)) >= cursor;
    if (!in_indent || before == '\t')
        return;
    // Go back to the indent stop before this one.
    long over = text_column(t, cursor, ed.view->doc->tab_width) % ed.view->doc->indent_width;
    long wanted = over ? over : ed.view->doc->indent_width;
    typed->start = cursor;
    while (wanted-- > 0 && typed->start > line_start && text_at(t, typed->start - 1) == ' ')
        typed->start--;
}

static void delete_ahead(long cursor, Typed *typed)
{
    typed->end = text_next(current_text(), cursor);
}

static void delete_word_back(long cursor, Typed *typed)
{
    Range word = motion_word(current_text(), range_make(cursor, cursor), WORD_START_PREV, false, 1);
    typed->start = range_from(word);
}

static void delete_word_ahead(long cursor, Typed *typed)
{
    Range word = motion_word(current_text(), range_make(cursor, cursor), WORD_END_NEXT, false, 1);
    typed->end = range_to(word);
}

static void delete_to_line_start(long cursor, Typed *typed)
{
    Text *t = current_text();
    long line = text_line_of(t, cursor);
    long start = text_line_start(t, line), solid = first_nonblank(t, line);
    if (cursor == start)
        typed->start = text_prev(t, cursor);
    else
        typed->start = solid < cursor ? solid : start;
}

static void delete_to_line_end(long cursor, Typed *typed)
{
    long end = text_line_end(current_text(), text_line_of(current_text(), cursor));
    typed->end = cursor == end ? text_next(current_text(), cursor) : end;
}

// ---- Registers

static const Values *inserted_values;
static long inserted_so_far;

static void insert_value(long cursor, Typed *typed)
{
    (void)cursor;
    long len, last = values_count(inserted_values) - 1;
    const char *value = values_get(inserted_values, inserted_so_far < last ? inserted_so_far : last, &len);
    inserted_so_far++;
    buf_add(&typed->text, value, len);
    typed->caret = len;
}

static void insert_from_register(int key)
{
    inserted_values = register_get(key);
    inserted_so_far = 0;
    if (key < 256 && values_count(inserted_values) > 0)
        at_each_cursor(insert_value);
}

static void ask_register_to_insert(void)
{
    ed.on_key = insert_from_register;
}

// ---- Insert mode's keys

static const struct {
    int key;
    void (*run)(void);
    void (*plan)(long cursor, Typed *typed);
} insert_keys[] = {
    {KEY_ESC, leave_insert_mode, 0},
    {KEY_ENTER, 0, new_line},
    {CTRL('j'), 0, new_line},
    {KEY_TAB, 0, type_tab},
    {KEY_BACKSPACE, 0, delete_back},
    {KEY_SHIFT | KEY_BACKSPACE, 0, delete_back},
    {CTRL('h'), 0, delete_back},
    {KEY_DELETE, 0, delete_ahead},
    {CTRL('d'), 0, delete_ahead},
    {CTRL('w'), 0, delete_word_back},
    {ALT(KEY_BACKSPACE), 0, delete_word_back},
    {ALT('d'), 0, delete_word_ahead},
    {ALT(KEY_DELETE), 0, delete_word_ahead},
    {CTRL('u'), 0, delete_to_line_start},
    {CTRL('k'), 0, delete_to_line_end},
    {CTRL('r'), ask_register_to_insert, 0},
    {KEY_LEFT, move_left, 0},
    {KEY_RIGHT, move_right, 0},
    {KEY_UP, move_up, 0},
    {KEY_DOWN, move_down, 0},
    {KEY_PAGE_UP, page_up, 0},
    {KEY_PAGE_DOWN, page_down, 0},
    {KEY_HOME, goto_line_start, 0},
    {KEY_END, insert_at_line_end, 0},
};

// Will a new line here get an indent of our own making, with nothing after it?
static bool will_make_indent(void)
{
    Text *t = current_text();
    long cursor = range_cursor(t, selection_primary(&ed.view->selection));
    int next = text_at(t, cursor);
    bool in_pair = next > 0 && closer_of(text_at(t, cursor - 1)) == next;
    bool only_blanks_before = first_nonblank(t, text_line_of(t, cursor)) >= cursor;
    return ed.view->selection.count == 1 && !in_pair && !only_blanks_before;
}

static void run_insert_key(int key)
{
    ed.count = 0;
    bool makes_indent = will_make_indent();
    for (unsigned i = 0; i < sizeof insert_keys / sizeof *insert_keys; i++) {
        if (insert_keys[i].key != key)
            continue;
        if (insert_keys[i].plan)
            at_each_cursor(insert_keys[i].plan);
        else
            insert_keys[i].run();
        ed.fresh_indent = insert_keys[i].plan == new_line && makes_indent;
        return;
    }
    if (key == CTRL('s')) {
        document_commit(ed.view);
        return;
    }
    if (key < ' ' || key > 255)
        return;
    typed_char = key;
    ed.fresh_indent = false;
    at_each_cursor(type_char);
}

void insert_key(int key)
{
    buf_add(&ed.insert_keys, &key, sizeof key);
    run_insert_key(key);
}

// ---- Doing it again

void repeat_last_insert(void)
{
    if (!ed.insert_entry || ed.insert_keys.failed)
        return;
    const int *keys = (const int *)ed.insert_keys.data;
    long key_count = ed.insert_keys.len / (long)sizeof *keys;
    long times = repeat_count();
    for (; times > 0; times--) {
        ed.count = 0;
        ed.insert_entry();
        for (long i = 0; i < key_count; i++) {
            if (ed.on_key) {
                void (*on_key)(int) = ed.on_key;
                ed.on_key = NULL;
                on_key(keys[i]);
            } else {
                run_insert_key(keys[i]);
            }
        }
        if (ed.mode == MODE_INSERT)
            leave_insert_mode();
    }
}

void record_macro(void)
{
    if (!ed.macro_register) {
        ed.macro_register = ed.chosen_register ? ed.chosen_register : MACRO_REGISTER;
        buf_clear(&ed.macro_keys);
        show_status("Recording to register [%c]", ed.macro_register);
        return;
    }
    Values macro = {0};
    values_add(&macro, ed.macro_keys.data, ed.macro_keys.len - 1); // not the Q that ended it
    bool kept = !ed.macro_keys.failed && register_set(ed.macro_register, &macro);
    if (kept)
        show_status("Recorded to register [%c]", ed.macro_register);
    else
        show_error("Out of memory");
    ed.macro_register = 0;
}

void replay_macro(void)
{
    int name = ed.chosen_register ? ed.chosen_register : MACRO_REGISTER;
    const Values *values = register_get(name);
    if (values_count(values) == 0) {
        show_error("Register [%c] empty", name);
        return;
    }
    if (ed.replaying[name]) {
        show_error("Cannot replay from register [%c] because already replaying from same register", name);
        return;
    }
    long len;
    const char *first = values_get(values, 0, &len);
    Buf keys = {0};
    buf_add(&keys, first, len);
    long times = repeat_count();
    ed.replaying[name] = true;
    ed.count = 0;
    ed.chosen_register = 0;
    for (; times > 0 && !keys.failed; times--) {
        const char *next = buf_string(&keys);
        for (int key; (key = key_read(&next));)
            editor_key(key);
    }
    ed.replaying[name] = false;
    buf_free(&keys);
}
