// Looking for a pattern in all files of a folder and those in it, a little at a
// time. The hits go to the open picker, as name:line.
#ifndef FILE_SEARCH_H
#define FILE_SEARCH_H

#include "document.h"

// `folder` is in full, ends so that a name can follow, and must stay. False,
// after a message, when the pattern is wrong.
bool file_search_begin(const char *pattern, const char *folder);
// Search some more. False once all is done.
bool file_search_work(void);
// Let go of the disk. It can go on later.
void file_search_pause(void);
void file_search_free(void);

// The buffer of the file with this full name, or NULL.
Document *buffer_of_file(const char *name);

#endif
