#include "language.h"

#include <string.h>
#include <strings.h>

const Language language_text = {"text", "", 0, {0}, 4, 0, "", NULL, false};
const Language language_c = {"c", "c", "//", {0}, 2, 2, "{([", highlight_c, false};
const Language language_cpp = {
    "cpp", "cc hh c++ cpp hpp h ipp tpp cxx hxx ixx txx ino C H cu cuh cppm h++ ii inl hpp.in h.in",
    "//", {"///", "//!"}, 2, 2, "{([", highlight_cpp, false};
const Language language_python = {
    "python", "py pyi py3 pyw ptl rpy cpy ipy pyt", "#", {0}, 4, 4, "{([:", highlight_python, true};
const Language language_m68k = {"m68k", "s asm i", ";", {"*"}, 8, 0, "", highlight_m68k, true};

typedef int Compare(const char *a, const char *b, size_t len);

static bool ends_with(const char *path, const char *ending, size_t len, Compare *compare)
{
    size_t path_len = strlen(path);
    return path_len > len && path[path_len - len - 1] == '.' && compare(path + path_len - len, ending, len) == 0;
}

static bool has_ending(const char *path, const char *endings, Compare *compare)
{
    while (*endings) {
        size_t len = strcspn(endings, " ");
        if (ends_with(path, endings, len, compare))
            return true;
        endings += len;
        endings += strspn(endings, " ");
    }
    return false;
}

static const Language *const all[] = {&language_c, &language_cpp, &language_python, &language_m68k, &language_text};
#define COUNT ((int)(sizeof all / sizeof *all))

const Language *language_for(const char *path)
{
    // AmigaDOS doesn't tell big from small letters, but a.C is C++ and a.c is C.
    Compare *const compares[] = {strncmp, strncasecmp};
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < COUNT; i++)
            if (has_ending(path, all[i]->endings, compares[k]))
                return all[i];
    return &language_text;
}

const Language *language_named(const char *name)
{
    for (int i = 0; i < COUNT; i++)
        if (strcmp(name, all[i]->name) == 0)
            return all[i];
    return NULL;
}

const Language *language_at(int number)
{
    return number < COUNT ? all[number] : NULL;
}
