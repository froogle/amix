#include "buffers.h"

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

const char *document_name(Document *doc)
{
    return doc->path.len ? buf_string(&doc->path) : "[scratch]";
}
