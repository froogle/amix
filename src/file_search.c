#include "file_search.h"

#include <string.h>

#include "commands.h"
#include "picker.h"
#include "regex.h"
#include "walk.h"

#define SEARCHED_AT_ONCE 400
#define READ_AT_ONCE 4096
// A line longer than this is searched in parts.
#define LONGEST_LINE 32768

static enum { BETWEEN_FILES, FILE_WAITS, IN_FILE } phase;
static Regex *regex;
static Walk walk;
static Buf name;           // of the file that is searched
static PlatformFile *file; // NULL for one in a buffer
static Buf unsearched;     // what was read and isn't in the piece: the start of a line
static Text piece;         // some whole lines of it
static long lines_before;  // in the file, before the piece
static long searched_to;   // the line of the last hit in the file, or -1
static const Text *text;   // the piece, or that of a buffer
static long line_from;     // where to go on in it
static RegexSearch at;
static bool has_failed; // no memory for a piece, or for what is in a folder

static void leave_file(void)
{
    if (file)
        platform_close(file);
    file = NULL;
    text_free(&piece);
    buf_free(&unsearched);
    text = NULL;
}

void file_search_pause(void)
{
    walk_pause(&walk);
    leave_file();
    // It starts again, but what was found in it isn't given twice.
    if (phase == IN_FILE)
        phase = FILE_WAITS;
}

void file_search_free(void)
{
    leave_file();
    walk_free(&walk);
    regex_free(regex);
    regex = NULL;
    buf_free(&name);
    has_failed = false;
    phase = BETWEEN_FILES;
}

bool file_search_begin(const char *pattern, const char *folder)
{
    const char *problem;
    file_search_free();
    regex = pattern_as_typed(pattern, strlen(pattern), &problem);
    if (!regex) {
        show_error("Bad pattern: %s", problem);
        return false;
    }
    walk_begin(&walk, folder);
    return true;
}

Document *buffer_of_file(const char *wanted)
{
    for (Document *doc = ed.documents; doc; doc = doc->next)
        if (strcmp(buf_string(&doc->path), wanted) == 0)
            return doc;
    return NULL;
}

// ---- A piece of text

// No match crosses a line. When a pattern could, each line is searched alone.
static void search_from(long pos)
{
    long end = text_len(text);
    if (end > 0 && text_at(text, end - 1) == '\n')
        end--; // the empty line after it isn't one
    if (regex_crosses_lines(regex) && pos <= end)
        end = text_line_end(text, text_line_of(text, pos));
    line_from = pos;
    regex_search_init(&at, regex, text, pos, end);
}

// False when there is none.
static bool go_to_next_line(void)
{
    long line = text_line_of(text, line_from) + 1;
    bool is_last = line >= text_line_count(text) || text_line_start(text, line) == text_len(text);
    if (!is_last)
        search_from(text_line_start(text, line));
    return !is_last;
}

static bool add_hit(void)
{
    long line = lines_before + text_line_of(text, at.start);
    if (line <= searched_to)
        return true;
    searched_to = line;
    Buf shown = {0};
    buf_printf(&shown, ":%ld", line + 1);
    long len = name.len;
    buf_add(&name, shown.data, shown.len);
    has_failed = shown.failed || name.failed;
    bool has_room = !has_failed && picker_add(buf_string(&name), "", line, NULL);
    name.len = len;
    buf_free(&shown);
    return has_room;
}

// ---- A file

// How much of what was read can be searched: whole lines, or else a part of a
// very long one.
static long whole_lines(bool is_end)
{
    long len = unsearched.len;
    while (!is_end && len > 0 && unsearched.data[len - 1] != '\n')
        len--;
    return len > 0 || unsearched.len < LONGEST_LINE ? len : unsearched.len;
}

// False when the file is done. That it can't be read is no reason to stop.
static bool take_next_piece(void)
{
    static char chunk[READ_AT_ONCE];
    bool is_first = !text && unsearched.len == 0;
    long got = file ? platform_read(file, chunk, sizeof chunk) : 0;
    bool is_binary = is_first && got > 0 && memchr(chunk, '\0', got);
    if (!file || got < 0 || is_binary)
        return false;
    buf_add(&unsearched, chunk, got);
    long len = whole_lines(got == 0);
    if (text)
        lines_before += text_line_count(text) - 1;
    text_free(&piece);
    text = NULL;
    has_failed = unsearched.failed || (len > 0 && !text_init(&piece, unsearched.data, len));
    if (has_failed)
        return false;
    if (len > 0) {
        text = &piece;
        search_from(0);
        memmove(unsearched.data, unsearched.data + len, unsearched.len - len);
        unsearched.len -= len;
    }
    return got > 0 || text;
}

static bool open_file(void)
{
    Buf path = {0};
    buf_add_string(&path, walk.base);
    buf_add_string(&path, buf_string(&name));
    const Document *doc = buffer_of_file(buf_string(&path));
    has_failed = path.failed;
    platform_ask_for_disks(false);
    file = doc || path.failed ? NULL : platform_open(buf_string(&path));
    platform_ask_for_disks(true);
    buf_free(&path);
    lines_before = 0;
    if (doc) {
        text = &doc->text;
        if (text_len(text) == 0)
            return false;
        search_from(0);
        return true;
    }
    return file && take_next_piece();
}

// ---- All of them

static bool find_file(void)
{
    WalkState state = walk_next(&walk, &name);
    has_failed = walk.failed;
    if (state == WALK_FOUND) {
        phase = FILE_WAITS;
        searched_to = -1;
    }
    return state != WALK_ENDED;
}

static bool search_text(void)
{
    long budget = SEARCHED_AT_ONCE;
    SearchState state = text ? regex_search_next(&at, &budget) : SEARCH_ENDED;
    bool goes_on = true;
    if (state == SEARCH_GOING_ON)
        return true;
    if (state == SEARCH_FOUND) {
        if (!add_hit())
            return false;
        line_from = at.start;
        goes_on = go_to_next_line() || take_next_piece();
    } else {
        bool has_line = text && regex_crosses_lines(regex) && go_to_next_line();
        goes_on = has_line || take_next_piece();
    }
    if (!goes_on) {
        leave_file();
        phase = BETWEEN_FILES;
    }
    return true;
}

static bool search_more(void)
{
    switch (phase) {
    case BETWEEN_FILES:
        return find_file();
    case FILE_WAITS:
        phase = open_file() ? IN_FILE : BETWEEN_FILES;
        if (phase == BETWEEN_FILES)
            leave_file();
        return true;
    default:
        return search_text();
    }
}

bool file_search_work(void)
{
    bool goes_on = search_more();
    if (has_failed)
        show_error("Out of memory");
    return goes_on && !has_failed;
}
