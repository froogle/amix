#include "preview.h"

#include <string.h>

#include "editor.h"
#include "splits.h"

#define BYTES_AT_ONCE 4096
#define FIRST_PART 8192        // of a file, when no line is asked for
#define MOST_BYTES 100000      // to get to the line that is
#define LINES_AFTER 60         // more than a window shows below the middle

static enum { NOTHING, WAITS_FOR_REST, READING, SHOWN } phase;
static Place place;
static Buf path;        // of the file, as the caller's may go
static PlatformFile *file;
static Document own;    // with what was read of it
static View view;
static const char *note = "";

static void stop_reading(void)
{
    if (file)
        platform_close(file);
    file = NULL;
}

void preview_drop(void)
{
    stop_reading();
    view_detach(&view);
    document_free(&own);
    buf_free(&path);
    place = (Place){0};
    note = "";
    phase = NOTHING;
}

static void show_text(Document *doc)
{
    const Text *t = &doc->text;
    phase = SHOWN;
    if (!view_attach(&view, doc)) {
        note = "Out of memory";
        return;
    }
    long last = text_line_count(t) - 1, line = place.line < last ? place.line : last;
    if (line >= 0)
        view.selection.ranges[0] = range_make(text_line_start(t, line), text_line_end(t, line) + 1);
}

static bool is_shown_already(const Place *wanted)
{
    if (phase == NOTHING || wanted->line != place.line || wanted->doc != place.doc)
        return false;
    return wanted->doc || strcmp(wanted->path, buf_string(&path)) == 0;
}

void preview_show(Place wanted)
{
    bool is_nothing = !wanted.doc && !wanted.path;
    if (!is_nothing && is_shown_already(&wanted))
        return;
    preview_drop();
    if (is_nothing)
        return;
    place = wanted;
    if (wanted.doc) {
        show_text(wanted.doc);
        return;
    }
    buf_add_string(&path, wanted.path);
    phase = WAITS_FOR_REST;
}

// ---- Reading a file

bool preview_waits_for_rest(void)
{
    return phase == WAITS_FOR_REST;
}

bool preview_has_work(void)
{
    return phase == READING;
}

static void give_up(const char *why)
{
    stop_reading();
    document_free(&own);
    note = why;
    phase = SHOWN;
}

void preview_start(void)
{
    platform_ask_for_disks(false);
    file = platform_open(buf_string(&path));
    platform_ask_for_disks(true);
    phase = READING;
    if (!file)
        give_up("It can't be read");
    else if (!document_init(&own, "", 0))
        give_up("Out of memory");
}

static bool has_enough(void)
{
    const Text *t = &own.text;
    if (place.line < 0)
        return text_len(t) >= FIRST_PART;
    return text_line_count(t) > place.line + LINES_AFTER || text_len(t) >= MOST_BYTES;
}

static void finish_reading(void)
{
    stop_reading();
    if (text_line_count(&own.text) <= place.line && text_len(&own.text) >= MOST_BYTES) {
        give_up("Too far into a big file to show here");
        return;
    }
    document_set_language(&own, language_for(buf_string(&path)));
    show_text(&own);
}

bool preview_work(void)
{
    static char chunk[BYTES_AT_ONCE];
    long got = platform_read(file, chunk, sizeof chunk);
    bool is_binary = got > 0 && text_len(&own.text) == 0 && memchr(chunk, '\0', got);
    if (got < 0)
        give_up("It can't be read");
    else if (is_binary)
        give_up("No text");
    else if (!text_reserve(&own.text, got, count_newlines(chunk, got)))
        give_up("Out of memory");
    else
        text_replace(&own.text, text_len(&own.text), 0, chunk, got);
    if (phase == READING && (got == 0 || has_enough()))
        finish_reading();
    return phase == SHOWN;
}

// ---- For drawing

View *preview_view(void)
{
    return view.doc ? &view : NULL;
}

bool preview_has_mark(void)
{
    return place.line >= 0;
}

const char *preview_note(void)
{
    return note;
}
