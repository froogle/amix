// The editor: modes, the focused view, and what a key press does.
#ifndef EDITOR_H
#define EDITOR_H

#include "document.h"
#include "key.h"
#include "motion.h"
#include "wrap.h"

typedef enum { MODE_NORMAL, MODE_SELECT, MODE_INSERT } Mode;

typedef enum { LINE_NUMBERS_ABSOLUTE, LINE_NUMBERS_RELATIVE, LINE_NUMBERS_NONE } LineNumbers;

typedef struct {
    LineNumbers line_numbers;
    bool soft_wrap;
    int scrolloff;
} Settings;

typedef struct {
    int key;
    void (*run)(void);
    const char *help;
    const struct Keymap *menu; // more keys follow this one
} Binding;

typedef struct Keymap {
    const char *title;
    const Binding *bindings;
    int count;
} Keymap;

typedef struct {
    Mode mode;
    Settings settings;
    Buf folder;                 // names inside it are shown without it
    Document *documents;        // the open ones, oldest first
    View *view;                 // the one that has the keyboard
    bool quit;                  // time to end the program
    long count;                 // typed before a command; 0 when none was
    const Keymap *menu;         // waiting for the next key of `g`, `m`...
    void (*on_key)(int key);    // a command waiting for one more key
    Buf status;                 // message on the bottom line
    bool status_is_error;
    FindChar asked_find;        // f, t, F or T waiting for its character
    FindChar last_find;         // for Alt-.
    long last_find_count;
    Buf pending;                // the keys of a command that isn't complete yet
    int chosen_register;        // picked with `"` for the next command; 0 when none was

    bool appending;             // `a`: step the cursor back when insert mode ends
    bool fresh_indent;          // the indent of this line was put there by us
    void (*insert_entry)(void); // the command that last entered insert mode...
    Buf insert_keys;            // ...and what was typed, for `.`
    int macro_register;         // being recorded; 0 when none is
    Buf macro_keys;
    bool replaying[256];
    int replay_depth;           // how many macros are playing, one inside another
} Editor;

extern Editor ed;

// Opens an empty buffer in a window this many characters wide and high. Says
// false when there was no memory; editor_free is still needed then.
bool editor_init(int width, int height);
void editor_resize(int width, int height);
void editor_free(void);
void editor_key(int key);

void show_status(const char *format, ...) __attribute__((format(printf, 1, 2)));
void show_error(const char *format, ...) __attribute__((format(printf, 1, 2)));

// ---- For commands

// Make the edits, then free them. Shows a message if there was no memory.
bool apply_edits(EditList *edits, Selection *after);
void enter_insert_mode(void);
void insert_key(int key);
// The register for this command.
int current_register(void);

Text *current_text(void);
bool is_extending(void);        // in select mode, movements extend
const char *line_ending(void);   // of the current file
long repeat_count(void);        // the typed count, or 1
// Columns taken by line numbers and the space around them.
int gutter_width(const View *view);
Layout view_layout(const View *view);
// Replace the selection. Says so, and changes nothing, if there was no memory.
void set_selection(Selection *next);
// Run `move` on every range.
void map_ranges(Range (*move)(Range r));
// The rows a cursor may be on: `scrolloff` in from the top and bottom.
void cursor_rows(const View *view, int *highest, int *lowest);
// Put the primary cursor inside the view's rows, `scrolloff` from its edges.
void scroll_to_cursor(View *view);

#endif
