#include "matching.h"

#include <string.h>

#include "commands.h"

static bool same_letter(char a, char b)
{
    return lower_case((unsigned char)a) == lower_case((unsigned char)b);
}

bool starts_with(const char *name, const char *start)
{
    while (*start && same_letter(*name, *start)) {
        name++;
        start++;
    }
    return !*start;
}

Match match_name(const char *name, const char *typed)
{
    if (starts_with(name, typed))
        return STARTS_WITH_IT;
    for (const char *at = name; *at; at++)
        if (starts_with(at, typed))
            return HAS_IT;
    for (; *name; name++)
        if (same_letter(*name, *typed) && !*++typed)
            return HAS_ITS_LETTERS;
    return NO_MATCH;
}

int compare_names(const char *a, const char *b)
{
    while (*a && same_letter(*a, *b)) {
        a++;
        b++;
    }
    return lower_case((unsigned char)*a) - lower_case((unsigned char)*b);
}

bool has_ending(const char *name, const char *ending)
{
    long len = strlen(name), ending_len = strlen(ending);
    return len > ending_len && compare_names(name + len - ending_len, ending) == 0;
}
