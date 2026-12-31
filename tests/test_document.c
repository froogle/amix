// Text, edits and undo.
#include <stdlib.h>
#include <string.h>

#include "document.h"
#include "harness.h"

static Document doc;
static View view;

static void open_text(const char *text)
{
    memset(&view, 0, sizeof view);
    check(document_init(&doc, text, strlen(text)));
    check(view_attach(&view, &doc));
}

static void close_text(void)
{
    view_detach(&view);
    document_free(&doc);
}

static const char *all_text(void)
{
    static char text[4096];
    long len = text_len(&doc.text);
    text_copy(&doc.text, 0, len, text);
    text[len] = '\0';
    return text;
}

static bool replace(long start, long end, const char *with)
{
    EditList list = {0};
    edit_add(&list, start, end, with, strlen(with));
    bool ok = document_change(&view, &list, NULL);
    edit_free(&list);
    return ok;
}

static void replace_step(long start, long end, const char *with)
{
    check(replace(start, end, with));
    document_commit(&view);
}

static void lines_are_found(void)
{
    open_text("");
    check(text_line_count(&doc.text) == 1);
    check(text_line_end(&doc.text, 0) == 0);
    close_text();

    open_text("ab\r\ncd\n\nlast");
    Text *t = &doc.text;
    check(text_line_count(t) == 4);
    check(text_line_start(t, 1) == 4 && text_line_end(t, 0) == 2);
    check(text_line_start(t, 2) == 7 && text_line_end(t, 2) == 7);
    check(text_line_of(t, 6) == 1 && text_line_of(t, 7) == 2 && text_line_of(t, 12) == 3);
    check(text_next(t, 2) == 4 && text_prev(t, 4) == 2);
    close_text();
}

static void many_edits_are_one_step(void)
{
    open_text("one two three");
    EditList list = {0};
    edit_add(&list, 0, 3, "1", 1);
    edit_add(&list, 4, 7, "second", 6);
    edit_add(&list, 13, 13, "!\n", 2);
    check(document_change(&view, &list, NULL));
    edit_free(&list);
    check_text(all_text(), "1 second three!\n");
    check(document_undo(&view));
    check_text(all_text(), "one two three");
    check(!document_undo(&view));
    check(document_redo(&view));
    check_text(all_text(), "1 second three!\n");
    check(!document_redo(&view));
    close_text();
}

static void undo_keeps_other_branches(void)
{
    open_text("");
    replace_step(0, 0, "a");
    replace_step(1, 1, "b");
    check(document_undo(&view));
    replace_step(1, 1, "c");
    check_text(all_text(), "ac");
    check(document_earlier(&view, 1));
    check_text(all_text(), "ab");
    check(document_later(&view, 1));
    check_text(all_text(), "ac");
    check(document_earlier(&view, 99));
    check_text(all_text(), "");
    check(document_redo(&view) && document_redo(&view));
    check_text(all_text(), "ac");
    // Visiting the older branch doesn't change where redo goes.
    check(document_earlier(&view, 1) && document_undo(&view) && document_redo(&view));
    check_text(all_text(), "ac");
    close_text();
}

static void undo_restores_the_selection(void)
{
    open_text("one two");
    view.selection.ranges[0] = range_make(7, 4);
    replace_step(4, 7, "");
    check(document_undo(&view));
    check(view.selection.ranges[0].anchor == 7 && view.selection.ranges[0].head == 4);
    close_text();
}

static void other_views_move_with_the_text(void)
{
    open_text("one\ntwo\nthree\n");
    View other = {0};
    check(view_attach(&other, &doc));
    other.selection.ranges[0] = range_make(4, 7);
    other.top = 8;
    replace_step(0, 0, "zero\n");
    check(other.selection.ranges[0].anchor == 9 && other.selection.ranges[0].head == 12);
    check(other.top == 13);
    view_detach(&other);
    close_text();
}

static void modified_follows_undo(void)
{
    open_text("a");
    check(!document_is_modified(&doc));
    check(replace(0, 0, "b"));
    check(document_is_modified(&doc));
    document_commit(&view);
    document_mark_saved(&doc);
    check(!document_is_modified(&doc));
    check(document_undo(&view));
    check(document_is_modified(&doc));
    check(document_redo(&view));
    check(!document_is_modified(&doc));
    close_text();
}

static void history_stays_under_its_cap(void)
{
    open_text("");
    doc.history.max_bytes = 8000;
    document_mark_saved(&doc);
    for (int i = 0; i < 200; i++)
        replace_step(0, 0, "x");
    check(doc.history.bytes <= 8000);
    // Undo as far as it goes, then branch: everything newer must go first.
    while (document_undo(&view)) {
    }
    long oldest = text_len(&doc.text);
    check(oldest > 0);
    for (int i = 0; i < 200; i++)
        replace_step(0, 0, "y");
    check(doc.history.bytes <= 8000);
    check(document_is_modified(&doc));
    check(document_undo(&view));
    check(text_len(&doc.text) == oldest + 199);

    // A change bigger than the cap can still be undone.
    char big[4000];
    memset(big, 'z', sizeof big - 1);
    big[sizeof big - 1] = '\0';
    doc.history.max_bytes = 1000;
    replace_step(0, 0, big);
    check(document_undo(&view));
    check(text_len(&doc.text) == oldest + 199);
    close_text();
}

// ---- Random edits against a plain array

typedef struct {
    char text[3000];
} Model;

static void check_lines(void)
{
    const char *text = all_text();
    long line = 0;
    bool right = true;
    for (long i = 0; text[i]; i++) {
        right = right && text_line_of(&doc.text, i) == line;
        if (text[i] == '\n')
            right = right && text_line_start(&doc.text, ++line) == i + 1;
    }
    check(right && text_line_count(&doc.text) == line + 1);
}

static void model_edit(Model *m, const EditList *list)
{
    Model next = {""};
    long from = 0;
    for (long i = 0; i < list->count; i++) {
        const Edit *e = &list->edits[i];
        strncat(next.text, m->text + from, e->start - from);
        if (e->new_len > 0)
            strncat(next.text, list->inserted.data + e->new_at, e->new_len);
        from = e->end;
    }
    strcat(next.text, m->text + from);
    *m = next;
}

static void random_edits(EditList *list, long len)
{
    static const char *const pieces[] = {"", "x", "\n", "\r\n", "word\nand\nmore", "long enough to matter"};
    long at = 0;
    for (long i = pick(4) + 1; i > 0 && at <= len; i--) {
        long start = at + pick(len - at + 1);
        long end = start + pick(len - start + 1) / 3;
        const char *with = pieces[len > 1500 ? 0 : pick(6)];
        edit_add(list, start, end, with, strlen(with));
        at = end + 1;
    }
}

// Where a position goes, worked out the slow and obvious way.
typedef struct {
    long start[4], old_len[4], new_len[4];
    int count;
} Shape;

static long carried(const Shape *s, long pos, bool after)
{
    long moved = 0;
    for (int i = 0; i < s->count; i++) {
        long start = s->start[i], end = start + s->old_len[i];
        bool inside = pos > start && pos < end;
        if (inside)
            return start + moved + (after ? s->new_len[i] : 0);
        bool passed = pos >= end && (pos > start || s->old_len[i] == 0);
        if (passed && (pos > start || after))
            moved += s->new_len[i] - s->old_len[i];
    }
    return pos + moved;
}

static Shape shape_of(const EditList *list)
{
    Shape s = {.count = list->count};
    for (int i = 0; i < s.count; i++) {
        s.start[i] = list->edits[i].start;
        s.old_len[i] = list->edits[i].end - list->edits[i].start;
        s.new_len[i] = list->edits[i].new_len;
    }
    return s;
}

static Shape reversed(const Shape *s)
{
    Shape back = {.count = s->count};
    long moved = 0;
    for (int i = 0; i < s->count; i++) {
        back.start[i] = s->start[i] + moved;
        back.old_len[i] = s->new_len[i];
        back.new_len[i] = s->old_len[i];
        moved += s->new_len[i] - s->old_len[i];
    }
    return back;
}

static View other;
static Jump *jump;

static void place_other_view(void)
{
    long len = text_len(&doc.text);
    long a = pick(len + 1), b = pick(len + 1);
    other.selection.count = 1;
    other.selection.primary = 0;
    other.selection.ranges[0] = range_make(a, b);
    selection_tidy(&other.selection, &doc.text);
    jump->selection.ranges[0] = range_make(a < b ? a : b, a < b ? b : a);
    other.top = a;
}

static Range carried_range(const Shape *shapes, int count, Range r)
{
    long from = range_from(r), to = range_to(r);
    for (int i = 0; i < count; i++) {
        from = carried(&shapes[i], from, true);
        to = carried(&shapes[i], to, false);
        if (to < from)
            to = from;
    }
    return range_facing(from, to, r);
}

static void check_other_view(Range jump_was, long top, const Shape *shapes, int count)
{
    Range moved = carried_range(shapes, count, jump_was), now = jump->selection.ranges[0];
    check(now.anchor == moved.anchor && now.head == moved.head);
    for (int i = 0; i < count; i++)
        top = carried(&shapes[i], top, false);
    check(other.top == top);
}

// Run a step with memory failing somewhere. If it fails nothing may have
// changed, and it must work the second time.
static void try_twice(bool (*step)(void))
{
    char before[4096];
    strcpy(before, all_text());
    long lines = text_line_count(&doc.text), revision = doc.history.current;
    Range range = view.selection.ranges[0];
    mem_fail_at = pick(6);
    bool ok = step();
    mem_fail_at = 0;
    if (ok)
        return;
    check_text(all_text(), before);
    check(lines == text_line_count(&doc.text) && revision == doc.history.current);
    check(range.anchor == view.selection.ranges[0].anchor && range.head == view.selection.ranges[0].head);
    check(step());
}

static EditList next_edits;

static bool make_next_edits(void)
{
    return document_change(&view, &next_edits, NULL);
}

static bool undo(void)
{
    return document_undo(&view);
}

static bool redo(void)
{
    return document_redo(&view);
}

static void check_find(void)
{
    const char *text = all_text();
    long len = text_len(&doc.text), pos = pick(len + 1), end = pick(len + 2) - 1;
    bool wanted[256] = {false};
    wanted['\n'] = wanted['a' + pick(26)] = true;
    long want = -1;
    for (long i = pos; i != end && want < 0; i += pos < end ? 1 : -1)
        if (i < len && wanted[(unsigned char)text[i]])
            want = i;
    check(text_find(&doc.text, pos < len || pos < end ? pos : len - 1, end, wanted) == want || len == 0);
}

#define ROUNDS 60
#define CHANGES 3

static void random_edits_match_a_plain_array(void)
{
    static Model past[ROUNDS + 1];
    static Shape shapes[ROUNDS + 1][CHANGES];
    open_text("start\nhere\n");
    memset(&other, 0, sizeof other);
    check(view_attach(&other, &doc));
    jump = jump_new(&doc, &other.selection);
    strcpy(past[0].text, "start\nhere\n");
    for (int i = 1; i <= ROUNDS; i++) {
        past[i] = past[i - 1];
        place_other_view();
        Range jump_was = jump->selection.ranges[0];
        long top = other.top;
        for (int change = 0; change < CHANGES; change++) {
            random_edits(&next_edits, text_len(&doc.text));
            shapes[i][change] = shape_of(&next_edits);
            model_edit(&past[i], &next_edits);
            try_twice(make_next_edits);
            edit_free(&next_edits);
            check_text(all_text(), past[i].text);
            check_lines();
            check_find();
        }
        check_other_view(jump_was, top, shapes[i], CHANGES);
        document_commit(&view);
    }
    for (int i = ROUNDS; i > 0; i--) {
        place_other_view();
        Range jump_was = jump->selection.ranges[0];
        long top = other.top;
        try_twice(undo);
        check_text(all_text(), past[i - 1].text);
        check_lines();
        Shape back[CHANGES];
        for (int change = 0; change < CHANGES; change++)
            back[change] = reversed(&shapes[i][CHANGES - 1 - change]);
        check_other_view(jump_was, top, back, CHANGES);
    }
    for (int i = 1; i <= ROUNDS; i++) {
        try_twice(redo);
        check_text(all_text(), past[i].text);
    }
    jump_free(jump);
    view_detach(&other);
    close_text();
}

static void a_change_can_set_the_selection(void)
{
    open_text("one two");
    EditList list = {0};
    edit_add(&list, 0, 3, "", 0);
    Selection after = {0};
    selection_add(&after, range_make(4, 1));
    check(document_change(&view, &list, &after));
    edit_free(&list);
    document_commit(&view);
    check(view.selection.ranges[0].anchor == 4 && view.selection.ranges[0].head == 1);
    check(document_undo(&view) && document_redo(&view));
    check(view.selection.ranges[0].anchor == 4 && view.selection.ranges[0].head == 1);
    close_text();
}

static void overlapping_selections_merge(void)
{
    open_text("0123456789");
    Selection s = {0};
    selection_add(&s, range_make(6, 9));
    selection_add(&s, range_make(1, 4));
    selection_add(&s, range_make(3, 5));
    s.primary = 2;
    selection_tidy(&s, &doc.text);
    check(s.count == 2 && s.primary == 0);
    check(s.ranges[0].anchor == 1 && s.ranges[0].head == 5);
    s.count = 0;
    for (int i = 0; i < MAX_RANGES; i++)
        selection_add(&s, range_make(0, 1));
    check(!s.failed);
    selection_add(&s, range_make(0, 1));
    check(s.failed && s.count == MAX_RANGES);
    selection_free(&s);
    close_text();
}

static void columns_count_tabs(void)
{
    open_text("a\tbc\nxyz");
    Text *t = &doc.text;
    check(text_column(t, 2, 4) == 4 && text_column(t, 4, 4) == 6);
    check(text_column(t, 3, 4) == 5 && text_column(t, 1, 4) == 1);
    check(text_column(t, 7, 4) == 2 && text_column(t, 4, 4) == 6);
    check(text_column(t, 4, 8) == 10);
    check(replace(0, 0, "abcd"));
    check(text_column(t, 8, 4) == 10);
    close_text();
}

void tests(void)
{
    lines_are_found();
    columns_count_tabs();
    many_edits_are_one_step();
    undo_keeps_other_branches();
    undo_restores_the_selection();
    a_change_can_set_the_selection();
    overlapping_selections_merge();
    other_views_move_with_the_text();
    modified_follows_undo();
    history_stays_under_its_cap();
    random_edits_match_a_plain_array();
}
