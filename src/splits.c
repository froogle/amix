#include "splits.h"

#include <stdlib.h>
#include <string.h>

#include "buffers.h"
#include "commands.h"
#include "editor.h"

#define MIN_WIDTH 10
#define MIN_HEIGHT 2 // one row of text and the status line

static Split *root;
static int all_width, all_height;

// ---- Finding splits

static Split *first_inside(Split *split)
{
    while (split->first)
        split = split->first;
    return split;
}

Split *first_split(void)
{
    return root ? first_inside(root) : NULL;
}

Split *next_split(Split *split)
{
    while (split && !split->next)
        split = split->parent;
    return split ? first_inside(split->next) : NULL;
}

static Split *previous_sibling(const Split *split)
{
    Split *before = split->parent->first;
    if (before == split)
        return NULL;
    while (before->next != split)
        before = before->next;
    return before;
}

static Split *last_child(const Split *holder)
{
    Split *child = holder->first;
    while (child->next)
        child = child->next;
    return child;
}

// Of the splits in the holder, the one that begins nearest to where `from` does.
static Split *nearest_child(const Split *holder, const Split *from)
{
    Split *best = holder->first;
    int best_distance = 32767;
    for (Split *child = holder->first; child; child = child->next) {
        int distance = holder->side_by_side ? abs(child->x - from->x) : abs(child->y - from->y);
        if (distance < best_distance) {
            best = child;
            best_distance = distance;
        }
    }
    return best;
}

Split *split_toward(Direction direction)
{
    bool sideways = direction == TO_LEFT || direction == TO_RIGHT;
    bool backwards = direction == TO_LEFT || direction == TO_ABOVE;
    Split *focus = ed.view->split, *found = NULL;
    for (Split *at = focus; at->parent && !found; at = at->parent)
        if (at->parent->side_by_side == sideways)
            found = backwards ? previous_sibling(at) : at->next;
    while (found && found->first) {
        if (found->side_by_side != sideways)
            found = nearest_child(found, focus);
        else
            found = backwards ? last_child(found) : found->first;
    }
    return found;
}

// ---- Laying them out

static int at_least(int smallest, int size)
{
    return size > smallest ? size : smallest;
}

static void place_view(const Split *split)
{
    View *view = split->view;
    view->x = split->x;
    view->y = split->y;
    view->width = at_least(1, split->width);
    view->height = at_least(1, split->height - 1);
    scroll_to_cursor(view);
}

static int count_children(const Split *holder)
{
    int count = 0;
    for (const Split *child = holder->first; child; child = child->next)
        count++;
    return count;
}

static void place(Split *split, int x, int y, int width, int height)
{
    split->x = x;
    split->y = y;
    split->width = width;
    split->height = height;
    if (split->view) {
        place_view(split);
        return;
    }
    // Side by side, a column is kept between them for the line. What is over
    // goes to all but the last, as in Helix.
    int count = count_children(split);
    int each = split->side_by_side ? (width - (count - 2)) / count : height / count;
    for (Split *child = split->first; child; child = child->next) {
        if (split->side_by_side) {
            place(child, x, y, child->next ? each : split->x + width - x, height);
            x += each + 1;
        } else {
            place(child, x, y, width, child->next ? each : split->y + height - y);
            y += each;
        }
    }
}

static void place_all(void)
{
    place(root, 0, 0, all_width, all_height);
}

void splits_resize(int width, int height)
{
    all_width = width;
    all_height = height;
    place_all();
}

// ---- What they show

static View *view_for(Split *split, Document *doc)
{
    for (View *view = doc->views; view; view = view->next_on_doc)
        if (view->split == split)
            return view;
    View *view = mem_get(sizeof *view);
    if (!view)
        return NULL;
    memset(view, 0, sizeof *view);
    if (!view_attach(view, doc)) {
        mem_free(view);
        return NULL;
    }
    view->split = split;
    return view;
}

// The keyboard is about to go to another view.
static void leave_view(void)
{
    if (ed.mode == MODE_INSERT) {
        leave_insert_mode();
        document_commit(ed.view);
    }
    ed.mode = MODE_NORMAL;
}

static void show_view(View *view)
{
    Split *split = ed.view->split;
    split->last_doc = ed.view->doc;
    leave_view();
    split->view = ed.view = view;
    view->doc->used_at = ++ed.uses;
    place_view(split);
}

bool show_document(Document *doc)
{
    Document *old = ed.view->doc;
    if (doc == old)
        return true;
    View *view = view_for(ed.view->split, doc);
    if (!view)
        return false;
    save_jump();
    show_view(view);
    if (is_unused_scratch(old) && !is_shown(old))
        remove_document(old);
    return true;
}

bool show_jump(const Jump *jump)
{
    Selection selection;
    View *view = view_for(ed.view->split, jump->doc);
    if (!view || !selection_copy(&selection, &jump->selection))
        return false;
    if (view != ed.view)
        show_view(view);
    set_selection(&selection);
    scroll_to_found(ed.view);
    return true;
}

void focus_split(Split *split)
{
    if (split->view == ed.view)
        return;
    leave_view();
    ed.view = split->view;
    ed.view->doc->used_at = ++ed.uses;
}

// ---- Adding and removing them

static Split *new_split(void)
{
    Split *split = mem_get(sizeof *split);
    if (split)
        memset(split, 0, sizeof *split);
    return split;
}

static void free_split(Split *split)
{
    for (Document *doc = ed.documents; doc && split->view; doc = doc->next)
        for (View *view = doc->views, *next; view; view = next) {
            next = view->next_on_doc;
            if (view->split == split)
                view_free(view);
        }
    jumps_clear(&split->jumps);
    mem_free(split);
}

static void add_split_after(Split *split, Split *added)
{
    added->parent = split->parent;
    added->next = split->next;
    split->next = added;
}

// Put `replacement` where `split` is in the tree.
static void put_in_place_of(Split *split, Split *replacement)
{
    replacement->parent = split->parent;
    replacement->next = split->next;
    if (!split->parent) {
        root = replacement;
        return;
    }
    Split *before = previous_sibling(split);
    if (before)
        before->next = replacement;
    else
        split->parent->first = replacement;
}

static bool fits_beside(const Split *split, bool side_by_side)
{
    bool joins = split->parent && split->parent->side_by_side == side_by_side;
    const Split *shared = joins ? split->parent : split;
    int parts = joins ? count_children(shared) + 1 : 2;
    if (side_by_side)
        return (shared->width - (parts - 1)) / parts >= MIN_WIDTH;
    return shared->height / parts >= MIN_HEIGHT;
}

// A new split beside the focused one, showing the same place.
static Split *add_split(Split *focus, bool side_by_side)
{
    bool joins = focus->parent && focus->parent->side_by_side == side_by_side;
    Split *added = new_split();
    Split *holder = joins ? NULL : new_split();
    View *view = added && (joins || holder) ? view_for(added, focus->view->doc) : NULL;
    Selection same;
    if (!view || !jumps_copy(&added->jumps, &focus->jumps) || !selection_copy(&same, &focus->view->selection)) {
        if (view)
            view_free(view);
        if (added)
            jumps_clear(&added->jumps);
        mem_free(added);
        mem_free(holder);
        return NULL;
    }
    selection_free(&view->selection);
    view->selection = same;
    view->top = focus->view->top;
    view->left = focus->view->left;
    added->view = view;
    added->last_doc = focus->last_doc;
    memcpy(added->modified_docs, focus->modified_docs, sizeof added->modified_docs);
    if (holder) {
        holder->side_by_side = side_by_side;
        holder->x = focus->x;
        holder->y = focus->y;
        holder->width = focus->width;
        holder->height = focus->height;
        put_in_place_of(focus, holder);
        holder->first = focus;
        focus->parent = holder;
        focus->next = NULL;
    }
    add_split_after(focus, added);
    return added;
}

bool split_window(bool side_by_side)
{
    Split *focus = ed.view->split;
    if (!fits_beside(focus, side_by_side)) {
        show_error("No room for another split");
        return false;
    }
    Split *added = add_split(focus, side_by_side);
    if (!added) {
        show_error("Out of memory");
        return false;
    }
    focus_split(added);
    place_all();
    return true;
}

// The split before this one in reading order, or the last one.
static Split *split_before(const Split *split)
{
    Split *before = NULL;
    for (Split *at = first_split(); at; at = next_split(at)) {
        if (at == split && before)
            return before;
        before = at;
    }
    return before;
}

void close_split(Split *split)
{
    if (ed.view->split == split)
        focus_split(split_before(split));
    Split *holder = split->parent;
    Split *before = previous_sibling(split);
    if (before)
        before->next = split->next;
    else
        holder->first = split->next;
    free_split(split);
    // A holder left with one split has nothing to do.
    if (!holder->first->next) {
        put_in_place_of(holder, holder->first);
        mem_free(holder);
    }
    place_all();
}

void swap_splits(Split *a, Split *b)
{
    Split old_a = *a, old_b = *b;
    // They change places by trading what is in them.
    for (Document *doc = ed.documents; doc; doc = doc->next)
        for (View *view = doc->views; view; view = view->next_on_doc)
            if (view->split == a || view->split == b)
                view->split = view->split == a ? b : a;
    a->view = old_b.view;
    a->last_doc = old_b.last_doc;
    memcpy(a->modified_docs, old_b.modified_docs, sizeof a->modified_docs);
    a->jumps = old_b.jumps;
    b->jumps = old_a.jumps;
    b->view = old_a.view;
    b->last_doc = old_a.last_doc;
    memcpy(b->modified_docs, old_a.modified_docs, sizeof b->modified_docs);
    place_all();
}

void transpose_splits(Split *holder)
{
    holder->side_by_side = !holder->side_by_side;
    place_all();
}

// ---- Starting and ending

bool splits_init(Document *doc, int width, int height)
{
    root = new_split();
    if (!root)
        return false;
    root->view = view_for(root, doc);
    if (!root->view) {
        mem_free(root);
        root = NULL;
        return false;
    }
    ed.view = root->view;
    doc->used_at = ++ed.uses;
    splits_resize(width, height);
    return true;
}

static void free_tree(Split *split)
{
    for (Split *child = split->first, *next; child; child = next) {
        next = child->next;
        free_tree(child);
    }
    free_split(split);
}

void splits_free(void)
{
    if (root)
        free_tree(root);
    root = NULL;
}
