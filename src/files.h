// Opening files into buffers, and saving them.
#ifndef FILES_H
#define FILES_H

#include "document.h"

// The buffer for this file, which may already be open. A file that doesn't
// exist yet gives an empty buffer with that name. NULL, with a message shown,
// when it can't be read.
Document *open_document(const char *path);

// Both are false when nothing has that name.
bool is_file(const char *path);
bool is_folder(const char *path);

// The one that has this file, by its full name. NULL when it isn't open.
Document *already_open(const char *full_name);
// Its indents are those of its text, or else the usual ones.
void use_language(Document *doc, const Language *language);

// All of a short file, such as one with settings. False, with the reason in
// `problem`, when it can't be read.
bool read_small_file(const char *path, Buf *text, Buf *problem);

// Save under a new name, or under its own when path is NULL. Shows a message
// either way. Without `force` it won't replace a file that amix didn't write
// or read last. A save that fails leaves the old file as it was.
bool save_document(Document *doc, const char *path, bool force);

// Give the file and the buffer another name. Shows a message when it can't,
// such as when that name is taken.
bool rename_document(Document *doc, const char *path);

#endif
