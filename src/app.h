// What the program around the editor calls: the Amiga's window, or a test. It
// needs nothing else of the core but the grid, so names in the Amiga's own
// headers can't clash.
#ifndef APP_H
#define APP_H

#include <stdbool.h>

#include "key.h"

// Opens an empty buffer in a window this many characters wide and high. Says
// false when there was no memory; editor_free is still needed then.
bool editor_init(int width, int height);
void editor_free(void);
// Use what the user has in config.toml. A mistake there is shown as a message.
void settings_load(void);
// Says once that the theme is another than before.
bool editor_theme_is_new(void);
void editor_resize(int width, int height);
// Show the first of these files and have the others ready.
void editor_open_files(char **names, int count);

// Draws the window at once, before something that takes long. NULL for none.
extern void (*editor_draw_now)(void);

void editor_key(int key);
// True when Alt with this letter is a command just now. Otherwise it may type
// whatever the user's keymap has there.
bool editor_takes_alt(int letter);

// Work that can wait until no key does, such as the colours of lines further
// down. One call takes a moment, and says whether the window may look
// different now.
bool editor_has_work(void);
bool editor_work(void);

// The box with the keys that can follow comes only after a short rest, as
// drawing it takes a slow machine longer than typing the next key. While
// editor_wants_ticks, call editor_tick every tenth of a second. That says
// whether the window looks different now.
bool editor_wants_ticks(void);
bool editor_tick(void);

// The mouse, in characters from the top left of the window. Pressing the left
// button moves the cursor there, or adds one; moving it then selects. A drag
// says false when it changed nothing.
void editor_press(int x, int y, bool add);
bool editor_drag(int x, int y);
void editor_wheel(int x, int y, int steps); // down, or up when below 0

// End the program, or say what isn't saved.
void editor_close(void);
bool editor_is_closing(void);

// The most memory one file's undo history may use. A small machine sets less.
extern long history_limit;

#endif
