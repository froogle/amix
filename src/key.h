// Keys. A key is a Latin-1 character or one of the named keys below, plus
// flags for Ctrl, Alt and (named keys only) Shift.
#ifndef KEY_H
#define KEY_H

#include "memory.h"

enum {
    KEY_ENTER = '\r',
    KEY_TAB = '\t',
    KEY_ESC = 27,
    KEY_BACKSPACE = 8,
    KEY_DELETE = 127,
    KEY_LEFT = 256,
    KEY_RIGHT,
    KEY_UP,
    KEY_DOWN,
    KEY_HOME,
    KEY_END,
    KEY_PAGE_UP,
    KEY_PAGE_DOWN,
    KEY_CTRL = 0x1000,
    KEY_ALT = 0x2000,
    KEY_SHIFT = 0x4000
};

#define CTRL(key) (KEY_CTRL | (key))
#define ALT(key) (KEY_ALT | (key))

// Add a key as Helix writes it: "x", "<C-x>", "<ret>", "<lt>".
void key_write(Buf *out, int key);
// Read one key written that way and step past it. Returns 0 at the end.
int key_read(const char **text);

#endif
