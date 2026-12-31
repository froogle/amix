// Typed commands for files, buffers and splits.
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "buffers.h"
#include "commands.h"
#include "files.h"
#include "settings.h"
#include "splits.h"
#include "typed.h"

// ---- Changing a document that may not be in any split

static bool change_document(Document *doc, EditList *edits)
{
    View hidden = {0};
    View *view = ed.view->doc == doc ? ed.view : doc->views;
    if (!view && view_attach(&hidden, doc))
        view = &hidden;
    bool changed = view && document_change(view, edits, NULL);
    if (changed)
        document_commit(view);
    else
        show_error("Out of memory");
    view_detach(&hidden);
    edit_free(edits);
    return changed;
}

// ---- Saving

static bool end_last_line(Document *doc)
{
    long len = text_len(&doc->text);
    bool is_needed = ed.settings.insert_final_newline && document_is_modified(doc) && len > 0 && text_at(&doc->text, len - 1) != '\n';
    if (!is_needed)
        return true;
    EditList edits = {0};
    const char *ending = doc->crlf ? "\r\n" : "\n";
    edit_add(&edits, len, len, ending, strlen(ending));
    return change_document(doc, &edits);
}

static bool save(Document *doc, const char *path, bool force)
{
    return end_last_line(doc) && save_document(doc, path, force);
}

static bool save_this(const CommandLine *line)
{
    return save(ed.view->doc, line->count ? line->words[0] : NULL, line->force);
}

static void write_file(const CommandLine *line)
{
    save_this(line);
}

static void update(const CommandLine *line)
{
    if (document_is_modified(ed.view->doc))
        save_this(line);
}

// One that can't be saved doesn't keep the others from it.
static bool save_all(bool force)
{
    bool all_saved = true;
    Buf problem = {0};
    for (Document *doc = ed.documents; doc; doc = doc->next)
        if (document_is_modified(doc) && !save(doc, NULL, force)) {
            if (all_saved)
                buf_add_string(&problem, buf_string(&ed.status));
            all_saved = false;
        }
    if (!all_saved)
        show_error("%s", buf_string(&problem));
    buf_free(&problem);
    return all_saved;
}

static void write_all(const CommandLine *line)
{
    save_all(line->force);
}

// ---- Leaving

static void quit(const CommandLine *line)
{
    if (!line->force)
        close_window();
    else if (ed.view->split->parent)
        close_split(ed.view->split);
    else
        ed.quit = true;
}

static void quit_all(const CommandLine *line)
{
    if (line->force)
        ed.quit = true;
    else
        editor_close();
}

static void write_quit(const CommandLine *line)
{
    if (save_this(line))
        close_window();
}

static void write_quit_all(const CommandLine *line)
{
    if (save_all(line->force))
        editor_close();
}

// ---- Buffers

// Close every buffer that `wanted` picks. Without force, one that isn't saved stays.
static void close_buffers(bool (*wanted)(const Document *doc), bool force)
{
    int unsaved = 0;
    Document *first_unsaved = NULL;
    Buf names = {0};
    for (Document *doc = ed.documents, *next; doc; doc = next) {
        next = doc->next;
        if (!wanted(doc))
            continue;
        if (force || !document_is_modified(doc)) {
            if (!close_document(doc))
                break;
            continue;
        }
        buf_printf(&names, "%s%s", unsaved++ ? ", " : "", document_name(doc));
        first_unsaved = first_unsaved ? first_unsaved : doc;
    }
    if (unsaved) {
        show_document(first_unsaved);
        show_error("%d unsaved buffer%s remaining: %s", unsaved, unsaved == 1 ? "" : "s", buf_string(&names));
    }
    buf_free(&names);
}

static const Document *this_one;

static bool is_this(const Document *doc)
{
    return doc == this_one;
}

static bool is_another(const Document *doc)
{
    return doc != this_one;
}

static bool is_any(const Document *doc)
{
    (void)doc;
    return true;
}

static Document *buffer_named(const char *name)
{
    for (Document *doc = ed.documents; doc; doc = doc->next)
        if (strcmp(document_name(doc), name) == 0)
            return doc;
    return already_open(name);
}

static void close_buffer(const CommandLine *line)
{
    this_one = ed.view->doc;
    if (line->count == 0)
        close_buffers(is_this, line->force);
    for (int i = 0; i < line->count; i++) {
        this_one = buffer_named(line->words[i]);
        if (this_one)
            close_buffers(is_this, line->force);
        else
            show_error("cannot close non-existent buffers: '%s'", line->words[i]);
    }
}

static void close_other_buffers(const CommandLine *line)
{
    this_one = ed.view->doc;
    close_buffers(is_another, line->force);
}

static void close_all_buffers(const CommandLine *line)
{
    close_buffers(is_any, line->force);
}

static void write_close_buffer(const CommandLine *line)
{
    if (!save_this(line))
        return;
    this_one = ed.view->doc;
    close_buffers(is_this, false);
}

static void next_buffer(const CommandLine *line)
{
    (void)line;
    goto_next_buffer();
}

static void previous_buffer(const CommandLine *line)
{
    (void)line;
    goto_previous_buffer();
}

static void show_new_buffer(const char *text, long len)
{
    Document *doc = add_document(text, len);
    if (!doc || !show_document(doc)) {
        if (doc)
            remove_document(doc);
        show_error("Out of memory");
    }
}

static void new_buffer(const CommandLine *line)
{
    (void)line;
    show_new_buffer("", 0);
}

static void open_tutor(const CommandLine *line)
{
    static const char tutor[] =
#include "../build/tutor.h"
        ;
    (void)line;
    show_new_buffer(tutor, sizeof tutor - 1);
}

// ---- Opening

static void open_files(const CommandLine *line)
{
    for (int i = 0; i < line->count; i++)
        open_place(line->words[i]);
}

static void split_with(const CommandLine *line, bool side_by_side)
{
    if (split_window(side_by_side))
        open_files(line);
}

static void split_beside(const CommandLine *line)
{
    split_with(line, true);
}

static void split_under(const CommandLine *line)
{
    split_with(line, false);
}

static void new_split_beside(const CommandLine *line)
{
    (void)line;
    split_right_with_scratch();
}

static void new_split_under(const CommandLine *line)
{
    (void)line;
    split_below_with_scratch();
}

static bool read_whole(const char *path, Buf *text)
{
    Buf problem = {0};
    bool ok = read_small_file(path, text, &problem);
    if (!ok)
        show_error("%s", buf_string(&problem));
    buf_free(&problem);
    return ok;
}

static bool is_file(const char *path)
{
    FileInfo info;
    return platform_file_info(path, &info) && info.exists && !info.is_folder;
}

static void read_file(const CommandLine *line)
{
    Buf text = {0};
    if (!is_file(line->words[0])) {
        show_error("'read': path is not a file: \"%s\"", line->words[0]);
        return;
    }
    if (read_whole(line->words[0], &text)) {
        const Selection *s = &ed.view->selection;
        EditList edits = {0};
        for (long i = 0; i < s->count; i++)
            edit_add(&edits, s->ranges[i].head, s->ranges[i].head, text.data, text.len);
        apply_edits(&edits, NULL);
    }
    buf_free(&text);
}

// ---- Going back to what is on disk

// Replace only from the first difference to the last, so that cursors stay.
static bool become(Document *doc, const Buf *fresh)
{
    const Text *t = &doc->text;
    long len = text_len(t), shorter = len < fresh->len ? len : fresh->len;
    long same = 0, same_end = 0;
    while (same < shorter && text_at(t, same) == (unsigned char)fresh->data[same])
        same++;
    while (same_end < shorter - same && text_at(t, len - 1 - same_end) == (unsigned char)fresh->data[fresh->len - 1 - same_end])
        same_end++;
    if (same == len && same == fresh->len)
        return true;
    // Not between the CR and LF of a line break.
    bool follows_cr = text_at(t, len - same_end - 1) == '\r' || (same_end < fresh->len && fresh->data[fresh->len - same_end - 1] == '\r');
    if (same_end > 0 && follows_cr)
        same_end--;
    EditList edits = {0};
    edit_add(&edits, same, len - same_end, fresh->data + same, fresh->len - same - same_end);
    return change_document(doc, &edits);
}

static bool reload_document(Document *doc)
{
    Buf text = {0};
    FileInfo there;
    if (doc->path.len == 0 || !is_file(doc->path.data)) {
        show_error("%s isn't on disk", document_name(doc));
        return false;
    }
    bool ok = platform_file_info(doc->path.data, &there) && read_whole(doc->path.data, &text) && become(doc, &text);
    if (ok) {
        doc->on_disk = there;
        doc->crlf = text_uses_crlf(&doc->text);
        document_mark_saved(doc);
    }
    buf_free(&text);
    return ok;
}

static void reload(const CommandLine *line)
{
    (void)line;
    reload_document(ed.view->doc);
}

static void reload_all(const CommandLine *line)
{
    (void)line;
    for (Document *doc = ed.documents; doc; doc = doc->next)
        if (doc->path.len > 0)
            reload_document(doc);
}

static void move_file(const CommandLine *line)
{
    if (ed.view->doc->path.len == 0)
        show_error("Scratch buffer cannot be moved. Use :write instead");
    else
        rename_document(ed.view->doc, line->words[0]);
}

// ---- Folders and settings

static void show_folder(const CommandLine *line)
{
    (void)line;
    show_status("Current working directory is %s", buf_string(&ed.folder));
}

static void change_folder(const CommandLine *line)
{
    Buf now = {0};
    if (!platform_change_folder(line->words[0]) || !platform_current_folder(&now)) {
        show_error("Could not change working directory to '%s': %s", line->words[0], platform_problem());
        buf_free(&now);
        return;
    }
    buf_free(&ed.folder);
    ed.folder = now;
    show_status("Current working directory is now %s", buf_string(&ed.folder));
}

static void open_settings(const CommandLine *line)
{
    (void)line;
    Buf name = {0};
    settings_file_name(&name);
    Document *doc = open_document(buf_string(&name));
    if (doc && !show_document(doc))
        show_error("Out of memory");
    buf_free(&name);
}

static void reload_settings(const CommandLine *line)
{
    (void)line;
    Buf problem = {0};
    settings_use_defaults();
    use_theme("default", &problem);
    buf_free(&problem);
    show_status("Config refreshed");
    settings_load();
}

const TypedCommand file_commands[] = {
    {"quit", "q", quit, 0, 0, "Close the current view.", "Force close the current view, ignoring unsaved changes.", false, WORDS_NONE},
    {"open", "o edit e", open_files, 1, -1, "Open a file from disk into the current view.", 0, false, WORDS_FILES},
    {"buffer-close", "bc bclose", close_buffer, 0, -1, "Close the current buffer.", "Close the current buffer forcefully, ignoring unsaved changes.", false, WORDS_BUFFERS},
    {"buffer-close-others", "bco bcloseother", close_other_buffers, 0, 0, "Close all buffers but the currently focused one.", "Force close all buffers but the currently focused one.", false, WORDS_NONE},
    {"buffer-close-all", "bca bcloseall", close_all_buffers, 0, 0, "Close all buffers without quitting.", "Force close all buffers ignoring unsaved changes without quitting.", false, WORDS_NONE},
    {"buffer-next", "bn bnext", next_buffer, 0, 0, "Goto next buffer.", 0, false, WORDS_NONE},
    {"buffer-previous", "bp bprev", previous_buffer, 0, 0, "Goto previous buffer.", 0, false, WORDS_NONE},
    {"write", "w", write_file, 0, 1, "Write changes to disk. Accepts an optional path (:write some/path.txt)", "Write over a file that something else changed or made.", false, WORDS_FILES},
    {"write-buffer-close", "wbc", write_close_buffer, 0, 1, "Write changes to disk and close the buffer. Accepts an optional path.", "Force write changes to disk and close the buffer.", false, WORDS_FILES},
    {"new", "n", new_buffer, 0, 0, "Create a new scratch buffer.", 0, false, WORDS_NONE},
    {"write-quit", "wq x", write_quit, 0, 1, "Write changes to disk and close the current view. Accepts an optional path.", "Force write changes to disk and close the current view.", false, WORDS_FILES},
    {"write-all", "wa", write_all, 0, 0, "Write changes from all buffers to disk.", "Force write changes from all buffers to disk.", false, WORDS_NONE},
    {"write-quit-all", "wqa xa", write_quit_all, 0, 0, "Write changes from all buffers to disk and close all views.", "Force write changes from all buffers to disk and close all views.", false, WORDS_NONE},
    {"quit-all", "qa", quit_all, 0, 0, "Close all views.", "Force close all views ignoring unsaved changes.", false, WORDS_NONE},
    {"change-current-directory", "cd", change_folder, 1, 1, "Change the current working directory.", 0, false, WORDS_FOLDERS},
    {"show-directory", "pwd", show_folder, 0, 0, "Show the current working directory.", 0, false, WORDS_NONE},
    {"reload", "rl", reload, 0, 0, "Discard changes and reload from the source file.", 0, false, WORDS_NONE},
    {"reload-all", "rla", reload_all, 0, 0, "Discard changes and reload all documents from the source files.", 0, false, WORDS_NONE},
    {"update", "u", update, 0, 0, "Write changes only if the file has been modified.", 0, false, WORDS_NONE},
    {"vsplit", "vs", split_beside, 0, -1, "Open the file in a vertical split.", 0, false, WORDS_FILES},
    {"vsplit-new", "vnew", new_split_beside, 0, 0, "Open a scratch buffer in a vertical split.", 0, false, WORDS_NONE},
    {"hsplit", "hs sp", split_under, 0, -1, "Open the file in a horizontal split.", 0, false, WORDS_FILES},
    {"hsplit-new", "hnew", new_split_under, 0, 0, "Open a scratch buffer in a horizontal split.", 0, false, WORDS_NONE},
    {"config-reload", 0, reload_settings, 0, 0, "Refresh user config.", 0, false, WORDS_NONE},
    {"tutor", 0, open_tutor, 0, 0, "Open the tutorial.", 0, false, WORDS_NONE},
    {"config-open", 0, open_settings, 0, 0, "Open the user config.toml file.", 0, false, WORDS_NONE},
    {"move", "mv", move_file, 1, 1, "Move the current buffer and its corresponding file to a different path", 0, false, WORDS_FILES},
    {"read", "r", read_file, 1, 1, "Load a file into buffer", 0, false, WORDS_FILES},
    {0},
};
