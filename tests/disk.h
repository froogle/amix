// Looking at the disk and preparing it, for the tests of files.
#ifndef DISK_H
#define DISK_H

#include <stdbool.h>

// Make the folder if it isn't there, and delete the files in it.
void disk_empty_folder(const char *path);
int disk_count_files(const char *path);
// The command that helper.c makes, by its whole name.
const char *disk_helper(void);
// Another name for the file or folder `path`. False when this disk has no links.
bool disk_link(const char *path, const char *link);
// A link to a disk that nobody has. Making it asks for no disk.
bool disk_dead_link(const char *link);
// The folder that holds this one, to put between two parts of a name.
extern const char disk_up[];

typedef enum { CAN_WRITE, CANNOT_WRITE, CANNOT_READ, UNUSUAL } Protection;

// UNUSUAL lets amix write, but has other bits set that saving must keep.
// False when this disk takes no notice.
bool disk_protect(const char *path, Protection protection);
bool disk_is_unusual(const char *path);

#endif
