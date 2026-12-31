#include "buffers.h"

#include <string.h>

#include "editor.h"
#include "splits.h"

Document *add_document(const char *data, long len)
{
    Document *doc = mem_get(sizeof *doc);
    if (!doc)
        return NULL;
    if (!document_init(doc, data, len)) {
        mem_free(doc);
        return NULL;
    }
    Document **link = &ed.documents;
    while (*link)
        link = &(*link)->next;
    *link = doc;
    return doc;
}

static void forget_document(Split *split, const Document *doc)
{
    jumps_forget(&split->jumps, doc);
    if (split->last_doc == doc)
        split->last_doc = NULL;
    if (split->modified_docs[1] == doc)
        split->modified_docs[1] = NULL;
    if (split->modified_docs[0] == doc) {
        split->modified_docs[0] = split->modified_docs[1];
        split->modified_docs[1] = NULL;
    }
}

void remove_document(Document *doc)
{
    for (Split *split = first_split(); split; split = next_split(split))
        forget_document(split, doc);
    while (doc->views)
        view_free(doc->views);
    Document **link = &ed.documents;
    while (*link != doc)
        link = &(*link)->next;
    *link = doc->next;
    document_free(doc);
    mem_free(doc);
}

static bool leave_document(Split *split, const Document *doc)
{
    Document *other = split->last_doc != doc ? split->last_doc : NULL;
    if (!other && split->parent) {
        close_split(split);
        return true;
    }
    if (!other)
        other = ed.documents != doc ? ed.documents : doc->next;
    Document *empty = other ? NULL : add_document("", 0);
    if (!other && !empty)
        return false;
    focus_split(split);
    if (show_document(other ? other : empty))
        return true;
    if (empty)
        remove_document(empty);
    return false;
}

bool close_document(Document *doc)
{
    const Split *focus = ed.view->split;
    for (Split *split = first_split(), *next; split; split = next) {
        next = next_split(split);
        if (split->view->doc == doc && !leave_document(split, doc)) {
            show_error("Out of memory");
            return false;
        }
    }
    for (Split *split = first_split(); split; split = next_split(split))
        if (split == focus)
            focus_split(split);
    // An unused one has gone already when its place was taken.
    for (Document *open = ed.documents; open; open = open->next)
        if (open == doc) {
            remove_document(doc);
            break;
        }
    return true;
}

bool is_shown(const Document *doc)
{
    for (const View *view = doc->views; view; view = view->next_on_doc)
        if (view->split->view == view)
            return true;
    return false;
}

bool is_unused_scratch(const Document *doc)
{
    return doc->path.len == 0 && text_len(&doc->text) == 0 && !document_is_modified(doc);
}

const char *document_name(const Document *doc)
{
    if (doc->path.len == 0)
        return "[scratch]";
    const char *path = doc->path.data;
    long len = ed.folder.len;
    bool inside = len > 0 && doc->path.len > len && memcmp(path, ed.folder.data, len) == 0;
    if (inside && path[len] == '/')
        return path + len + 1;
    return inside && path[len - 1] == ':' ? path + len : path;
}
