#include "editor.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "buffers.h"
#include "commands.h"
#include "completion.h"
#include "files.h"
#include "output.h"
#include "picker.h"
#include "prompt.h"
#include "registers.h"
#include "settings.h"
#include "splits.h"
#include "theme.h"

#define MAX_COUNT 100000

Editor ed;

bool editor_init(int width, int height)
{
    memset(&ed, 0, sizeof ed);
    settings_use_defaults();
    ed.search_register = SEARCH_REGISTER;
    theme_use_default();
    buf_add_string(&ed.theme_name, "default");
    ed.theme_is_new = true;
    platform_current_folder(&ed.folder);
    ed.width = width;
    ed.height = height;
    Document *scratch = add_document("", 0);
    return scratch && splits_init(scratch, width, height - 1);
}

// The bottom row is for messages.
void editor_resize(int width, int height)
{
    ed.width = width;
    ed.height = height;
    splits_resize(width, height - 1);
    picker_resized();
}

void editor_free(void)
{
    prompt_cancel();
    free_pickers();
    output_close();
    buf_free(&prompt.line);
    splits_free();
    while (ed.documents)
        remove_document(ed.documents);
    buf_free(&ed.folder);
    buf_free(&ed.theme_name);
    buf_free(&ed.status);
    buf_free(&ed.pending);
    buf_free(&ed.insert_keys);
    buf_free(&ed.macro_keys);
    registers_free();
}

bool editor_is_closing(void)
{
    return ed.quit;
}

void editor_open_files(char **names, int count)
{
    int opened = 0;
    for (int i = 0; i < count; i++) {
        if (is_folder(names[i])) {
            pick_file_in(names[i]);
            continue;
        }
        Document *doc = open_document(names[i]);
        if (doc && ++opened == 1)
            show_document(doc);
    }
    bool has_bad_news = ed.status.len > 0 && ed.status_is_error; // such as a mistake in config.toml
    if (count > 0 && opened == count && !has_bad_news)
        show_status("Loaded %d file%s.", count, count == 1 ? "" : "s");
}

static void set_status(bool is_error, const char *format, va_list args)
{
    char text[400];
    vsnprintf(text, sizeof text, format, args);
    buf_clear(&ed.status);
    buf_add_string(&ed.status, text);
    ed.status_is_error = is_error;
}

void show_status(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    set_status(false, format, args);
    va_end(args);
}

void show_error(const char *format, ...)
{
    va_list args;
    va_start(args, format);
    set_status(true, format, args);
    va_end(args);
}

// ---- For commands

Text *current_text(void)
{
    return &ed.view->doc->text;
}

bool is_extending(void)
{
    return ed.mode == MODE_SELECT;
}

const char *line_ending(void)
{
    return ed.view->doc->crlf ? "\r\n" : "\n";
}

long repeat_count(void)
{
    return ed.count > 0 ? ed.count : 1;
}

int gutter_width(const View *view)
{
    bool is_preview = !view->split;
    if (ed.settings.line_numbers == LINE_NUMBERS_NONE || is_preview)
        return 0;
    int digits = 3;
    for (long lines = (last_real_line(&view->doc->text) + 1) / 1000; lines > 0; lines /= 10)
        digits++;
    bool room_for_text = view->width >= digits + 2 + 10;
    return room_for_text ? digits + 2 : 0;
}

static int text_width(const View *view)
{
    return view->width - gutter_width(view);
}

Layout view_layout(const View *view)
{
    return (Layout){ed.settings.soft_wrap ? text_width(view) : 0, view->doc->tab_width};
}

long shown_from(const View *view, long line)
{
    bool wraps = ed.settings.soft_wrap && !text_line_is_long(&view->doc->text, line);
    return wraps ? 0 : view->left;
}

void set_selection(Selection *next)
{
    if (next->failed) {
        show_error(next->count >= MAX_RANGES ? "Too many selections" : "Out of memory");
        selection_free(next);
        return;
    }
    selection_tidy(next, current_text());
    selection_free(&ed.view->selection);
    ed.view->selection = *next;
}

static void note_modified(void)
{
    Document **modified = ed.view->split->modified_docs;
    if (modified[0] == ed.view->doc)
        return;
    modified[1] = modified[0];
    modified[0] = ed.view->doc;
}

bool apply_edits(EditList *edits, Selection *after)
{
    bool too_many = after && after->count >= MAX_RANGES;
    bool ok = document_change(ed.view, edits, after);
    if (ok && edits->count > 0)
        note_modified();
    if (!ok)
        show_error(too_many ? "Too many selections" : "Out of memory");
    edit_free(edits);
    if (after)
        selection_free(after);
    return ok;
}

int current_register(void)
{
    return ed.chosen_register ? ed.chosen_register : DEFAULT_REGISTER;
}

void map_ranges(Range (*move)(Range r))
{
    Selection *selection = &ed.view->selection;
    for (long i = 0; i < selection->count; i++)
        selection->ranges[i] = move(selection->ranges[i]);
    selection_tidy(selection, current_text());
}

void move_repeatably(Range (*move)(Range r))
{
    ed.last_motion = move;
    ed.last_motion_count = repeat_count();
    map_ranges(move);
}

// Rows from the one at `top` down to `row`, giving up after `limit`.
static int rows_between(const Text *t, Layout layout, Row top, const Row *row, int limit)
{
    if (layout.width == 0)
        return row->line - top.line <= limit ? row->line - top.line : limit + 1;
    int count = 0;
    while (count <= limit && top.start < row->start && row_down(t, layout, &top))
        count++;
    return count;
}

static void scroll_across(View *view, const Row *row, long cursor)
{
    if (ed.settings.soft_wrap && !text_line_is_long(&view->doc->text, row->line)) {
        view->left = 0;
        return;
    }
    long column = row_column(&view->doc->text, view_layout(view), row, cursor);
    int width = text_width(view);
    long margin = width > 12 ? 5 : 0;
    if (column < view->left + margin)
        view->left = column > margin ? column - margin : 0;
    if (column >= view->left + width - margin)
        view->left = column - width + margin + 1;
}

void cursor_rows(const View *view, int *highest, int *lowest)
{
    int above = (view->height - 1) / 2, below = view->height / 2;
    *highest = ed.settings.scrolloff < above ? ed.settings.scrolloff : above;
    *lowest = view->height - 1 - (ed.settings.scrolloff < below ? ed.settings.scrolloff : below);
}

static void bring_in_view(View *view, bool to_center)
{
    Text *t = &view->doc->text;
    Layout layout = view_layout(view);
    long cursor = range_cursor(t, selection_primary(&view->selection));
    Row row = row_at(t, layout, cursor);
    Row top = row_at(t, layout, view->top);
    int highest, lowest;
    cursor_rows(view, &highest, &lowest);

    int distance = top.start <= row.start ? rows_between(t, layout, top, &row, lowest) : -1;
    if (distance < highest || distance > lowest) {
        int above = to_center ? (view->height - 1) / 2 : distance < highest ? highest : lowest;
        top = row;
        for (int i = above; i > 0 && row_up(t, layout, &top); i--) {
        }
    }
    view->top = top.start;
    scroll_across(view, &row, cursor);
}

void scroll_to_cursor(View *view)
{
    bring_in_view(view, false);
}

void scroll_to_found(View *view)
{
    bring_in_view(view, true);
}

// ---- Keys

static const Binding *find_binding(const Keymap *map, int key)
{
    for (int i = 0; i < map->count; i++)
        if (map->bindings[i].key == key)
            return &map->bindings[i];
    return NULL;
}

static bool take_digit(int key)
{
    bool digit = key >= '1' && key <= '9';
    if (!digit && !(key == '0' && ed.count > 0))
        return false;
    ed.count = ed.count * 10 + key - '0';
    if (ed.count > MAX_COUNT)
        ed.count = MAX_COUNT;
    return true;
}

static void end_command(void)
{
    bool waiting = ed.menu || ed.on_key;
    if (waiting)
        return;
    ed.count = 0;
    ed.chosen_register = 0;
}

void run_command(void (*run)(void))
{
    Mode before = ed.mode;
    run();
    // A macro that ends in insert mode got there by a command of its own.
    if (ed.mode == MODE_INSERT && before != MODE_INSERT && run != replay_macro) {
        ed.insert_entry = run;
        buf_clear(&ed.insert_keys);
    }
}

static void normal_key(int key)
{
    const Keymap *start = ed.sticky_menu ? ed.sticky_menu : &normal_keys;
    const Keymap *map = ed.menu ? ed.menu : start;
    // A menu may have keys that are digits, but most don't: g3g is 3gg.
    if (!find_binding(map, key) && take_digit(key))
        return;
    ed.menu = NULL;
    key_write(&ed.pending, key);
    const Binding *binding = find_binding(map, key);
    if (key == KEY_ESC && map == start) {
        ed.sticky_menu = NULL;
        exit_select_mode();
    } else if (binding && binding->menu && binding->menu->is_sticky)
        ed.sticky_menu = binding->menu;
    else if (binding && binding->menu)
        ed.menu = binding->menu;
    else if (binding)
        run_command(binding->run);
    // Choosing a register is only the start of a command.
    if (!(binding && binding->run == select_register))
        end_command();
}

bool editor_takes_alt(int letter)
{
    if (ed.on_key)
        return false;
    if (prompt.is_open)
        return prompt_takes_alt(letter);
    return ed.mode != MODE_INSERT || letter == 'd';
}

// Esc closes the box with a command's output, and these two scroll it.
static bool is_for_output(int key)
{
    bool is_waiting = ed.mode == MODE_INSERT || prompt.is_open || ed.on_key || ed.menu;
    return output_is_open() && !is_waiting && (key == KEY_ESC || key == CTRL('d') || key == CTRL('u'));
}

static void output_key(int key)
{
    if (key == KEY_ESC)
        output_close();
    else
        output_scroll(key == CTRL('d') ? 5 : -5);
}

void editor_key(int key)
{
    buf_clear(&ed.status);
    highlight_go_on();
    ed.ticks_rested = 0;
    if (ed.macro_register && ed.replay_depth == 0)
        key_write(&ed.macro_keys, key);
    if (ed.on_key) {
        void (*on_key)(int) = ed.on_key;
        void (*on_escape)(void) = ed.on_escape;
        ed.on_key = NULL;
        ed.on_escape = NULL;
        ed.on_key_hints = NULL;
        if (ed.mode == MODE_INSERT)
            buf_add(&ed.insert_keys, &key, sizeof key);
        if (key != KEY_ESC)
            on_key(key);
        else if (on_escape)
            on_escape();
        if (on_key != use_register || key == KEY_ESC)
            end_command();
    } else if (is_for_output(key)) {
        output_key(key);
    } else if (picker.is_open) {
        picker_key(key);
    } else if (prompt.is_open) {
        prompt_key(key);
    } else if (ed.mode == MODE_INSERT) {
        insert_key(key);
    } else {
        normal_key(key);
    }
    if (!ed.menu && !ed.on_key)
        buf_clear(&ed.pending);
    if (ed.mode != MODE_INSERT)
        document_commit(ed.view);
    scroll_to_cursor(ed.view);
}

bool editor_wants_ticks(void)
{
    return (hints_exist() || completion_is_wanted() || picker_waits_for_rest()) && ed.ticks_rested < TICKS_BEFORE_HINTS;
}

bool editor_tick(void)
{
    bool is_due = editor_wants_ticks() && ++ed.ticks_rested == TICKS_BEFORE_HINTS;
    if (is_due && completion_is_wanted())
        return completion_start();
    if (is_due && picker_waits_for_rest())
        picker_rested();
    return is_due;
}

// ---- Work that can wait

#define BYTES_AT_ONCE 250

long last_line_shown(const View *view)
{
    return text_line_of(&view->doc->text, view->top) + view->height;
}

// A shown view whose text has lines without colours, or NULL.
static View *view_to_colour(void)
{
    View *beside = picker.is_open ? preview_view() : NULL;
    if (beside && !highlight_is_done(beside->doc) && text_first_stale(&beside->doc->text) <= last_line_shown(beside))
        return beside;
    for (Split *split = first_split(); split; split = next_split(split))
        if (!highlight_is_done(split->view->doc))
            return split->view;
    return NULL;
}

bool editor_has_work(void)
{
    return pattern_has_work() || picker_has_work() || completion_has_work() || view_to_colour() != NULL;
}

bool editor_work(void)
{
    if (pattern_has_work())
        return pattern_work();
    if (picker_has_work())
        return picker_work();
    if (completion_has_work())
        return completion_work();
    View *view = view_to_colour();
    if (!view)
        return false;
    Document *doc = view->doc;
    long first = text_first_stale(&doc->text);
    highlight_work(doc, BYTES_AT_ONCE);
    long next = text_first_stale(&doc->text);
    for (view = doc->views; view; view = view->next_on_doc)
        if (first <= last_line_shown(view) && (next > last_line_shown(view) || highlight_is_done(doc)))
            return true;
    return false;
}
