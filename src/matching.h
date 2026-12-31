// How well a name fits what was typed. Big and small letters are the same.
#ifndef MATCHING_H
#define MATCHING_H

#include <stdbool.h>

// From the best to the worst.
typedef enum { IS_ALIAS, STARTS_WITH_IT, HAS_IT, HAS_ITS_LETTERS, NO_MATCH } Match;

Match match_name(const char *name, const char *typed);
bool starts_with(const char *name, const char *start);
// Whether it has something before that ending too.
bool has_ending(const char *name, const char *ending);
// Below 0, 0 or above it, as strcmp.
int compare_names(const char *a, const char *b);

#endif
