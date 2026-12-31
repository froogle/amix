// The editor: modes, the focused view, and what a key press does.
#ifndef EDITOR_H
#define EDITOR_H

#include "document.h"
#include "key.h"
#include "motion.h"
#include "wrap.h"

typedef enum { MODE_NORMAL, MODE_SELECT, MODE_INSERT } Mode;

typedef struct {
    int tab_width;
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
    View *view;                 // the one that has the keyboard
    long count;                 // typed before a command; 0 when none was
    const Keymap *menu;         // waiting for the next key of `g`, `m`...
    void (*on_key)(int key);    // a command waiting for one more key
    Buf status;                 // message on the bottom line
    bool status_is_error;
    FindChar last_find;
} Editor;

extern Editor ed;

void editor_init(void);
void editor_free(void);
void editor_key(int key);

void show_status(const char *format, ...) __attribute__((format(printf, 1, 2)));
void show_error(const char *format, ...) __attribute__((format(printf, 1, 2)));

// ---- For commands

Text *current_text(void);
bool is_extending(void);        // in select mode, movements extend
long repeat_count(void);        // the typed count, or 1
Layout view_layout(const View *view);
// Replace the selection. Says so, and changes nothing, if there was no memory.
void set_selection(Selection *next);
// Run `move` on every range.
void map_ranges(Range (*move)(Range r));
// Put the primary cursor inside the view's rows, `scrolloff` from its edges.
void scroll_to_cursor(View *view);

#endif
