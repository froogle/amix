// A list that takes the whole window, to pick from by typing a part of a name.
//
// What it lists and what happens to the one picked is for a PickerKind to say:
// see commands_pick.c.
#ifndef PICKER_H
#define PICKER_H

#include "preview.h"

typedef enum { OPEN_HERE, OPEN_BELOW, OPEN_BESIDE } PickedUse;

typedef struct {
    const char *name; // what is typed is looked for in this
    const char *more; // the second column, or ""
    long line;        // for its kind, as is `what`
    const void *what;
} PickerItem;

typedef struct {
    // List what there is, or begin to. False, after a message, when it can't.
    bool (*start)(void);
    // For a list that takes long: find a few more, and say false when there are
    // no more. NULL when `start` lists all.
    bool (*work)(void);
    // For a list of what a pattern finds: begin to look for the one typed. False
    // when it is wrong. NULL when typing picks from the list.
    bool (*search)(const char *pattern);
    // Let go of the disk. The work may go on later.
    void (*pause)(void);
    void (*free)(void);
    void (*use)(const PickerItem *item, PickedUse use);
    // What to show beside the list. NULL when nothing is.
    Place (*place)(const PickerItem *item);
    bool shows_ends; // when a name is too long, its end says most
    bool is_kept;    // it may be opened again without listing all anew
    bool is_soon_done; // keys that need the list wait until all of it is there
} PickerKind;

typedef struct {
    bool is_open;
    bool hides_preview;
    const PickerKind *kind; // stays when it is closed, to be opened again
    const char *heading;    // over the list, or NULL. The kind sets it in `start`
    long count;             // of all items
    long fitting;           // how many of them fit what was typed
    long chosen;            // of those that fit
    int name_width;         // of the longest name
    int more_width;         // and of the longest in the second column
} Picker;

extern Picker picker;

void picker_open(const PickerKind *kind);
// The one that was closed last, as it was.
void picker_open_last(void);
void picker_close(void);
void picker_free(void);

// For a kind: put one more in the list. False when there is no room.
bool picker_add(const char *name, const char *more, long line, const void *what);

void picker_key(int key);
void picker_resized(void);
bool picker_waits_for_rest(void);
void picker_rested(void);
bool picker_has_work(void);
// True when the window may look different.
bool picker_work(void);

// ---- For drawing

// The nth of those that fit, the best first.
PickerItem picker_item(long number);
// How many go on a page.
int picker_rows(void);
// More may still come.
bool picker_is_looking(void);
bool picker_shows_preview(void);

#endif
