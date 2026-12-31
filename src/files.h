// Opening files into buffers, and saving them.
#ifndef FILES_H
#define FILES_H

#include "document.h"

// The buffer for this file, which may already be open. A file that doesn't
// exist yet gives an empty buffer with that name. NULL, with a message shown,
// when it can't be read.
Document *open_document(const char *path);

// Save under a new name, or under its own when path is NULL. Shows a message
// either way. Without `force` it won't replace a file that amix didn't write
// or read last. A save that fails leaves the old file as it was.
bool save_document(Document *doc, const char *path, bool force);

#endif
