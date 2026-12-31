#include "document.h"
#include "app.h"

#include <string.h>

// ---- Edit lists

void edit_add(EditList *list, long start, long end, const char *new_text, long new_len)
{
    if (list->failed)
        return;
    if (list->count == list->cap) {
        long cap = list->cap * 2 + 1;
        Edit *edits = mem_resize(list->edits, cap * sizeof *edits);
        if (!edits) {
            list->failed = true;
            return;
        }
        list->edits = edits;
        list->cap = cap;
    }
    list->edits[list->count++] = (Edit){start, end, list->inserted.len, new_len};
    buf_add(&list->inserted, new_text, new_len);
    list->failed = list->inserted.failed;
}

void edit_free(EditList *list)
{
    mem_free(list->edits);
    buf_free(&list->inserted);
    memset(list, 0, sizeof *list);
}

// ---- Steps: one change, as kept in the history
//
// A step is a header, one Piece per edit, all the old text, all the new text,
// and padding so the next step starts on a whole word.

typedef struct {
    long size;    // of the whole step
    long previous_size; // of the step before it, to walk backwards
    long pieces;
    long old_total, new_total;
} StepHeader;

typedef struct {
    long start; // before the change
    long old_len, new_len;
} Piece;

typedef struct {
    StepHeader head;
    const Piece *pieces;
    const char *old_text, *new_text;
} Step;

static long round_up(long size)
{
    return (size + 7) & ~7L;
}

static Step step_at(const Buf *steps, long offset)
{
    Step s;
    const char *p = steps->data + offset;
    memcpy(&s.head, p, sizeof s.head);
    s.pieces = (const Piece *)(p + sizeof s.head);
    s.old_text = (const char *)(s.pieces + s.head.pieces);
    s.new_text = s.old_text + s.head.old_total;
    return s;
}

static bool step_reserve(Buf *steps, const EditList *list, long old_total)
{
    long size = sizeof(StepHeader) + list->count * sizeof(Piece) + old_total + list->inserted.len;
    return buf_reserve(steps, round_up(size));
}

static Step step_write(Buf *steps, const EditList *list, const Text *t, long old_total, long previous_size)
{
    long offset = steps->len;
    StepHeader head = {0, previous_size, list->count, old_total, list->inserted.len};
    head.size = round_up(sizeof head + list->count * sizeof(Piece) + old_total + list->inserted.len);

    char *to = steps->data + offset;
    memcpy(to, &head, sizeof head);
    to += sizeof head;
    for (long i = 0; i < list->count; i++) {
        const Edit *e = &list->edits[i];
        Piece piece = {e->start, e->end - e->start, e->new_len};
        memcpy(to, &piece, sizeof piece);
        to += sizeof piece;
    }
    for (long i = 0; i < list->count; i++) {
        const Edit *e = &list->edits[i];
        text_copy(t, e->start, e->end - e->start, to);
        to += e->end - e->start;
    }
    if (list->inserted.len)
        memcpy(to, list->inserted.data, list->inserted.len);
    steps->len += head.size;
    return step_at(steps, offset);
}

// ---- Carrying positions through a step

// What a step does at one place, in the direction it is being run.
typedef struct {
    long at;    // in the text before this run of the step
    long gone;
    long added;
} Change;

// `moved` is how far the pieces before this one have shifted the text.
static Change change_at(const Step *s, long i, bool undo, long moved)
{
    const Piece *p = &s->pieces[i];
    if (undo)
        return (Change){p->start - moved, p->new_len, p->old_len};
    return (Change){p->start, p->old_len, p->new_len};
}

typedef struct {
    const Step *step;
    bool undo;
    long i, moved;
} Carrier;

// Where pos ends up. Ask for positions in rising order. A position at an
// insertion stays before it, unless `after` is set.
static long carry(Carrier *c, long pos, bool after)
{
    while (c->i < c->step->head.pieces) {
        Change change = change_at(c->step, c->i, c->undo, c->moved);
        long end = change.at + change.gone;
        if (pos < end || (pos == end && change.gone == 0 && !after)) {
            if (pos <= change.at)
                break;
            return change.at + c->moved + (after ? change.added : 0);
        }
        c->moved += change.added - change.gone;
        c->i++;
    }
    return pos + c->moved;
}

static long carry_one(const Step *s, bool undo, long pos)
{
    Carrier c = {s, undo, 0, 0};
    return carry(&c, pos, false);
}

static Range carry_range(Carrier *c, Range r)
{
    long from = carry(c, range_from(r), true);
    long to = carry(c, range_to(r), false);
    if (to < from)
        to = from;
    return range_facing(from, to, r);
}

static void carry_selection(Selection *selection, const Step *s, bool undo)
{
    Carrier c = {s, undo, 0, 0};
    for (long i = 0; i < selection->count; i++)
        selection->ranges[i] = carry_range(&c, selection->ranges[i]);
}

// ---- Running a step

// The text must have room already.
static void step_run(Document *doc, const Step *s, bool undo)
{
    if (s->head.pieces == 0)
        return;
    const char *put_in = undo ? s->old_text : s->new_text;
    long moved = 0;
    for (long i = 0; i < s->head.pieces; i++) {
        Change change = change_at(s, i, undo, moved);
        text_replace(&doc->text, change.at + moved, change.gone, put_in, change.added);
        put_in += change.added;
        moved += change.added - change.gone;
    }
    for (View *view = doc->views; view; view = view->next_on_doc) {
        carry_selection(&view->selection, s, undo);
        view->top = carry_one(s, undo, view->top);
    }
    for (Jump *jump = doc->jumps; jump; jump = jump->next_on_doc)
        carry_selection(&jump->selection, s, undo);
}

static void tidy_views(Document *doc)
{
    for (View *view = doc->views; view; view = view->next_on_doc)
        selection_tidy(&view->selection, &doc->text);
}

// ---- History

static long revision_size(const Revision *r)
{
    long ranges = r->before.cap + r->after.cap;
    return sizeof *r + r->steps.cap + ranges * (long)sizeof(Range);
}

static void revision_free(Revision *r)
{
    buf_free(&r->steps);
    selection_free(&r->before);
    selection_free(&r->after);
}

#define DROPPED (-1)

static void drop_revision(History *h, Revision *r)
{
    h->bytes -= revision_size(r);
    revision_free(r);
    r->moved_to = DROPPED;
}

static long moved(const History *h, long index)
{
    return index < 0 ? -1 : h->revisions[index].moved_to;
}

static void close_the_gaps(History *h)
{
    long kept = 0;
    for (long i = 0; i < h->count; i++)
        if (h->revisions[i].moved_to != DROPPED)
            h->revisions[i].moved_to = kept++;
    for (long i = 0; i < h->count; i++) {
        h->revisions[i].parent = moved(h, h->revisions[i].parent);
        h->revisions[i].redo = moved(h, h->revisions[i].redo);
    }
    h->current = moved(h, h->current);
    for (long i = 0; i < h->count; i++)
        if (h->revisions[i].moved_to != DROPPED)
            h->revisions[h->revisions[i].moved_to] = h->revisions[i];
    h->count = kept;
    for (long i = 0; i < kept; i++)
        h->revisions[i].moved_to = 0;
}

// Called straight after a new revision, so the current one is the newest.
// Goes well below the cap, so that it isn't needed again at the next edit.
static void trim_history(History *h)
{
    if (h->bytes <= h->max_bytes)
        return;
    long goal = h->max_bytes / 4 * 3;
    // Side branches first. Children come after their parents, so going down
    // never leaves one without its parent.
    long on_path = h->current;
    for (long i = h->count - 1; i >= 0 && h->bytes > goal; i--) {
        if (i == on_path)
            on_path = h->revisions[i].parent;
        else
            drop_revision(h, &h->revisions[i]);
    }
    // If that wasn't enough, one line is left. Cut it off at its old end.
    Revision *first = &h->revisions[0];
    for (long i = 1; i < h->current && h->bytes > goal; i++) {
        if (h->revisions[i].moved_to == DROPPED)
            continue;
        drop_revision(h, first);
        first = &h->revisions[i];
        h->bytes -= first->steps.cap;
        buf_free(&first->steps);
    }
    close_the_gaps(h);
}

static bool open_revision(History *h, const Selection *before)
{
    if (h->pending)
        return true;
    if (h->count == h->cap) {
        long cap = h->cap * 2 + 8;
        Revision *revisions = mem_resize(h->revisions, cap * sizeof *revisions);
        if (!revisions)
            return false;
        h->revisions = revisions;
        h->cap = cap;
    }
    Revision fresh = {0};
    if (!selection_copy(&fresh.before, before))
        return false;
    h->open = fresh;
    h->pending = true;
    return true;
}

static void abandon_if_empty(History *h)
{
    if (h->pending && h->open.steps.len == 0) {
        revision_free(&h->open);
        h->pending = false;
    }
}

void document_commit(View *view)
{
    History *h = &view->doc->history;
    if (!h->pending)
        return;
    Revision *r = &h->revisions[h->count];
    *r = h->open;
    r->id = h->next_id++;
    r->parent = h->current;
    r->redo = -1;
    selection_copy(&r->after, &view->selection); // without it, redo keeps the moved selection
    h->revisions[h->current].redo = h->count;
    h->current = h->count++;
    h->bytes += revision_size(r);
    h->pending = false;
    trim_history(h);
}

// The piece that the primary selection was on, or else the first.
static const Piece *main_piece(const Step *s, const Selection *before)
{
    Range primary = before->count ? selection_primary(before) : range_make(0, 0);
    for (long i = 0; i < s->head.pieces; i++) {
        const Piece *p = &s->pieces[i];
        bool touches = p->start == range_from(primary) || (p->start + p->old_len > range_from(primary) && range_to(primary) > p->start);
        if (touches)
            return p;
    }
    return &s->pieces[0];
}

long document_last_change(const Document *doc)
{
    const Revision *r = &doc->history.revisions[doc->history.current];
    if (r->steps.len == 0)
        return -1;
    Step s = step_at(&r->steps, 0);
    if (s.head.pieces == 0)
        return -1;
    const Piece *piece = main_piece(&s, &r->before);
    long pos = piece->start + piece->old_len;
    for (long offset = 0; offset < r->steps.len; offset += s.head.size) {
        s = step_at(&r->steps, offset);
        Carrier c = {&s, false, 0, 0};
        pos = carry(&c, pos, true);
    }
    return pos;
}

static void show_selection(View *view, const Selection *kept)
{
    Selection copy;
    if (kept->count == 0 || !selection_copy(&copy, kept))
        return;
    selection_free(&view->selection);
    view->selection = copy;
}

// The room every step of this revision will need, whichever way it is run.
static bool reserve_for_revision(Text *t, const Buf *steps, bool undo)
{
    long bytes = 0, lines = 0;
    for (long offset = 0; offset < steps->len;) {
        Step s = step_at(steps, offset);
        long total = undo ? s.head.old_total : s.head.new_total;
        bytes += total;
        lines += count_newlines(undo ? s.old_text : s.new_text, total);
        offset += s.head.size;
    }
    return text_reserve(t, bytes, lines);
}

static bool leave_revision(View *view)
{
    Document *doc = view->doc;
    History *h = &doc->history;
    Revision *r = &h->revisions[h->current];
    if (r->parent < 0 || !reserve_for_revision(&doc->text, &r->steps, true))
        return false;
    for (long offset = r->last_step;;) {
        Step s = step_at(&r->steps, offset);
        step_run(doc, &s, true);
        if (offset == 0)
            break;
        offset -= s.head.previous_size;
    }
    show_selection(view, &r->before);
    h->current = r->parent;
    return true;
}

static bool enter_revision(View *view, long index)
{
    Document *doc = view->doc;
    History *h = &doc->history;
    Revision *r = &h->revisions[index];
    if (!reserve_for_revision(&doc->text, &r->steps, false))
        return false;
    for (long offset = 0; offset < r->steps.len;) {
        Step s = step_at(&r->steps, offset);
        step_run(doc, &s, false);
        offset += s.head.size;
    }
    show_selection(view, &r->after);
    h->current = index;
    return true;
}

bool document_undo(View *view)
{
    document_commit(view);
    bool moved = leave_revision(view);
    tidy_views(view->doc);
    return moved;
}

bool document_redo(View *view)
{
    document_commit(view);
    History *h = &view->doc->history;
    long child = h->revisions[h->current].redo;
    bool moved = child >= 0 && enter_revision(view, child);
    tidy_views(view->doc);
    return moved;
}

static bool go_to_revision(View *view, long target)
{
    History *h = &view->doc->history;
    bool moved = true;
    while (moved && h->current != target) {
        // Climb until the target is below us, then take the child on its path.
        long below = target;
        while (below > h->current && h->revisions[below].parent != h->current)
            below = h->revisions[below].parent;
        moved = below > h->current ? enter_revision(view, below) : leave_revision(view);
    }
    tidy_views(view->doc);
    return moved;
}

bool document_earlier(View *view, long steps)
{
    document_commit(view);
    long current = view->doc->history.current;
    if (current == 0)
        return false;
    return go_to_revision(view, steps > current ? 0 : current - steps);
}

bool document_later(View *view, long steps)
{
    document_commit(view);
    const History *h = &view->doc->history;
    long left = h->count - 1 - h->current;
    if (left == 0)
        return false;
    return go_to_revision(view, h->current + (steps > left ? left : steps));
}

bool document_is_modified(const Document *doc)
{
    const History *h = &doc->history;
    return h->pending || h->revisions[h->current].id != doc->saved_id;
}

void document_mark_saved(Document *doc)
{
    if (doc->views)
        document_commit(doc->views);
    doc->saved_id = doc->history.revisions[doc->history.current].id;
}

// ---- Changing

bool document_change(View *view, const EditList *list, Selection *after)
{
    Document *doc = view->doc;
    History *h = &doc->history;
    if (list->failed || (after && after->failed))
        return false;
    if (list->count == 0) {
        if (after) {
            selection_free(&view->selection);
            view->selection = *after;
            *after = (Selection){0};
            selection_tidy(&view->selection, &doc->text);
        }
        return true;
    }

    long old_total = 0;
    for (long i = 0; i < list->count; i++)
        old_total += list->edits[i].end - list->edits[i].start;
    long new_lines = count_newlines(list->inserted.data ? list->inserted.data : "", list->inserted.len);
    if (!text_reserve(&doc->text, list->inserted.len, new_lines))
        return false;
    if (!open_revision(h, &view->selection))
        return false;
    if (!step_reserve(&h->open.steps, list, old_total)) {
        h->open.steps.failed = false;
        abandon_if_empty(h);
        return false;
    }

    // Everything that could fail is behind us.
    Buf *steps = &h->open.steps;
    long previous_size = steps->len - h->open.last_step;
    h->open.last_step = steps->len;
    Step s = step_write(steps, list, &doc->text, old_total, previous_size);
    step_run(doc, &s, false);
    if (after) {
        selection_free(&view->selection);
        view->selection = *after;
        *after = (Selection){0};
    }
    tidy_views(doc);
    return true;
}

// ---- Opening and closing

long history_limit = 1024 * 1024L;

bool document_init(Document *doc, const char *data, long len)
{
    memset(doc, 0, sizeof *doc);
    History *h = &doc->history;
    h->revisions = mem_get(8 * sizeof *h->revisions);
    if (!h->revisions || !text_init(&doc->text, data, len)) {
        document_free(doc);
        return false;
    }
    document_set_language(doc, &language_text);
    doc->crlf = text_uses_crlf(&doc->text);
    h->cap = 8;
    h->count = 1;
    h->next_id = 1;
    h->max_bytes = history_limit;
    h->revisions[0] = (Revision){.parent = -1, .redo = -1};
    h->bytes = revision_size(&h->revisions[0]);
    return true;
}

void document_free(Document *doc)
{
    History *h = &doc->history;
    for (long i = 0; i < h->count; i++)
        revision_free(&h->revisions[i]);
    mem_free(h->revisions);
    if (h->pending)
        revision_free(&h->open);
    text_free(&doc->text);
    states_free(&doc->states);
    buf_free(&doc->path);
    memset(doc, 0, sizeof *doc);
}

void document_set_language(Document *doc, const Language *language)
{
    if (language != doc->language)
        highlight_restart(doc);
    doc->language = language;
    doc->tab_width = language->tab_width;
    doc->indent_with_tabs = language->indent_width == 0;
    doc->indent_width = language->indent_width ? language->indent_width : language->tab_width;
}

bool view_attach(View *view, Document *doc)
{
    Selection start = {0};
    selection_add(&start, range_make(0, text_next(&doc->text, 0)));
    if (start.failed)
        return false;
    view->doc = doc;
    view->selection = start;
    view->top = view->left = 0;
    view->next_on_doc = doc->views;
    doc->views = view;
    return true;
}

void view_detach(View *view)
{
    if (!view->doc)
        return;
    View **link = &view->doc->views;
    while (*link != view)
        link = &(*link)->next_on_doc;
    *link = view->next_on_doc;
    selection_free(&view->selection);
    view->doc = NULL;
}

void view_free(View *view)
{
    view_detach(view);
    mem_free(view);
}

Jump *jump_new(Document *doc, const Selection *selection)
{
    Jump *jump = mem_get(sizeof *jump);
    if (!jump)
        return NULL;
    if (!selection_copy(&jump->selection, selection)) {
        mem_free(jump);
        return NULL;
    }
    jump->doc = doc;
    jump->next_on_doc = doc->jumps;
    doc->jumps = jump;
    return jump;
}

void jump_free(Jump *jump)
{
    Jump **link = &jump->doc->jumps;
    while (*link != jump)
        link = &(*link)->next_on_doc;
    *link = jump->next_on_doc;
    selection_free(&jump->selection);
    mem_free(jump);
}
