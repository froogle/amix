// What each picker lists, and what happens to the one that is picked.
#include <string.h>

#include "buffers.h"
#include "commands.h"
#include "files.h"
#include "picker.h"
#include "splits.h"
#include "walk.h"

static bool make_room(PickedUse use)
{
    return use == OPEN_HERE || split_window(use == OPEN_BESIDE);
}

static void show_picked(Document *doc, PickedUse use)
{
    if (doc && make_room(use) && !show_document(doc))
        show_error("Out of memory");
}

// ---- Files

static Buf files_in; // empty, or it ends so that a name can follow
static Walk files;
static Buf file_name;

static void set_folder(Buf *to, const char *folder)
{
    long len = strlen(folder);
    bool can_follow = len == 0 || folder[len - 1] == '/' || folder[len - 1] == ':';
    buf_clear(to);
    buf_add_string(to, folder);
    if (!can_follow)
        buf_add_char(to, '/');
}

static bool start_files(void)
{
    walk_free(&files);
    walk_begin(&files, buf_string(&files_in));
    if (files_in.failed)
        show_error("Out of memory");
    return !files_in.failed;
}

#define FILES_AT_ONCE 10

static bool find_files(void)
{
    WalkState state = WALK_FOUND;
    bool has_room = true;
    for (int i = 0; i < FILES_AT_ONCE && state == WALK_FOUND && has_room; i++) {
        state = walk_next(&files, &file_name);
        if (state == WALK_FOUND)
            has_room = picker_add(buf_string(&file_name), "", 0, NULL);
    }
    if (files.failed)
        show_error("Out of memory");
    return state != WALK_ENDED && has_room;
}

static void pause_files(void)
{
    walk_pause(&files);
}

static void free_files(void)
{
    walk_free(&files);
    buf_free(&file_name);
}

static const char *path_of_file(const PickerItem *item)
{
    buf_clear(&file_name);
    buf_add(&file_name, files_in.data, files_in.len);
    buf_add_string(&file_name, item->name);
    return buf_string(&file_name);
}

static void use_file(const PickerItem *item, PickedUse use)
{
    show_picked(open_document(path_of_file(item)), use);
}

static Place place_of_file(const PickerItem *item)
{
    return (Place){NULL, path_of_file(item), -1};
}

static const PickerKind file_kind = {start_files, find_files, pause_files, free_files, use_file, place_of_file, true};

void pick_file_in(const char *folder)
{
    set_folder(&files_in, folder);
    picker_open(&file_kind);
}

void pick_file(void)
{
    pick_file_in("");
}

// ---- Folder by folder

static Buf explored; // in full, and it ends so that a name can follow

// Takes the last folder off the name. False when it is a whole disk.
static bool go_up(Buf *folder)
{
    long len = folder->len - 1;
    if (len <= 0 || folder->data[len] == ':')
        return false;
    while (folder->data[len - 1] != '/' && folder->data[len - 1] != ':')
        len--;
    folder->len = len;
    return true;
}

static bool can_go_up(void)
{
    Buf copy = explored;
    return go_up(&copy);
}

static bool start_exploring(void)
{
    Listing listing = {0};
    picker.heading = buf_string(&explored);
    if (explored.failed || !listing_open(&listing, picker.heading, true)) {
        show_error("%s: %s", picker.heading, explored.failed ? "Out of memory" : platform_problem());
        return false;
    }
    while (!listing_read(&listing) && !platform_escape_is_waiting()) {
    }
    bool has_room = !can_go_up() || picker_add("../", "", 0, NULL);
    for (long i = 0; i < listing_count(&listing) && has_room; i++) {
        bool is_folder;
        const char *name = listing_name(&listing, i, &is_folder);
        buf_clear(&file_name);
        buf_add_string(&file_name, name);
        if (is_folder)
            buf_add_char(&file_name, '/');
        has_room = picker_add(buf_string(&file_name), "", 0, NULL);
    }
    if (listing_failed(&listing))
        show_error("Out of memory");
    listing_free(&listing);
    return true;
}

static void add_to_path(Buf *path, const PickerItem *item)
{
    buf_clear(path);
    buf_add(path, explored.data, explored.len);
    if (strcmp(item->name, "../") == 0)
        go_up(path);
    else
        buf_add_string(path, item->name);
    buf_string(path);
}

static bool is_folder_item(const PickerItem *item)
{
    return item->name[strlen(item->name) - 1] == '/';
}

static const PickerKind explorer_kind;

static void use_explored(const PickerItem *item, PickedUse use)
{
    Buf path = {0};
    add_to_path(&path, item);
    if (path.failed) {
        show_error("Out of memory");
    } else if (is_folder_item(item)) {
        set_folder(&explored, path.data);
        picker_open(&explorer_kind);
    } else {
        show_picked(open_document(path.data), use);
    }
    buf_free(&path);
}

static Place place_explored(const PickerItem *item)
{
    if (is_folder_item(item))
        return (Place){NULL, NULL, -1};
    add_to_path(&file_name, item);
    return (Place){NULL, buf_string(&file_name), -1};
}

static void free_explorer(void)
{
    buf_free(&file_name);
}

static const PickerKind explorer_kind = {start_exploring, NULL, NULL, free_explorer, use_explored, place_explored, true};

void explore_folder(void)
{
    set_folder(&explored, buf_string(&ed.folder));
    picker_open(&explorer_kind);
}

void explore_folder_of_buffer(void)
{
    const Buf *path = &ed.view->doc->path;
    if (path->len == 0) {
        explore_folder();
        return;
    }
    buf_clear(&explored);
    buf_add(&explored, path->data, path->len);
    if (!explored.failed)
        go_up(&explored);
    picker_open(&explorer_kind);
}

// ---- Buffers, the last one used first

static bool start_buffers(void)
{
    long before = ed.uses + 1;
    for (;;) {
        const Document *next = NULL;
        for (const Document *doc = ed.documents; doc; doc = doc->next)
            if (doc->used_at < before && doc->used_at > 0 && (!next || doc->used_at > next->used_at))
                next = doc;
        if (!next)
            break;
        before = next->used_at;
        bool is_here = next == ed.view->doc;
        const char *flags = document_is_modified(next) ? is_here ? "+*" : "+" : is_here ? "*" : "";
        if (!picker_add(document_name(next), flags, 0, next))
            return true;
    }
    for (const Document *doc = ed.documents; doc; doc = doc->next)
        if (doc->used_at == 0 && !picker_add(document_name(doc), "", 0, doc))
            break;
    return true;
}

static void use_buffer(const PickerItem *item, PickedUse use)
{
    show_picked((Document *)item->what, use);
}

static Place place_of_buffer(const PickerItem *item)
{
    Document *doc = (Document *)item->what;
    const Text *t = &doc->text;
    for (const View *view = doc->views; view; view = view->next_on_doc)
        if (view->split) // so not that of the preview
            return (Place){doc, NULL, text_line_of(t, range_cursor(t, selection_primary(&view->selection)))};
    return (Place){doc, NULL, -1};
}

static const PickerKind buffer_kind = {start_buffers, NULL, NULL, NULL, use_buffer, place_of_buffer, true};

void pick_buffer(void)
{
    picker_open(&buffer_kind);
}

void free_pickers(void)
{
    picker_free();
    buf_free(&files_in);
    buf_free(&explored);
}
