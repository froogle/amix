// Turns the Amiga's key presses into the editor's keys.
#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <intuition/intuition.h>

#define MAX_KEYS_AT_ONCE 8

// The keys one press stands for, and how many: none for Shift by itself, for
// letting go of a key, or for an accent that waits for its letter.
int keyboard_read(const struct IntuiMessage *message, int keys[MAX_KEYS_AT_ONCE]);

#endif
