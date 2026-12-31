// Commands that change text without insert mode.
#include <stdlib.h>
#include <string.h>

#include "commands.h"
#include "registers.h"

static const Selection *ranges_now(void)
{
    return &ed.view->selection;
}

static void copy_range(Buf *to, long from, long until)
{
    if (!buf_reserve(to, until - from))
        return;
    text_copy(current_text(), from, until - from, to->data + to->len);
    to->len += until - from;
}

// ---- Registers and yanking

void use_register(int key)
{
    if (key < 256)
        ed.chosen_register = key;
}

void select_register(void)
{
    ed.on_key = use_register;
}

static Values selected_text(void)
{
    Values values = {0};
    const Selection *s = ranges_now();
    for (long i = 0; i < s->count; i++) {
        copy_range(&values.text, range_from(s->ranges[i]), range_to(s->ranges[i]));
        buf_add(&values.ends, &values.text.len, sizeof(long));
    }
    return values;
}

static bool yank_selection(void)
{
    Values values = selected_text();
    if (register_set(current_register(), &values))
        return true;
    show_error("Out of memory");
    return false;
}

void yank(void)
{
    long count = ranges_now()->count;
    if (yank_selection())
        show_status("yanked %ld selection%s to register %c", count, count == 1 ? "" : "s", current_register());
    exit_select_mode();
}

// ---- Deleting

static bool delete_ranges(void)
{
    const Selection *s = ranges_now();
    EditList edits = {0};
    for (long i = 0; i < s->count; i++)
        edit_add(&edits, range_from(s->ranges[i]), range_to(s->ranges[i]), "", 0);
    return apply_edits(&edits, NULL);
}

void delete_selection_quietly(void)
{
    delete_ranges();
    exit_select_mode();
}

void delete_selection(void)
{
    if (yank_selection())
        delete_selection_quietly();
}

static bool only_whole_lines(void)
{
    Text *t = current_text();
    const Selection *s = ranges_now();
    for (long i = 0; i < s->count; i++) {
        long from = range_from(s->ranges[i]), to = range_to(s->ranges[i]);
        bool starts_line = from == 0 || text_at(t, from - 1) == '\n';
        bool ends_line = to > from && text_at(t, to - 1) == '\n';
        if (!starts_line || !ends_line)
            return false;
    }
    return true;
}

void change_selection_quietly(void)
{
    bool whole_lines = only_whole_lines();
    if (!delete_ranges())
        return;
    if (whole_lines)
        open_above();
    else
        enter_insert_mode();
}

void change_selection(void)
{
    if (yank_selection())
        change_selection_quietly();
}

// ---- Replacing text in place

// Give each range new text made from its old text, and select the result.
static void rewrite_ranges(bool (*rewrite)(const char *old, long len, Buf *to))
{
    const Selection *s = ranges_now();
    EditList edits = {0};
    Selection after = {.primary = s->primary};
    Buf old = {0}, fresh = {0};
    long moved = 0;
    for (long i = 0; i < s->count; i++) {
        long from = range_from(s->ranges[i]), to = range_to(s->ranges[i]);
        buf_clear(&old);
        buf_clear(&fresh);
        copy_range(&old, from, to);
        long new_len = to - from;
        if (old.len > 0 && rewrite(old.data, old.len, &fresh)) {
            edit_add(&edits, from, to, fresh.data, fresh.len);
            new_len = fresh.len;
        }
        edits.failed = edits.failed || old.failed || fresh.failed;
        selection_add(&after, range_facing(from + moved, from + moved + new_len, s->ranges[i]));
        moved += new_len - (to - from);
    }
    buf_free(&old);
    buf_free(&fresh);
    apply_edits(&edits, &after);
}

static int replacement;

static bool replace_chars(const char *old, long len, Buf *to)
{
    for (long i = 0; i < len; i++) {
        bool pair = old[i] == '\r' && i + 1 < len && old[i + 1] == '\n';
        if (!pair) // CR+LF counts as one character
            buf_add_char(to, replacement);
    }
    return true;
}

static void replace_with_typed(int key)
{
    if (key > 255)
        return;
    replacement = key == KEY_ENTER ? '\n' : key;
    rewrite_ranges(replace_chars);
    exit_select_mode();
}

void replace_with_char(void)
{
    ed.on_key = replace_with_typed;
}

static int lower(int c)
{
    bool capital = (c >= 'A' && c <= 'Z') || (c >= 0xc0 && c <= 0xde && c != 0xd7);
    return capital ? c + 32 : c;
}

static int upper(int c)
{
    bool small = (c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7);
    return small ? c - 32 : c;
}

static int switched(int c)
{
    return lower(c) != c ? lower(c) : upper(c);
}

static int (*change_case)(int c);

static bool recase(const char *old, long len, Buf *to)
{
    for (long i = 0; i < len; i++)
        buf_add_char(to, change_case((unsigned char)old[i]));
    return true;
}

static void change_every_case(int (*how)(int c))
{
    change_case = how;
    rewrite_ranges(recase);
    exit_select_mode();
}

void switch_case(void)
{
    change_every_case(switched);
}

void make_lowercase(void)
{
    change_every_case(lower);
}

void make_uppercase(void)
{
    change_every_case(upper);
}

// ---- Numbers

static long step_by;

static int base_of(const char *digits, long len)
{
    if (len < 3 || digits[0] != '0')
        return 10;
    int letter = lower(digits[1]);
    return letter == 'x' ? 16 : letter == 'o' ? 8 : letter == 'b' ? 2 : 10;
}

// Add step_by to a whole number, keeping its base, width and capitals.
static bool add_to_number(const char *old, long len, Buf *to)
{
    char text[40], *end;
    if (len >= (long)sizeof text)
        return false;
    memcpy(text, old, len);
    text[len] = '\0';
    bool negative = text[0] == '-';
    const char *digits = text + negative;
    int base = base_of(digits, len - negative);
    int prefix = base == 10 ? 0 : 2;
    if (char_kind(digits[prefix]) != CHAR_WORD || digits[prefix] == '_')
        return false;
    long long value = strtoll(digits + prefix, &end, base);
    if (*end)
        return false;
    value = (negative ? -value : value) + step_by;
    if (base != 10 && value < 0)
        value = 0;

    int width = len - negative - prefix;
    bool padded = base != 10 || digits[0] == '0';
    bool capitals = false;
    for (const char *p = digits + prefix; *p; p++)
        capitals = capitals || (*p >= 'A' && *p <= 'F');
    char reversed[70];
    int count = 0;
    unsigned long long rest = value < 0 ? -value : value;
    do
        reversed[count++] = (capitals ? "0123456789ABCDEF" : "0123456789abcdef")[rest % base];
    while (rest /= base);
    if (value < 0)
        buf_add_char(to, '-');
    buf_add(to, digits, prefix);
    for (int i = count; padded && i < width; i++)
        buf_add_char(to, '0');
    while (count > 0)
        buf_add_char(to, reversed[--count]);
    return true;
}

void increment(void)
{
    step_by = repeat_count();
    rewrite_ranges(add_to_number);
    exit_select_mode();
}

void decrement(void)
{
    step_by = -repeat_count();
    rewrite_ranges(add_to_number);
    exit_select_mode();
}

// ---- Pasting

static const Values *values_to_paste(void)
{
    const Values *values = register_get(current_register());
    if (values_count(values) > 0)
        return values;
    show_error("Register %c is empty", current_register());
    return NULL;
}

static const char *value_for(const Values *values, long range, long *len)
{
    long last = values_count(values) - 1;
    return values_get(values, range < last ? range : last, len);
}

static bool is_linewise(const Values *values)
{
    for (long i = 0; i < values_count(values); i++) {
        long len;
        const char *value = values_get(values, i, &len);
        if (len > 0 && value[len - 1] == '\n')
            return true;
    }
    return false;
}

static long paste_place(Range r, bool after, bool linewise)
{
    if (!linewise)
        return after ? range_to(r) : range_from(r);
    long first, last;
    range_lines(current_text(), r, &first, &last);
    return text_line_start(current_text(), after ? last + 1 : first);
}

static void paste(bool after)
{
    const Values *values = values_to_paste();
    if (!values)
        return;
    const Selection *s = ranges_now();
    bool linewise = is_linewise(values);
    EditList edits = {0};
    Selection pasted = {.primary = s->primary};
    long moved = 0;
    for (long i = 0; i < s->count; i++) {
        long len, place = paste_place(s->ranges[i], after, linewise);
        const char *value = value_for(values, i, &len);
        Buf repeated = {0};
        for (long n = repeat_count(); n > 0 && !repeated.failed; n--)
            buf_add(&repeated, value, len);
        edits.failed = edits.failed || repeated.failed;
        edit_add(&edits, place, place, repeated.data, repeated.len);
        selection_add(&pasted, range_facing(place + moved, place + moved + repeated.len, s->ranges[i]));
        moved += repeated.len;
        buf_free(&repeated);
    }
    bool select_it = ed.mode == MODE_NORMAL;
    apply_edits(&edits, select_it ? &pasted : NULL);
    selection_free(&pasted);
}

void paste_after(void)
{
    paste(true);
    exit_select_mode();
}

void paste_before(void)
{
    paste(false);
    exit_select_mode();
}

static const Values *replacements;
static long replaced;

static bool take_replacement(const char *old, long len, Buf *to)
{
    (void)old;
    (void)len;
    long value_len;
    const char *value = value_for(replacements, replaced++, &value_len);
    for (long n = repeat_count(); n > 0 && !to->failed; n--)
        buf_add(to, value, value_len);
    return true;
}

void replace_with_yanked(void)
{
    replacements = values_to_paste();
    replaced = 0;
    if (replacements)
        rewrite_ranges(take_replacement);
    exit_select_mode();
}

static void rotate_contents(long by)
{
    Values values = selected_text(), turned = {0};
    long count = ranges_now()->count;
    for (long i = 0; i < count && !values.text.failed && !values.ends.failed; i++) {
        long len;
        const char *value = values_get(&values, ((i - by) % count + count) % count, &len);
        values_add(&turned, value, len);
    }
    if (values_count(&turned) == count && !turned.text.failed) {
        replacements = &turned;
        replaced = 0;
        ed.count = 0;
        rewrite_ranges(take_replacement);
        ed.view->selection.primary = ((ranges_now()->primary + by) % count + count) % count;
    }
    values_free(&values);
    values_free(&turned);
}

void rotate_contents_forward(void)
{
    rotate_contents(repeat_count());
}

void rotate_contents_backward(void)
{
    rotate_contents(-repeat_count());
}

// ---- Whole lines

// Call `visit` once for every line that a range touches.
static void each_line(void (*visit)(EditList *edits, long line), EditList *edits)
{
    const Selection *s = ranges_now();
    long done = -1;
    for (long i = 0; i < s->count; i++) {
        long first, last;
        range_lines(current_text(), s->ranges[i], &first, &last);
        for (long line = first > done ? first : done + 1; line <= last; line++)
            visit(edits, line);
        if (last > done)
            done = last;
    }
}

static bool is_empty_line(long line)
{
    return first_nonblank(current_text(), line) == text_line_end(current_text(), line);
}

static void indent_line(EditList *edits, long line)
{
    if (is_empty_line(line))
        return;
    const Document *doc = ed.view->doc;
    Buf unit = {0};
    long count = repeat_count() * (doc->indent_with_tabs ? 1 : doc->indent_width);
    for (; count > 0; count--)
        buf_add_char(&unit, doc->indent_with_tabs ? '\t' : ' ');
    long start = text_line_start(current_text(), line);
    edit_add(edits, start, start, unit.data, unit.len);
    buf_free(&unit);
}

static void unindent_line(EditList *edits, long line)
{
    long start = text_line_start(current_text(), line), end = start;
    long wanted = repeat_count() * (ed.view->doc->indent_with_tabs ? ed.view->doc->tab_width : ed.view->doc->indent_width);
    for (long column = 0; column < wanted; end++) {
        int c = text_at(current_text(), end);
        if (c != ' ' && c != '\t')
            break;
        column += c == '\t' ? ed.view->doc->tab_width - column % ed.view->doc->tab_width : 1;
    }
    if (end > start)
        edit_add(edits, start, end, "", 0);
}

void indent_lines(void)
{
    EditList edits = {0};
    each_line(indent_line, &edits);
    apply_edits(&edits, NULL);
    exit_select_mode();
}

void unindent_lines(void)
{
    EditList edits = {0};
    each_line(unindent_line, &edits);
    apply_edits(&edits, NULL);
    exit_select_mode();
}

static void join(bool select_spaces)
{
    Text *t = current_text();
    const Selection *s = ranges_now();
    EditList edits = {0};
    Selection spaces = {0};
    long moved = 0, done = -1;
    for (long i = 0; i < s->count; i++) {
        long first, last;
        range_lines(t, s->ranges[i], &first, &last);
        if (last == first)
            last++;
        for (long line = first > done ? first : done; line < last && line + 1 < text_line_count(t); line++) {
            long from = text_line_end(t, line), to = first_nonblank(t, line + 1);
            if (to == text_len(t))
                to = text_line_start(t, line + 1); // as Helix: blanks at the very end stay
            bool nothing_there = to == text_line_end(t, line + 1);
            edit_add(&edits, from, to, " ", nothing_there ? 0 : 1);
            if (!nothing_there)
                selection_add(&spaces, range_make(from + moved, from + moved + 1));
            moved += (nothing_there ? 0 : 1) - (to - from);
            done = line + 1;
        }
    }
    if (edits.count > 0)
        apply_edits(&edits, select_spaces && spaces.count > 0 ? &spaces : NULL);
    selection_free(&spaces);
    exit_select_mode();
}

void join_lines(void)
{
    join(false);
}

void join_lines_and_select(void)
{
    join(true);
}

// ---- Comments

static bool starts_with_comment(long pos, const char *mark)
{
    for (; *mark; mark++, pos++)
        if (text_at(current_text(), pos) != *mark)
            return false;
    return true;
}

static bool all_commented;
static long comment_column;

static void look_for_comment(EditList *edits, long line)
{
    (void)edits;
    if (is_empty_line(line))
        return;
    long pos = first_nonblank(current_text(), line);
    long column = pos - text_line_start(current_text(), line);
    if (comment_column < 0 || column < comment_column)
        comment_column = column;
    all_commented = all_commented && starts_with_comment(pos, ed.view->doc->language->comment);
}

static void add_comment(EditList *edits, long line)
{
    if (is_empty_line(line))
        return;
    long pos = text_line_start(current_text(), line) + comment_column;
    char mark[8];
    strcpy(mark, ed.view->doc->language->comment);
    strcat(mark, " ");
    edit_add(edits, pos, pos, mark, strlen(mark));
}

static void remove_comment(EditList *edits, long line)
{
    if (is_empty_line(line))
        return;
    long pos = first_nonblank(current_text(), line);
    long end = pos + strlen(ed.view->doc->language->comment);
    edit_add(edits, pos, text_at(current_text(), end) == ' ' ? end + 1 : end, "", 0);
}

void toggle_comments(void)
{
    if (!ed.view->doc->language->comment) {
        show_error("No comment style is known for this file");
        return;
    }
    all_commented = true;
    comment_column = -1;
    each_line(look_for_comment, NULL);
    EditList edits = {0};
    each_line(all_commented ? remove_comment : add_comment, &edits);
    apply_edits(&edits, NULL);
    exit_select_mode();
}

// ---- Aligning

// Selections on one line are columns. Pad each so its cursor lines up with
// the same column on the other lines.
void align_selections(void)
{
    Text *t = current_text();
    const Selection *s = ranges_now();
    Buf pads = {0};
    long none = 0;
    for (long i = 0; i < s->count; i++)
        buf_add(&pads, &none, sizeof none);
    if (pads.failed) {
        buf_free(&pads);
        show_error("Out of memory");
        return;
    }
    long *pad = (long *)pads.data;
    bool more = true;
    for (long nth = 0; more; nth++) {
        // First find the furthest nth column, then push the others out to it.
        long furthest = 0;
        more = false;
        for (int pass = 0; pass < 2; pass++) {
            long line = -1, seen = 0, pushed = 0;
            for (long i = 0; i < s->count; i++) {
                long head = range_cursor(t, s->ranges[i]), here = text_line_of(t, head);
                if (here != line)
                    seen = pushed = 0;
                line = here;
                long column = text_column(t, head, ed.view->doc->tab_width) + pushed;
                pushed += pad[i];
                if (seen++ != nth)
                    continue;
                more = true;
                if (pass == 0 && column > furthest)
                    furthest = column;
                if (pass == 1)
                    pad[i] = furthest - column;
            }
        }
    }
    EditList edits = {0};
    for (long i = 0; i < s->count; i++) {
        Buf blanks = {0};
        while (blanks.len < pad[i] && !blanks.failed)
            buf_add_char(&blanks, ' ');
        edits.failed = edits.failed || blanks.failed;
        if (blanks.len > 0)
            edit_add(&edits, range_from(s->ranges[i]), range_from(s->ranges[i]), blanks.data, blanks.len);
        buf_free(&blanks);
    }
    buf_free(&pads);
    apply_edits(&edits, NULL);
    exit_select_mode();
}

// ---- History

void undo(void)
{
    for (long n = repeat_count(); n > 0; n--)
        if (!document_undo(ed.view)) {
            show_status("Already at oldest change");
            return;
        }
}

void redo(void)
{
    for (long n = repeat_count(); n > 0; n--)
        if (!document_redo(ed.view)) {
            show_status("Already at newest change");
            return;
        }
}

void earlier(void)
{
    if (!document_earlier(ed.view, repeat_count()))
        show_status("Already at oldest change");
}

void later(void)
{
    if (!document_later(ed.view, repeat_count()))
        show_status("Already at newest change");
}
