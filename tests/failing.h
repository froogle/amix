// Makes the steps of saving a file go wrong when a test asks for it, on any
// machine. The platform is built with failing_names.h, which gives these
// calls other names, and failing.c passes them on.
#ifndef FAILING_H
#define FAILING_H

#include "platform.h"

// Set to N to make the Nth step of saving from now fail. Zero: never.
extern long platform_fail_at;
// How many in a row fail then.
extern long platform_fail_count;
// Reading a file fails while this is set.
extern bool platform_read_fails;
// No clipboard can be reached while this is set.
extern bool platform_clipboard_fails;
// Esc seems to be waiting while this is set.
extern bool platform_escape_waits;
// Set to N to have it wait from the Nth time that somebody looks. Zero: never.
extern long platform_escape_after;
// Where the settings are, instead of where they are on this machine.
extern const char *platform_settings_are_in;

#endif
