#include "hints.h"

#include <string.h>

#include "editor.h"

static void append(char *keys, long room, const char *text)
{
    strncat(keys, text, room - strlen(keys) - 1);
}

// A key as Helix writes it in such a box: without < and >.
static void append_key(char *keys, long room, int key)
{
    Buf name = {0};
    key_write(&name, key);
    if (key != ' ' && name.len > 1) {
        name.data[name.len - 1] = '\0';
        append(keys, room, name.data + 1);
    } else {
        append(keys, room, key == ' ' ? "space" : buf_string(&name));
    }
    buf_free(&name);
}

// Keys that do the same share a row.
static void add_binding(Hints *hints, const Binding *binding)
{
    int row = 0;
    while (row < hints->count && strcmp(hints->rows[row].help, binding->help) != 0)
        row++;
    if (row == MAX_HINTS)
        return;
    char *keys = hints->rows[row].keys;
    if (row == hints->count) {
        hints->count++;
        hints->rows[row].help = binding->help;
        keys[0] = '\0';
    } else {
        append(keys, sizeof hints->rows[row].keys, ", ");
    }
    append_key(keys, sizeof hints->rows[row].keys, binding->key);
}

bool hints_exist(void)
{
    return ed.on_key ? ed.on_key_hints != NULL : ed.menu || ed.sticky_menu;
}

void hints_make(Hints *hints)
{
    hints->count = 0;
    if (ed.on_key) {
        hints->title = ed.on_key_hints->title;
        for (; hints->count < ed.on_key_hints->count; hints->count++) {
            strcpy(hints->rows[hints->count].keys, ed.on_key_hints->hints[hints->count].keys);
            hints->rows[hints->count].help = ed.on_key_hints->hints[hints->count].help;
        }
    } else {
        const Keymap *menu = ed.menu ? ed.menu : ed.sticky_menu;
        hints->title = menu->title;
        for (int i = 0; i < menu->count; i++)
            add_binding(hints, &menu->bindings[i]);
    }
}
