// One open file: its text, its undo history, and the views showing it.
//
// All changes go through document_change. It records undo and carries every
// view's selection, scroll position and jumps along. It either does all of
// that or, when memory is short, none of it.
#ifndef DOCUMENT_H
#define DOCUMENT_H

#include "highlight.h"
#include "language.h"
#include "memory.h"
#include "platform.h"
#include "selection.h"
#include "text.h"

// ---- A list of edits, in the order they come in the text, none overlapping.

typedef struct {
    long start, end;       // the text to take out
    long new_at, new_len;  // the text to put in, inside `inserted`
} Edit;

typedef struct {
    Edit *edits;
    long count, cap;
    Buf inserted;
    bool failed;
} EditList;

void edit_add(EditList *list, long start, long end, const char *new_text, long new_len);
void edit_free(EditList *list);

// ---- History: a tree of revisions, so that what was undone can be got back
// while there is room for it.

typedef struct {
    long id;
    long parent;    // index of the revision this one was made from; -1 for the first
    long redo;      // index of the newest child, which redo goes to, or -1
    long moved_to;  // used while trimming: its new index
    Buf steps;      // each change made since the parent, one after another
    long last_step; // where the last of them begins
    Selection before, after;
} Revision;

typedef struct {
    Revision *revisions;
    long count, cap;
    long current;
    long next_id;
    bool pending;   // changes have been made that aren't a finished revision yet
    Revision open;  // where those changes collect
    long bytes;     // held by all revisions
    long max_bytes;
} History;

// ---- A view: one window onto a document.

typedef struct Document Document;

typedef struct View {
    Document *doc;
    struct View *next_on_doc;
    struct Split *split; // where it is shown, or was before another took its place
    Selection selection;
    long top;      // text position of the first row on screen
    long left;     // first column on screen, for lines that don't wrap
    int x, y, width, height; // without its status line
} View;

// A place in a document to come back to. It moves along with the text.
typedef struct Jump {
    Document *doc;
    struct Jump *next_on_doc;
    Selection selection;
} Jump;

struct Document {
    Document *next;  // in the list of open ones
    Text text;
    History history;
    Buf path;        // in full; empty when it was never given one
    FileInfo on_disk; // as it was when last read or written
    const Language *language;
    bool crlf;       // new lines end in CR+LF, as its first line does
    int tab_width;   // columns between tab stops
    bool indent_with_tabs;
    int indent_width;
    long used_at;        // higher for one that was gone to later; 0 for never
    long saved_id;       // the revision that is on disk
    View *views;
    Jump *jumps;
    LineStates states;   // what the highlighter knows at the start of each line
};

bool document_init(Document *doc, const char *data, long len);
void document_free(Document *doc);
// Its tabs and indents become the ones usual for the language.
void document_set_language(Document *doc, const Language *language);

bool view_attach(View *view, Document *doc);
void view_detach(View *view);
void view_free(View *view);

// NULL when there was no memory.
Jump *jump_new(Document *doc, const Selection *selection);
void jump_free(Jump *jump);

// Make the edits. `after` becomes the view's selection (its contents are
// taken over); with NULL the selection moves with the text.
bool document_change(View *view, const EditList *list, Selection *after);
// End the current undo step.
void document_commit(View *view);
// Where the last change that isn't undone ended, or -1. Of several made at once,
// it is the one at the primary selection.
long document_last_change(const Document *doc);
bool document_is_modified(const Document *doc);
// Ends the current undo step first.
void document_mark_saved(Document *doc);

// These say false when there is nowhere to go, or no memory to go there.
bool document_undo(View *view);
bool document_redo(View *view);
// Step through every revision in the order they were made.
bool document_earlier(View *view, long steps);
bool document_later(View *view, long steps);

#endif
