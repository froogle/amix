#include "key.h"

#include <string.h>

static const struct {
    int key;
    const char *name;
} names[] = {
    {KEY_ENTER, "ret"},      {KEY_TAB, "tab"},        {KEY_ESC, "esc"},    {KEY_BACKSPACE, "backspace"},
    {KEY_DELETE, "del"},     {KEY_LEFT, "left"},      {KEY_RIGHT, "right"}, {KEY_UP, "up"},
    {KEY_DOWN, "down"},      {KEY_HOME, "home"},      {KEY_END, "end"},    {KEY_PAGE_UP, "pageup"},
    {KEY_PAGE_DOWN, "pagedown"}, {' ', "space"},      {'<', "lt"},         {'>', "gt"},
    {'-', "minus"},
};

#define NAME_COUNT (int)(sizeof names / sizeof *names)

static const char *name_of(int key, bool plain)
{
    if (plain && (key == '-' || key == ' '))
        return NULL;
    for (int i = 0; i < NAME_COUNT; i++)
        if (names[i].key == key)
            return names[i].name;
    return NULL;
}

void key_write(Buf *out, int key)
{
    int base = key & 0xfff;
    const char *name = name_of(base, key == base);
    if (key == base && !name) {
        buf_add_char(out, base);
        return;
    }
    buf_add_char(out, '<');
    if (key & KEY_CTRL)
        buf_add_string(out, "C-");
    if (key & KEY_ALT)
        buf_add_string(out, "A-");
    if (key & KEY_SHIFT)
        buf_add_string(out, "S-");
    if (name)
        buf_add_string(out, name);
    else
        buf_add_char(out, base);
    buf_add_char(out, '>');
}

static int read_named(const char *text, long len)
{
    int flags = 0;
    while (len > 2 && text[1] == '-') {
        flags |= text[0] == 'C' ? KEY_CTRL : text[0] == 'A' ? KEY_ALT : KEY_SHIFT;
        text += 2;
        len -= 2;
    }
    if (len == 1)
        return flags | (unsigned char)text[0];
    for (int i = 0; i < NAME_COUNT; i++)
        if ((long)strlen(names[i].name) == len && memcmp(names[i].name, text, len) == 0)
            return flags | names[i].key;
    return 0;
}

int key_read(const char **text)
{
    const char *p = *text;
    if (*p == '\0')
        return 0;
    const char *close = *p == '<' ? strchr(p + 1, '>') : NULL;
    int key = close ? read_named(p + 1, close - p - 1) : 0;
    *text = key ? close + 1 : p + 1;
    return key ? key : (unsigned char)*p;
}
