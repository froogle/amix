// What each picker lists, and what happens to the one that is picked.
#include <string.h>

#include "buffers.h"
#include "commands.h"
#include "file_search.h"
#include "files.h"
#include "picker.h"
#include "program_objects.h"
#include "splits.h"
#include "walk.h"

static bool make_room(PickedUse use)
{
    return use == OPEN_HERE || split_window(use == OPEN_BESIDE);
}

static bool show_picked(Document *doc, PickedUse use)
{
    if (!doc || !make_room(use))
        return false;
    if (!show_document(doc))
        show_error("Out of memory");
    exit_select_mode();
    return ed.view->doc == doc;
}

// Takes over what is in it.
static void select_in_middle(Selection *next)
{
    set_selection(next);
    scroll_to_found(ed.view);
}

static void select_range(Range range)
{
    Selection next = {0};
    selection_add(&next, range);
    select_in_middle(&next);
}

// ---- Files

static Buf files_in; // in full, and it ends so that a name can follow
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

static const PickerKind file_kind = {
    .start = start_files, .work = find_files, .pause = pause_files, .free = free_files, .use = use_file, .place = place_of_file,
    .shows_ends = true, .is_kept = true};

void pick_file_in(const char *folder)
{
    Buf full = {0};
    if (platform_full_name(folder, &full)) {
        set_folder(&files_in, buf_string(&full));
        picker_open(&file_kind);
    } else {
        show_error("%s: %s", folder, platform_problem());
    }
    buf_free(&full);
}

void pick_file(void)
{
    set_folder(&files_in, buf_string(&ed.folder));
    picker_open(&file_kind);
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

static Listing listing;
static long listed; // how many of those are in the list

static bool start_exploring(void)
{
    listed = 0;
    picker.heading = buf_string(&explored);
    if (explored.failed || !listing_open(&listing, picker.heading, true)) {
        show_error("%s: %s", picker.heading, explored.failed ? "Out of memory" : platform_problem());
        return false;
    }
    if (can_go_up())
        picker_add("../", "", 0, NULL);
    return true;
}

static bool explore_more(void)
{
    bool has_room = true;
    if (!listing_read(&listing))
        return true;
    for (int i = 0; i < FILES_AT_ONCE && listed < listing_count(&listing) && has_room; i++) {
        bool is_folder;
        const char *name = listing_name(&listing, listed++, &is_folder);
        buf_clear(&file_name);
        buf_add_string(&file_name, name);
        if (is_folder)
            buf_add_char(&file_name, '/');
        has_room = picker_add(buf_string(&file_name), "", 0, NULL);
    }
    if (listing_failed(&listing) || file_name.failed)
        show_error("Out of memory");
    return listed < listing_count(&listing) && has_room;
}

static void stop_exploring(void)
{
    listing_free(&listing);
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
    stop_exploring();
    buf_free(&file_name);
}

static const PickerKind explorer_kind = {
    .start = start_exploring, .work = explore_more, .pause = stop_exploring, .free = free_explorer, .use = use_explored,
    .place = place_explored, .shows_ends = true, .is_soon_done = true};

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

static const PickerKind buffer_kind = {
    .start = start_buffers, .use = use_buffer, .place = place_of_buffer, .shows_ends = true};

void pick_buffer(void)
{
    picker_open(&buffer_kind);
}

// ---- What a pattern finds in all files

static bool start_search(void)
{
    if (files_in.failed)
        show_error("Out of memory");
    return !files_in.failed; // it begins once there is a pattern
}

static bool begin_search(const char *pattern)
{
    return file_search_begin(pattern, buf_string(&files_in));
}

static const char *file_of_hit(const PickerItem *item)
{
    path_of_file(item);
    if (!file_name.failed)
        *strrchr(file_name.data, ':') = '\0';
    return buf_string(&file_name);
}

static void use_hit(const PickerItem *item, PickedUse use)
{
    const char *file = file_of_hit(item);
    long line = item->line;
    Document *doc = buffer_of_file(file);
    if (!doc)
        doc = open_document(file);
    if (!doc)
        return;
    save_jump();
    if (!show_picked(doc, use))
        return;
    // The file may have become shorter.
    long last = text_line_count(&doc->text) - 1;
    line = line < last ? line : last;
    select_range(range_make(text_line_start(&doc->text, line), text_line_start(&doc->text, line + 1)));
}

static Place place_of_hit(const PickerItem *item)
{
    const char *file = file_of_hit(item);
    Document *doc = buffer_of_file(file);
    return (Place){doc, doc ? NULL : file, item->line};
}

static void free_search(void)
{
    file_search_free();
    buf_free(&file_name);
}

static const PickerKind search_kind = {
    .start = start_search, .work = file_search_work, .search = begin_search, .pause = file_search_pause,
    .free = free_search, .use = use_hit, .place = place_of_hit, .shows_ends = true, .is_kept = true};

void search_all_files(void)
{
    set_folder(&files_in, buf_string(&ed.folder));
    picker_open(&search_kind);
}

// ---- The functions and classes of a program

#define SHOWN_OF_TEXT 100

static const int symbol_kinds[] = {'f', 't'};
#define SYMBOL_KINDS 2

static Document *symbols_of;
static Buf heads; // where each is without its body, as Spans
static struct {
    bool is_known;
    Span next;
    long after; // the last one given starts here, or -1
} coming[SYMBOL_KINDS];

// The text in from..to on one line, not all of it when it is long.
static void add_on_one_line(Buf *to, const Text *t, long from, long end)
{
    bool was_blank = to->len == 0;
    for (long pos = from; pos < end && to->len < SHOWN_OF_TEXT; pos++) {
        int c = text_at(t, pos);
        bool is_blank = is_blank_char(c) || c == '\r' || c == '\n';
        if (!is_blank)
            buf_add_char(to, c);
        else if (!was_blank)
            buf_add_char(to, ' ');
        was_blank = is_blank;
    }
}

static bool has_symbols(void)
{
    bool has_functions = has_objects(ed.view->doc, 'f');
    if (!has_functions)
        show_error("Only programs in C, C++ and Python have symbols");
    return has_functions;
}

static bool start_symbols(void)
{
    if (!has_symbols())
        return false;
    symbols_of = ed.view->doc;
    buf_clear(&heads);
    for (int i = 0; i < SYMBOL_KINDS; i++) {
        coming[i].is_known = false;
        coming[i].after = -1;
    }
    return true;
}

static Span symbol_after(long pos, int kind)
{
    Span at_start = pos < 0 ? object_round(symbols_of, 0, kind, true) : NO_SPAN;
    return at_start.from == 0 ? at_start : object_after(symbols_of, pos < 0 ? 0 : pos, kind);
}

static Span head_of(Span all)
{
    const Text *t = &symbols_of->text;
    if (symbols_of->language == &language_python)
        return (Span){all.from, text_line_end(t, text_line_of(t, all.from))};
    Reader reader = reader_at(symbols_of, all.to - 1);
    long body = text_at(t, all.to - 1) == '}' ? match_in_code(&reader, all.to - 1) : -1;
    return (Span){all.from, trim_end(t, all.from, body > all.from ? body : all.to)};
}

static bool add_symbol(Span all)
{
    const Text *t = &symbols_of->text;
    Span head = head_of(all);
    Buf name = {0};
    add_on_one_line(&name, t, head.from, head.to);
    // For `typedef struct { ... } Name`.
    long after = all.to;
    while (is_blank_char(text_at(t, after)))
        after++;
    if (!strchr(buf_string(&name), ' ') && word_end(t, after) > after) {
        buf_add_char(&name, ' ');
        add_on_one_line(&name, t, after, word_end(t, after));
    }
    long number = heads.len / (long)sizeof head;
    buf_add(&heads, &head, sizeof head);
    bool is_kept = !name.failed && !heads.failed;
    if (!is_kept)
        show_error("Out of memory");
    bool has_room = is_kept && picker_add(buf_string(&name), "", number, NULL);
    buf_free(&name);
    return has_room;
}

static bool find_symbol(void)
{
    for (int i = 0; i < SYMBOL_KINDS; i++)
        if (!coming[i].is_known) {
            coming[i].next = symbol_after(coming[i].after, symbol_kinds[i]);
            coming[i].is_known = true;
            return true;
        }
    long function = coming[0].next.from, class = coming[1].next.from;
    if (function < 0 && class < 0) {
        // Without memory for the colours, it isn't known what is code.
        if (symbols_of->states.failed)
            show_error("Out of memory");
        return false;
    }
    int first = function < 0 || (class >= 0 && class < function) ? 1 : 0;
    coming[first].is_known = false;
    coming[first].after = coming[first].next.from;
    return add_symbol(coming[first].next);
}

static Span head_of_item(const PickerItem *item)
{
    return ((const Span *)heads.data)[item->line];
}

static void use_symbol(const PickerItem *item, PickedUse use)
{
    Span head = head_of_item(item);
    save_jump();
    if (show_picked(symbols_of, use))
        select_range(range_make(head.to, head.from));
}

static Place place_of_symbol(const PickerItem *item)
{
    return (Place){symbols_of, NULL, text_line_of(&symbols_of->text, head_of_item(item).from)};
}

static void free_symbols(void)
{
    buf_free(&heads);
}

static const PickerKind symbol_kind = {
    .start = start_symbols, .work = find_symbol, .free = free_symbols, .use = use_symbol, .place = place_of_symbol};

void pick_symbol(void)
{
    if (has_symbols()) // or else the last picker stays
        picker_open(&symbol_kind);
}

// ---- Jumps of this split, the last one first

static long line_of_jump(const Jump *jump)
{
    const Text *t = &jump->doc->text;
    return text_line_of(t, range_cursor(t, selection_primary(&jump->selection)));
}

static bool start_jumps(void)
{
    const JumpList *jumps = &ed.view->split->jumps;
    bool has_room = true;
    for (int i = jumps->count - 1; i >= 0 && has_room; i--) {
        const Jump *jump = jumps->places[i];
        Range range = selection_primary(&jump->selection);
        Buf name = {0}, selected = {0};
        buf_printf(&name, "%s:%ld", document_name(jump->doc), line_of_jump(jump) + 1);
        add_on_one_line(&selected, &jump->doc->text, range_from(range), range_to(range));
        has_room = picker_add(buf_string(&name), buf_string(&selected), 0, jump);
        buf_free(&name);
        buf_free(&selected);
    }
    return true;
}

static void use_jump(const PickerItem *item, PickedUse use)
{
    const Jump *jump = item->what;
    Document *doc = jump->doc;
    Selection selection;
    if (!selection_copy(&selection, &jump->selection)) {
        show_error("Out of memory");
        return;
    }
    save_jump(); // which may push the picked one out of the list
    if (show_picked(doc, use))
        select_in_middle(&selection);
    else
        selection_free(&selection);
}

static Place place_of_jump(const PickerItem *item)
{
    const Jump *jump = item->what;
    return (Place){jump->doc, NULL, line_of_jump(jump)};
}

static const PickerKind jump_kind = {
    .start = start_jumps, .use = use_jump, .place = place_of_jump, .shows_ends = true};

void pick_jump(void)
{
    picker_open(&jump_kind);
}

void free_pickers(void)
{
    picker_free();
    buf_free(&files_in);
    buf_free(&explored);
}
