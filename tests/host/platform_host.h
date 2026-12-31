#ifndef PLATFORM_HOST_H
#define PLATFORM_HOST_H

#include "platform.h"

// Set to N to make the Nth step of saving from now fail. Zero: never.
extern long platform_fail_at;
// How many in a row fail then.
extern long platform_fail_count;

#endif
