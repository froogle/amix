// For the parts of the platform to share: setting what platform_problem says.
#ifndef PLATFORM_AMIGA_H
#define PLATFORM_AMIGA_H

#include <dos/dos.h>
#include <stdbool.h>

// Both say false.
bool failed_with(LONG error);
bool failed_because(const char *problem);

#endif
