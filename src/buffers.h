// The open documents. Helix calls them buffers.
#ifndef BUFFERS_H
#define BUFFERS_H

#include "document.h"

// Add one to the end of the list. NULL when there was no memory.
Document *add_document(const char *data, long len);
void remove_document(Document *doc);

// Every split that shows it shows another instead, or is closed when it had no
// other. The last split gets an empty one. False, after a message, when there was
// no memory.
bool close_document(Document *doc);

bool is_shown(const Document *doc);
// A buffer that was never given a name or any text.
bool is_unused_scratch(const Document *doc);
// What the status line calls it.
const char *document_name(const Document *doc);

#endif
