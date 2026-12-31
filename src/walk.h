// Going through the files of a folder and of those in it, a little at a time.
#ifndef WALK_H
#define WALK_H

#include "platform.h"

typedef enum { WALK_GOING_ON, WALK_FOUND, WALK_ENDED } WalkState;

// What is in one folder, by the alphabet, but the icons.
typedef struct {
    bool folders_first;      // or last
    PlatformFolder *reading; // NULL once all are known
    Buf names;               // each with a letter before it, which sorts files and folders apart
    Buf order;               // where each starts in `names`, as longs
} Listing;

// False when it can't be read.
bool listing_open(Listing *listing, const char *folder, bool folders_first);
// Reads some more. True once all are known, or when memory ran out.
bool listing_read(Listing *listing);
long listing_count(const Listing *listing);
const char *listing_name(const Listing *listing, long number, bool *is_folder);
bool listing_failed(const Listing *listing);
void listing_free(Listing *listing);

typedef struct {
    const char *base;  // the names given are seen from here
    Listing listing;   // of `folder`
    long given;        // how many of those
    Buf folder;        // empty, or it ends so that a name can follow
    Buf waiting;       // folders to go through later, each ended by a zero, the last one first
    Buf seen;          // whole names of the folders done, each after its length...
    long seen_before;  // ...and how much that was before the last one
    bool failed;       // no memory, so it ended early
} Walk;

// `base` must stay. Like `folder`, it is empty or a name can follow it.
void walk_begin(Walk *walk, const char *base);
// Puts the next file in `name`. Left out are names that start with a dot, and
// packed files and disks. A folder with two names is gone through once.
WalkState walk_next(Walk *walk, Buf *name);
// Let go of the disk. It can go on later.
void walk_pause(Walk *walk);
void walk_free(Walk *walk);

#endif
