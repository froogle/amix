// Splits, and going from one buffer to another.
#include "buffers.h"
#include "commands.h"
#include "prompt.h"
#include "splits.h"

void split_below(void)
{
    split_window(false);
}

void split_right(void)
{
    split_window(true);
}

static void split_with_scratch(bool side_by_side)
{
    Document *doc = add_document("", 0);
    if (!doc) {
        show_error("Out of memory");
        return;
    }
    if (!split_window(side_by_side)) {
        remove_document(doc);
        return;
    }
    if (!show_document(doc)) {
        close_split(ed.view->split);
        remove_document(doc);
        show_error("Out of memory");
    }
    jumps_clear(&ed.view->split->jumps);
}

void split_below_with_scratch(void)
{
    split_with_scratch(false);
}

void split_right_with_scratch(void)
{
    split_with_scratch(true);
}

void focus_next_split(void)
{
    Split *next = next_split(ed.view->split);
    focus_split(next ? next : first_split());
}

static void focus_toward(Direction direction)
{
    Split *split = split_toward(direction);
    if (split)
        focus_split(split);
}

void focus_left(void)
{
    focus_toward(TO_LEFT);
}

void focus_right(void)
{
    focus_toward(TO_RIGHT);
}

void focus_above(void)
{
    focus_toward(TO_ABOVE);
}

void focus_below(void)
{
    focus_toward(TO_BELOW);
}

static void swap_toward(Direction direction)
{
    Split *other = split_toward(direction);
    if (!other)
        return;
    swap_splits(ed.view->split, other);
    focus_split(other);
}

void swap_left(void)
{
    swap_toward(TO_LEFT);
}

void swap_right(void)
{
    swap_toward(TO_RIGHT);
}

void swap_above(void)
{
    swap_toward(TO_ABOVE);
}

void swap_below(void)
{
    swap_toward(TO_BELOW);
}

void transpose(void)
{
    if (ed.view->split->parent)
        transpose_splits(ed.view->split->parent);
}

static void go_to(Document *doc)
{
    exit_select_mode();
    if (!show_document(doc))
        show_error("Out of memory");
}

void editor_close(void)
{
    prompt_cancel();
    int unsaved = 0;
    Document *first = NULL;
    Buf names = {0};
    for (Document *doc = ed.documents; doc; doc = doc->next) {
        if (!document_is_modified(doc))
            continue;
        buf_printf(&names, "%s%s", unsaved ? ", " : "", document_name(doc));
        first = first ? first : doc;
        unsaved++;
    }
    if (unsaved && !document_is_modified(ed.view->doc))
        go_to(first);
    if (unsaved)
        show_error("%d unsaved buffer%s remaining: %s", unsaved, unsaved == 1 ? "" : "s", buf_string(&names));
    else
        ed.quit = true;
    buf_free(&names);
}

void close_window(void)
{
    if (ed.view->split->parent)
        close_split(ed.view->split);
    else
        editor_close();
}

void close_other_windows(void)
{
    Split *keep = ed.view->split;
    while (keep->parent)
        close_split(first_split() == keep ? next_split(keep) : first_split());
}

// ---- Buffers

void goto_next_buffer(void)
{
    Document *doc = ed.view->doc;
    for (long n = repeat_count(); n > 0; n--)
        doc = doc->next ? doc->next : ed.documents;
    go_to(doc);
}

static Document *document_before(const Document *doc)
{
    Document *before = ed.documents;
    while (before->next && before->next != doc)
        before = before->next;
    return before;
}

void goto_previous_buffer(void)
{
    Document *doc = ed.view->doc;
    for (long n = repeat_count(); n > 0; n--)
        doc = document_before(doc);
    go_to(doc);
}

// ---- Places we were before

void save_selection(void)
{
    save_jump();
    show_status("Selection saved to jumplist");
}

static void go_to_jump(const Jump *jump)
{
    if (jump && !show_jump(jump))
        show_error("Out of memory");
}

void jump_backward(void)
{
    go_to_jump(jump_before(repeat_count()));
}

void jump_forward(void)
{
    go_to_jump(jump_after(repeat_count()));
}

void goto_last_accessed_file(void)
{
    if (ed.view->split->last_doc)
        go_to(ed.view->split->last_doc);
    else
        show_error("no last accessed buffer");
}

void goto_last_modified_file(void)
{
    Document **modified = ed.view->split->modified_docs;
    Document *doc = modified[0] != ed.view->doc ? modified[0] : modified[1];
    if (doc)
        go_to(doc);
    else
        show_error("no last modified buffer");
}
