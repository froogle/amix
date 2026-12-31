// Going to a file by its name: one that was typed, or one that is in the text.
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "buffers.h"
#include "commands.h"
#include "files.h"
#include "splits.h"

typedef struct {
    long line, column; // from 1; 0 when the name didn't say
} Place;

static bool is_file(const char *path)
{
    FileInfo info;
    return platform_file_info(path, &info) && info.exists && !info.is_folder;
}

// Takes the :12 off the end. 0 when there is none.
static long take_number(char *name)
{
    char *start = name + strlen(name);
    while (start > name && isdigit((unsigned char)start[-1]))
        start--;
    bool is_number = *start && start - 1 > name && start[-1] == ':';
    if (!is_number)
        return 0;
    start[-1] = '\0';
    return atol(start);
}

// The name as seen from the folder of the file `beside`, or from where we are.
static bool find_from(const char *beside, const char *name, Buf *path)
{
    buf_clear(path);
    if (beside && !platform_name_beside(beside, name, path)) {
        show_error("%s", platform_problem());
        return false;
    }
    if (!beside)
        buf_add_string(path, name);
    buf_string(path);
    if (path->failed)
        show_error("Out of memory");
    return !path->failed;
}

// The numbers only count when there is a file without them: DF0:12 is one itself.
static bool find_place(const char *beside, const char *name, Buf *path, Place *place)
{
    Buf shorter = {0};
    buf_add_string(&shorter, name);
    buf_string(&shorter);
    bool found = false;
    long second = shorter.failed ? 0 : take_number(shorter.data);
    long first = second ? take_number(shorter.data) : 0;
    // Without both first: an Amiga asked about a.c:12 wants a disk called a.c.
    if (first) {
        *place = (Place){first, second};
        found = find_from(beside, shorter.data, path) && is_file(path->data);
        shorter.data[strlen(shorter.data)] = ':'; // back to a.c:12
    }
    if (second && !found) {
        *place = (Place){second, 0};
        found = find_from(beside, shorter.data, path) && is_file(path->data);
    }
    buf_free(&shorter);
    if (found)
        return true;
    *place = (Place){0, 0};
    return find_from(beside, name, path);
}

static void go_to_place(Place place)
{
    go_to_line_number(place.line);
    const Text *t = current_text();
    long line = text_line_of(t, range_cursor(t, selection_primary(&ed.view->selection)));
    long pos = text_line_start(t, line), end = text_line_end(t, line);
    for (long column = 1; column < place.column && pos < end; column++)
        pos = text_next(t, pos);
    Selection there = {0};
    selection_add(&there, range_make(pos, text_next(t, pos)));
    set_selection(&there);
}

static bool open_from(const char *beside, const char *name)
{
    Buf path = {0};
    Place place;
    // What is before a : may be anything, and no disk.
    platform_ask_for_disks(false);
    bool ok = find_place(beside, name, &path, &place);
    bool leads_to_folder = ok && is_folder(path.data);
    Document *doc = ok && !leads_to_folder ? open_document(path.data) : NULL;
    platform_ask_for_disks(true);
    if (leads_to_folder)
        pick_file_in(path.data);
    buf_free(&path);
    if (!doc)
        return false;
    if (!show_document(doc)) {
        show_error("Out of memory");
        return false;
    }
    if (place.line > 0)
        go_to_place(place);
    return true;
}

bool open_place(const char *name)
{
    return open_from(NULL, name);
}

// ---- Names in the text

static bool is_in_a_name(int c)
{
    return c > 0 && (isalnum(c) || c >= 0xa0 || strchr("/\\.-_+#$%{}[]:!~=", c));
}

// What is selected, or when that is one character, the name it is in.
static Range name_round(const Text *t, Range r)
{
    long from = range_from(r), to = range_to(r);
    bool is_single = ed.view->selection.count == 1 && to <= text_next(t, from);
    if (!is_single)
        return r;
    while (is_in_a_name(text_at(t, from - 1)))
        from--;
    while (is_in_a_name(text_at(t, to)) && is_in_a_name(text_at(t, to - 1)))
        to++;
    while (to > from && text_at(t, to - 1) == ':')
        to--; // from a compiler: a.c:12: error
    return range_make(from, to);
}

// The names, one after another, each ended by a zero.
static Buf names_selected(void)
{
    const Text *t = current_text();
    const Selection *s = &ed.view->selection;
    Buf names = {0};
    for (long i = 0; i < s->count; i++) {
        Range r = name_round(t, s->ranges[i]);
        long from = range_from(r), to = range_to(r);
        while (from < to && isspace(text_at(t, from)))
            from++;
        while (to > from && isspace(text_at(t, to - 1)))
            to--;
        if (from == to || !buf_reserve(&names, to - from + 1))
            continue;
        text_copy(t, from, to - from, names.data + names.len);
        names.len += to - from;
        buf_add_char(&names, '\0');
    }
    return names;
}

// A name in a file is seen from where that file is, as for #include.
static void open_selected(bool splits, bool side_by_side)
{
    Buf names = names_selected(), path = {0};
    // Kept apart, as an unused buffer goes away once another is shown.
    const Buf *here = &ed.view->doc->path;
    buf_add(&path, here->data, here->len);
    if (names.failed || path.failed)
        show_error("Out of memory");
    else if (names.len == 0)
        show_error("There is no file name here");
    else
        for (const char *name = names.data; name < names.data + names.len; name += strlen(name) + 1)
            if ((splits && !split_window(side_by_side)) || !open_from(path.len ? buf_string(&path) : NULL, name))
                break;
    buf_free(&names);
    buf_free(&path);
}

void goto_file(void)
{
    open_selected(false, false);
}

void goto_file_below(void)
{
    open_selected(true, false);
}

void goto_file_beside(void)
{
    open_selected(true, true);
}
