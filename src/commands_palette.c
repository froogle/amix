// The picker with every command: those of keys, and those that are typed.
#include <stdio.h>
#include <string.h>

#include "commands.h"
#include "picker.h"
#include "typed.h"

typedef enum { BY_KEY, BY_NAME } CommandKind; // the `line` of an item

typedef struct {
    const Binding *binding;
    char keys[24]; // all that lead to it, such as <space>f
    bool is_listed;
} KeyPath;

static void collect_paths(Buf *paths, const Keymap *map, const char *before)
{
    for (int i = 0; i < map->count; i++) {
        KeyPath path = {.binding = &map->bindings[i]};
        Buf key = {0};
        key_write(&key, path.binding->key);
        snprintf(path.keys, sizeof path.keys, "%s%s", before, path.binding->key == ' ' ? "<space>" : buf_string(&key));
        buf_free(&key);
        if (path.binding->menu)
            collect_paths(paths, path.binding->menu, path.keys);
        else
            buf_add(paths, &path, sizeof path);
    }
}

// Each command once, with all keys that run it.
static bool list_keys(void)
{
    Buf paths = {0};
    collect_paths(&paths, &normal_keys, "");
    KeyPath *path = (KeyPath *)paths.data;
    long count = paths.len / (long)sizeof *path;
    bool has_room = !paths.failed;
    for (long i = 0; i < count && has_room; i++) {
        const Binding *binding = path[i].binding;
        if (path[i].is_listed)
            continue;
        char keys[200] = "";
        for (long j = i; j < count; j++) {
            if (path[j].binding->run != binding->run)
                continue;
            path[j].is_listed = true;
            strncat(keys, j == i ? "" : " ", sizeof keys - strlen(keys) - 1);
            strncat(keys, path[j].keys, sizeof keys - strlen(keys) - 1);
        }
        has_room = picker_add(binding->help, keys, BY_KEY, binding);
    }
    buf_free(&paths);
    return has_room;
}

static bool list_typed(void)
{
    bool has_room = true;
    for (int i = 0; command_lists[i]; i++)
        for (const TypedCommand *command = command_lists[i]; command->name && has_room; command++) {
            Buf name = {0};
            buf_printf(&name, ":%s  %s", command->name, command->help);
            has_room = picker_add(buf_string(&name), "", BY_NAME, command);
            buf_free(&name);
        }
    return has_room;
}

static bool start_commands(void)
{
    if (!list_keys() || !list_typed())
        show_error("Out of memory");
    return true;
}

static void use_command(const PickerItem *item, PickedUse use)
{
    (void)use;
    if (item->line == BY_KEY)
        run_command(((const Binding *)item->what)->run);
    else
        run_or_type_command(((const TypedCommand *)item->what)->name);
}

static const PickerKind command_kind = {.start = start_commands, .use = use_command};

void pick_command(void)
{
    picker_open(&command_kind);
}
