#include "language.h"

#include <string.h>

const Language language_text = {"text", "", 0, {0}, 4, 0, "", NULL, false};
const Language language_c = {"c", "c", "//", {0}, 2, 2, "{([", highlight_c, false};
const Language language_cpp = {
    "cpp", "cc hh c++ cpp hpp h ipp tpp cxx hxx ixx txx ino C H cu cuh cppm h++ ii inl hpp.in h.in",
    "//", {"///", "//!"}, 2, 2, "{([", highlight_cpp, false};
const Language language_python = {
    "python", "py pyi py3 pyw ptl rpy cpy ipy pyt", "#", {0}, 4, 4, "{([:", highlight_python, true};

static bool ends_with(const char *path, const char *ending, size_t len)
{
    size_t path_len = strlen(path);
    return path_len > len && path[path_len - len - 1] == '.' && memcmp(path + path_len - len, ending, len) == 0;
}

static bool has_ending(const char *path, const char *endings)
{
    while (*endings) {
        size_t len = strcspn(endings, " ");
        if (ends_with(path, endings, len))
            return true;
        endings += len;
        endings += strspn(endings, " ");
    }
    return false;
}

static const Language *const all[] = {&language_c, &language_cpp, &language_python, &language_text};
#define COUNT ((int)(sizeof all / sizeof *all))

const Language *language_for(const char *path)
{
    for (int i = 0; i < COUNT; i++)
        if (has_ending(path, all[i]->endings))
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
