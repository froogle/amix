#include "files.h"

#include <stdio.h>
#include <string.h>

#include "buffers.h"
#include "editor.h"

#define CHUNK 8192

// ---- Indent style, worked out as Helix does

#define MAX_GUESSED_INDENT 16
#define LINES_TO_LOOK_AT 1000

// The tabs or spaces the line starts with. 0 for a line with only blanks on it.
static long leading(const Text *t, long line, int blank)
{
    long pos = text_line_start(t, line);
    while (text_at(t, pos) == blank)
        pos++;
    return line_is_blank(t, line) ? 0 : pos - text_line_start(t, line);
}

// Look at how much deeper each line is than the one above, and take the
// commonest step if there is a clear one.
static void guess_indent(Document *doc)
{
    const Text *t = &doc->text;
    long seen[MAX_GUESSED_INDENT + 1] = {0}; // tabs, then 1 space, 2 spaces...
    long above = 0;
    bool above_is_tabs = false;
    long lines = text_line_count(t);
    for (long line = 0; line < lines && line < LINES_TO_LOOK_AT; line++) {
        if (line_is_blank(t, line))
            continue;
        bool is_tabs = text_at(t, text_line_start(t, line)) == '\t';
        long depth = leading(t, line, is_tabs ? '\t' : ' ');
        long step = depth - above;
        bool comparable = above == 0 || above_is_tabs == is_tabs;
        if (comparable && step > 0 && is_tabs)
            seen[0]++;
        else if (comparable && step > 0 && step <= MAX_GUESSED_INDENT)
            seen[step]++;
        above = depth;
        above_is_tabs = is_tabs;
    }
    seen[0] *= 2; // tabs are seldom there by accident
    if (seen[1] > 1)
        seen[1] /= 2; // single spaces often are

    int best = 0;
    for (int i = 1; i <= MAX_GUESSED_INDENT; i++)
        if (seen[i] > seen[best])
            best = i;
    long second = 0;
    for (int i = 0; i <= MAX_GUESSED_INDENT; i++)
        if (i != best && seen[i] > second)
            second = seen[i];
    bool clear = seen[best] > 0 && second * 100 < seen[best] * 66;
    if (!clear)
        return;
    doc->indent_with_tabs = best == 0;
    doc->indent_width = best == 0 ? doc->tab_width : best;
}

void use_language(Document *doc, const Language *language)
{
    document_set_language(doc, language);
    guess_indent(doc);
}

// ---- Opening

bool is_file(const char *path)
{
    FileInfo info;
    return platform_file_info(path, &info) && info.exists && !info.is_folder;
}

bool is_folder(const char *path)
{
    FileInfo info;
    return platform_file_info(path, &info) && info.exists && info.is_folder;
}

Document *already_open(const char *full_name)
{
    for (Document *doc = ed.documents; doc; doc = doc->next)
        if (doc->path.len > 0 && platform_same_file(doc->path.data, full_name))
            return doc;
    return NULL;
}

// Read straight into the text, so a big file is only in memory once.
static bool read_into(Text *t, PlatformFile *file, long size)
{
    static char chunk[CHUNK];
    if (!text_reserve(t, size, 0)) {
        show_error("Out of memory");
        return false;
    }
    for (;;) {
        long got = platform_read(file, chunk, sizeof chunk);
        if (got < 0)
            show_error("%s", platform_problem());
        if (got <= 0)
            return got == 0;
        if (!text_reserve(t, got, count_newlines(chunk, got))) {
            show_error("Out of memory");
            return false;
        }
        text_replace(t, text_len(t), 0, chunk, got);
    }
}

bool read_small_file(const char *path, Buf *text, Buf *problem)
{
    static char chunk[512];
    PlatformFile *file = platform_open(path);
    long got = file ? 1 : -1;
    while (got > 0) {
        got = platform_read(file, chunk, sizeof chunk);
        buf_add(text, chunk, got > 0 ? got : 0);
    }
    if (got < 0)
        buf_add_string(problem, platform_problem());
    else if (text->failed)
        buf_add_string(problem, "Out of memory");
    if (file)
        platform_close(file);
    return got == 0 && !text->failed;
}

static bool read_document(Document *doc, const char *full_name)
{
    if (!platform_file_info(full_name, &doc->on_disk)) {
        show_error("%s", platform_problem());
        return false;
    }
    if (doc->on_disk.is_folder) {
        show_error("%s is a folder", full_name);
        return false;
    }
    if (doc->on_disk.exists) {
        PlatformFile *file = platform_open(full_name);
        if (!file) {
            show_error("%s", platform_problem());
            return false;
        }
        bool ok = read_into(&doc->text, file, doc->on_disk.size);
        platform_close(file);
        if (!ok)
            return false;
    }
    document_set_language(doc, language_for(full_name));
    guess_indent(doc);
    doc->crlf = text_uses_crlf(&doc->text);
    return true;
}

static bool full_name_of(const char *path, Buf *full_name)
{
    if (platform_full_name(path, full_name))
        return true;
    show_error("%s", platform_problem());
    return false;
}

static Document *open_by_full_name(Buf *full_name)
{
    Document *doc = already_open(full_name->data);
    if (doc)
        return doc;
    doc = add_document("", 0);
    if (!doc) {
        show_error("Out of memory");
        return NULL;
    }
    if (!read_document(doc, full_name->data)) {
        remove_document(doc);
        return NULL;
    }
    doc->path = *full_name;
    *full_name = (Buf){0};
    return doc;
}

Document *open_document(const char *path)
{
    Buf full_name = {0};
    Document *doc = NULL;
    if (full_name_of(path, &full_name))
        doc = open_by_full_name(&full_name);
    buf_free(&full_name);
    return doc;
}

// ---- Saving
//
// The new text goes to a file beside the old one, and only takes its name
// once it is all there. The old one is kept until then.

// A name beside the target that nothing has yet. Short, because AmigaOS
// allows no more than 30 letters.
static bool find_free_name(const char *target, const char *kind, Buf *result)
{
    for (int i = 0; i < 100; i++) {
        char name[20];
        FileInfo info;
        snprintf(name, sizeof name, "amix-%s-%d", kind, i);
        buf_clear(result);
        if (!platform_name_beside(target, name, result) || !platform_file_info(result->data, &info)) {
            show_error("Not saved: %s", platform_problem());
            return false;
        }
        if (!info.exists)
            return true;
    }
    show_error("Not saved: every name from amix-%s-0 to 99 is taken here", kind);
    return false;
}

static bool give_up(const char *new_file)
{
    show_error("Not saved: %s", platform_problem());
    platform_delete(new_file);
    return false;
}

static bool write_text(const Text *t, const char *path)
{
    PlatformFile *file = platform_create(path);
    if (!file)
        return give_up(path);
    for (long pos = 0; pos < text_len(t);) {
        long len;
        const char *run = text_run(t, pos, &len);
        if (!platform_write(file, run, len)) {
            show_error("Not saved: %s", platform_problem());
            platform_close(file);
            platform_delete(path);
            return false;
        }
        pos += len;
    }
    // Closing can fail too, when that is what writes the last of it.
    if (!platform_close(file))
        return give_up(path);
    return true;
}

// Swap the new file in for the one that has the name now.
static bool replace_file(const char *target, const char *new_file, const char *old_file)
{
    if (!platform_copy_details(target, new_file) || !platform_rename(target, old_file))
        return give_up(new_file);
    if (platform_rename(new_file, target))
        return true;
    if (platform_rename(old_file, target))
        return give_up(new_file);
    show_error("Not saved. The old file is now %s and the new text is in %s", old_file, new_file);
    return false;
}

static bool write_document(Document *doc, const char *target, const char *new_file, const char *old_file)
{
    FileInfo there;
    if (!platform_file_info(target, &there))
        return give_up(new_file);
    if (!write_text(&doc->text, new_file))
        return false;
    if (!there.exists)
        return platform_rename(new_file, target) || give_up(new_file);
    return replace_file(target, new_file, old_file);
}

static bool may_write(const Document *doc, const char *target, bool force)
{
    FileInfo there;
    if (!platform_file_info(target, &there)) {
        show_error("Not saved: %s", platform_problem());
        return false;
    }
    if (!there.exists)
        return true;
    if (there.is_folder)
        show_error("Not saved: %s is a folder", target);
    else if (there.read_only)
        show_error("Not saved: the file is protected from writing");
    else if (force)
        return true;
    else if (doc->path.len == 0 || !platform_same_file(target, doc->path.data))
        show_error("%s already exists, use :w! to overwrite", target);
    else if (memcmp(&there, &doc->on_disk, sizeof there) != 0)
        show_error("file modified by an external process, use :w! to overwrite");
    else
        return true;
    return false;
}

static void saved_as(Document *doc, Buf *full_name)
{
    bool renamed = doc->path.len == 0 || strcmp(doc->path.data, full_name->data) != 0;
    if (renamed) {
        buf_free(&doc->path);
        doc->path = *full_name;
        *full_name = (Buf){0};
        use_language(doc, language_for(doc->path.data));
    }
    platform_file_info(doc->path.data, &doc->on_disk);
    document_mark_saved(doc);
    show_status("'%s' written, %ldL %ldB", document_name(doc), last_real_line(&doc->text) + 1, text_len(&doc->text));
}

static bool save_by_full_name(Document *doc, Buf *full_name, bool force)
{
    const char *target = full_name->data;
    if (!may_write(doc, target, force))
        return false;
    Document *other = already_open(target);
    if (other && other != doc) {
        show_error("Not saved: %s is open in another buffer", target);
        return false;
    }
    Buf new_file = {0}, old_file = {0};
    bool saved = false;
    if (find_free_name(target, "new", &new_file) && find_free_name(target, "old", &old_file))
        saved = write_document(doc, target, new_file.data, old_file.data);
    if (saved) {
        saved_as(doc, full_name);
        FileInfo left_over;
        bool replaced = platform_file_info(old_file.data, &left_over) && left_over.exists;
        if (replaced && !platform_delete(old_file.data))
            show_error("Saved, but the old file is still there as %s", old_file.data);
    }
    buf_free(&new_file);
    buf_free(&old_file);
    return saved;
}

bool save_document(Document *doc, const char *path, bool force)
{
    if (!path && doc->path.len == 0) {
        show_error("cannot write a buffer without a filename");
        return false;
    }
    Buf full_name = {0};
    bool saved = false;
    if (full_name_of(path ? path : doc->path.data, &full_name))
        saved = save_by_full_name(doc, &full_name, force);
    buf_free(&full_name);
    return saved;
}

// ---- Renaming

static bool rename_to(Document *doc, Buf *full_name)
{
    FileInfo there, before;
    if (!platform_file_info(full_name->data, &there) || !platform_file_info(doc->path.data, &before)) {
        show_error("Not moved: %s", platform_problem());
        return false;
    }
    if (there.exists || already_open(full_name->data)) {
        show_error("Not moved: %s already exists", full_name->data);
        return false;
    }
    if (doc->on_disk.exists && !platform_rename(doc->path.data, full_name->data)) {
        show_error("Not moved: %s", platform_problem());
        return false;
    }
    buf_free(&doc->path);
    doc->path = *full_name;
    *full_name = (Buf){0};
    use_language(doc, language_for(doc->path.data));
    // When another program wrote it last, saving must still refuse.
    if (memcmp(&before, &doc->on_disk, sizeof before) == 0)
        platform_file_info(doc->path.data, &doc->on_disk);
    return true;
}

bool rename_document(Document *doc, const char *path)
{
    Buf full_name = {0};
    bool renamed = full_name_of(path, &full_name) && rename_to(doc, &full_name);
    buf_free(&full_name);
    return renamed;
}
