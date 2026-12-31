// The commands typed after a colon. Everything happens in build/files, which
// is the current folder while they run. What is expected is what Helix does,
// except where it says otherwise.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buffers.h"
#include "disk.h"
#include "failing.h"
#include "splits.h"
#include "typing.h"

#define FOLDER "build/files"

// With a.txt shown.
static void start(void)
{
    disk_empty_folder(FOLDER);
    put_text(FOLDER "/a.txt", "one two\nthree\nfour\n");
    put_text(FOLDER "/b.c", "int main;\n");
    platform_change_folder(FOLDER);
    editor_init(81, 25);
    press(":o a.txt<ret>");
}

static void stop(void)
{
    editor_free();
    platform_restore_folder();
}

static const char *status(void)
{
    return buf_string(&ed.status);
}

static const char *shown(void)
{
    return document_name(ed.view->doc);
}

static int count_splits(void)
{
    int count = 0;
    for (Split *split = first_split(); split; split = next_split(split))
        count++;
    return count;
}

static int count_buffers(void)
{
    int count = 0;
    for (Document *doc = ed.documents; doc; doc = doc->next)
        count++;
    return count;
}

// Press these in a.txt, and look at the message.
static void check_says(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    check_same(status(), want, __FILE__, line);
    stop();
}
#define says(keys, want) check_says((keys), (want), __LINE__)

// The same, then save and look at the file.
static void check_makes(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    press(":w<ret>");
    check_same(file_text("a.txt"), want, __FILE__, line);
    stop();
}
#define makes(keys, want) check_makes((keys), (want), __LINE__)

static void the_line_itself(void)
{
    says(":nosuch<ret>", "no such command: 'nosuch'");
    says(":w!x<ret>", "no such command: 'w!x'");
    says(":update!<ret>", "no such command: 'update!'");
    says(":w a b<ret>", "'write': expected at most 1 argument, got 2");
    says(":o<ret>", "'open': expected at least 1 argument, got 0");
    says(":cd<ret>", "'change-current-directory': expected exactly 1 argument, got 0");
    says(":set scrolloff<ret>", "'set-option': expected exactly 2 arguments, got 1");
    says(":<ret>", "");
    says(":  <ret>", "no such command: ''");
    says(":w<esc>", "");
    // Without anything typed it is the last one again.
    says(":echo a<ret>:<ret>", "a");
    says(":echo a<ret>:echo b<ret>:<up><up><ret>", "a");
    says(":echo 'a %{buffer_name}'  \"b %{buffer_name}\" c'd '''<ret>", "a %{buffer_name} b a.txt c'd '");
    says("jl:echo %{buffer_name} %{cursor_line} %{cursor_column} %{language} 5%%<ret>", "a.txt 2 2 text 5%");
    says("e:echo %{selection}.<ret>", "one.");
    says(":echo 'it''s'<ret>", "it's");
    says(":echo %{nosuch}<ret>", "unknown variable 'nosuch'");
    says(":echo %{nosuch<ret>", "a } is missing");
    says(":echo 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1<ret>", "too many words");
}

static void saving(void)
{
    makes("ix<esc>", "xone two\nthree\nfour\n");
    // The last line gets its ending, but only when something was changed.
    makes("%diabc<esc>", "abc\n");
    makes("%d", "");
    makes(":set insert-final-newline false<ret>%diabc<esc>", "abc");
    makes(":line-ending crlf<ret>gegla<del><esc>", "one two\r\nthree\r\nfour\r\n");
    start();
    put_text("c.txt", "abc");
    press(":o c.txt<ret>:w<ret>");
    check_text(file_text("c.txt"), "abc");
    press("ix<esc>:w<ret>");
    check_text(file_text("c.txt"), "xabc\n");
    press("u");
    check_text(marked_text(), "x#[|a]#bc"); // a step of its own
    stop();

    start();
    press("ix<esc>:w c.txt<ret>");
    check_text(file_text("c.txt"), "xone two\nthree\nfour\n");
    check_text(shown(), "c.txt");
    press(":w b.c<ret>");
    check(ed.status_is_error && strcmp(file_text("b.c"), "int main;\n") == 0);
    press(":w! b.c<ret>");
    check_text(file_text("b.c"), "xone two\nthree\nfour\n");
    check(ed.view->doc->language == &language_c);
    stop();

    says(":n<ret>ix<esc>:w<ret>", "cannot write a buffer without a filename");
    says(":u<ret>", "");
    says("ix<esc>:u<ret>", "'a.txt' written, 3L 20B");
}

static void saving_all(void)
{
    start();
    press("ix<esc>:n<ret>iz<esc>:o b.c<ret>iy<esc>:wa<ret>");
    check_text(status(), "cannot write a buffer without a filename");
    check_text(file_text("a.txt"), "xone two\nthree\nfour\n");
    check_text(file_text("b.c"), "yint main;\n");
    press(":wqa<ret>");
    check(!editor_is_closing());
    press(":bp<ret>:bp<ret>:n<ret>:bc!<ret>:qa!<ret>");
    check(editor_is_closing());
    stop();

    start();
    press("ix<esc>:o b.c<ret>iy<esc>:wqa<ret>");
    check(editor_is_closing());
    check_text(file_text("b.c"), "yint main;\n");
    stop();
}

static void leaving(void)
{
    start();
    press("ix<esc>:q<ret>");
    check_text(status(), "1 unsaved buffer remaining: a.txt");
    // In a split of two only that one goes, saved or not.
    press(":vs<ret>:q<ret>");
    check(!editor_is_closing() && count_splits() == 1);
    press(":vs<ret>:q!<ret>");
    check(!editor_is_closing() && count_splits() == 1);
    // What can't be saved isn't left.
    platform_fail_at = 1;
    press(":wq<ret>");
    check(!editor_is_closing() && document_is_modified(ed.view->doc));
    press(":wq<ret>");
    check(editor_is_closing() && strcmp(file_text("a.txt"), "xone two\nthree\nfour\n") == 0);
    stop();

    start();
    press("ix<esc>:o b.c<ret>:qa<ret>");
    check_text(status(), "1 unsaved buffer remaining: a.txt");
    check_text(shown(), "a.txt");
    press(":q!<ret>");
    check(editor_is_closing());
    check_text(file_text("a.txt"), "one two\nthree\nfour\n");
    stop();
}

static void check_closing(const char *keys, const char *name, int splits, int buffers, int line)
{
    start();
    press(keys);
    check_same(shown(), name, __FILE__, line);
    check_that(count_splits() == splits && count_buffers() == buffers, keys, __FILE__, line);
    stop();
}
#define after_closing(keys, name, splits, buffers) check_closing((keys), (name), (splits), (buffers), __LINE__)

static void closing_buffers(void)
{
    after_closing(":bc<ret>", "[scratch]", 1, 1);
    after_closing(":bc<ret>:bc<ret>", "[scratch]", 1, 1);
    after_closing("ix<esc>:bc<ret>", "a.txt", 1, 1);
    after_closing("ix<esc>:bc!<ret>", "[scratch]", 1, 1);
    after_closing(":o b.c<ret>:bc<ret>", "a.txt", 1, 1);
    after_closing(":o b.c<ret>:bc a.txt<ret>", "b.c", 1, 1);
    after_closing(":o b.c<ret><C-w>v:o c<ret>:bc<ret>", "b.c", 2, 2);
    after_closing("<C-w>v:bc<ret>", "[scratch]", 1, 1);
    after_closing("<C-w>v:o b.c<ret><C-w>h:bc<ret>", "b.c", 1, 1);
    after_closing(":vs b.c<ret>:bca<ret>", "[scratch]", 1, 1);
    after_closing(":o b.c<ret>:n<ret>ix<esc>:bca<ret>", "[scratch]", 1, 1);
    after_closing(":o b.c<ret>ix<esc>:o c<ret>:bco<ret>", "b.c", 1, 2);
    after_closing(":o b.c<ret>ix<esc>:o c<ret>:bco!<ret>", "c", 1, 1);
    after_closing(":o b.c<ret>ix<esc>:wbc<ret>", "a.txt", 1, 1);
    says(":bc nosuch<ret>", "cannot close non-existent buffers: 'nosuch'");
    says("ix<esc>:bc<ret>", "1 unsaved buffer remaining: a.txt");
    // Without memory for an empty one, it stays.
    int stayed = 0;
    for (int nth = 1; nth < 15; nth++) {
        start();
        press(":bc");
        mem_fail_at = nth;
        press("<ret>");
        mem_fail_at = 0;
        bool stays = strcmp(shown(), "a.txt") == 0;
        check(stays ? strcmp(status(), "Out of memory") == 0 : strcmp(shown(), "[scratch]") == 0);
        check(count_buffers() == 1);
        stayed += stays;
        stop();
    }
    check(stayed > 0);
}

static void opening(void)
{
    says(":o b.c nosuch.c<ret>:echo %{buffer_name}<ret>", "nosuch.c");
    says(":o a.txt:3<ret>:echo %{cursor_line} %{cursor_column}<ret>", "3 1");
    says(":o a.txt:3:2<ret>:echo %{cursor_line} %{cursor_column}<ret>", "3 2");
    says(":o a.txt:99:99<ret>:echo %{cursor_line} %{cursor_column}<ret>", "3 5");
    // Never mind a file whose own name ends in a number, which an Amiga can't
    // have: asking for a.txt:99 there would ask for the disk a.txt.
    start();
    FILE *other = fopen("a.txt:99", "wb");
    if (other)
        fclose(other);
    press(":o a.txt:99:99<ret>");
    check_text(shown(), "a.txt");
    remove("a.txt:99");
    stop();
    says(":o 'a b'<ret>:echo %{buffer_name}<ret>", "a b");
    after_closing(":vs b.c<ret>", "b.c", 2, 2);
    after_closing(":hs<ret>", "a.txt", 2, 1);
    after_closing(":vnew<ret>", "[scratch]", 2, 2);
    after_closing(":hnew<ret>", "[scratch]", 2, 2);
    after_closing(":n<ret>:o b.c<ret>", "b.c", 1, 2); // the unused one is gone
    makes(":r b.c<ret>", "oint main;\nne two\nthree\nfour\n");
    says(":r nosuch<ret>", "'read': path is not a file: \"nosuch\"");
    start();
    platform_read_fails = true;
    press(":r b.c<ret>");
    platform_read_fails = false;
    check_text(status(), "made to fail");
    stop();
}

static void going_to_a_file(void)
{
    says("ib.c <esc>ghgf:echo %{buffer_name}<ret>", "b.c");
    says("i\"b.c\",<esc>ghwgf:echo %{buffer_name}<ret>", "b.c");
    says("ia.txt:3: error<esc>gh:n<ret>gagf:echo %{buffer_name} %{cursor_line}<ret>", "a.txt 3");
    says("ib.c x.c <esc>ghv2Egf:echo %{buffer_name}<ret>", "b.c x.c");
    says("%s\\w+<ret>gf:echo %{buffer_name}<ret>", "four");
    says("%d:w<ret>gf", "There is no file name here");
    after_closing("ib.c <esc>gh<C-w>f", "b.c", 2, 2);
    after_closing("ib.c <esc>gh<C-w>F", "b.c", 2, 2);
    // From the folder of the file it is in.
    says("%c../files/b.c<esc>gf:echo %{buffer_name}<ret>", "b.c");
    says("%c../../build/files/b.c<esc>gf:echo %{buffer_name}<ret>", "b.c");
    start();
    platform_restore_folder();
    platform_change_folder("build");
    press("%cb.c<esc>gf");
    check(ed.view->doc->language == &language_c && text_len(current_text()) == 10);
    stop();
}

static void reloading(void)
{
    start();
    press("jjl");
    put_text("a.txt", "one\nthree\nfour\n");
    press(":w<ret>");
    check(ed.status_is_error);
    press(":reload<ret>");
    check_text(marked_text(), "one\nthree\nf#[o|]#ur\n");
    check(!document_is_modified(ed.view->doc));
    press("ix<esc>:w<ret>");
    check_text(file_text("a.txt"), "one\nthree\nfxour\n");
    // What was changed here comes back with u.
    press("iy<esc>:rl<ret>");
    check_text(marked_text(), "one\nthree\nfx#[|o]#ur\n");
    press("u");
    check_text(marked_text(), "one\nthree\nfxy#[|o]#ur\n");
    check(document_is_modified(ed.view->doc));
    stop();
    // A line break is one character, also when only its CR is new.
    start();
    put_text("a.txt", "one two\nthree\nfour\r\n");
    press("geglvl;:rl<ret>ix<esc>:w<ret>");
    check_text(file_text("a.txt"), "one two\nthree\nfourx\r\n");
    stop();
    // One that isn't in any split.
    start();
    press(":vs b.c<ret>:q<ret>");
    put_text("b.c", "new\n");
    press(":rla<ret>:o b.c<ret>");
    check_text(marked_text(), "#[n|]#ew\n");
    stop();
    says(":n<ret>:rl<ret>", "[scratch] isn't on disk");
}

static void moving_a_file(void)
{
    start();
    press("ix<esc>:mv c.py<ret>");
    check_text(shown(), "c.py");
    check(ed.view->doc->language == &language_python && document_is_modified(ed.view->doc));
    check_text(file_text("a.txt"), "(none)");
    check_text(file_text("c.py"), "one two\nthree\nfour\n");
    // Helix writes over the other file here.
    press(":mv b.c<ret>");
    check(ed.status_is_error && strcmp(file_text("b.c"), "int main;\n") == 0);
    platform_fail_at = 1;
    press(":mv d.c<ret>");
    check_text(status(), "Not moved: made to fail");
    check_text(shown(), "c.py");
    stop();
    // What another program wrote is still not ours to write over.
    start();
    put_text("a.txt", "of another program\n");
    press("ix<esc>:mv c.txt<ret>:w<ret>");
    check_text(status(), "file modified by an external process, use :w! to overwrite");
    check_text(file_text("c.txt"), "of another program\n");
    stop();
    start();
    press("ix<esc>:mv c.txt<ret>:w<ret>");
    check_text(file_text("c.txt"), "xone two\nthree\nfour\n");
    stop();
    // Nor is a name that another buffer has, on disk or not.
    start();
    press(":o new.txt<ret>:o a.txt<ret>:mv new.txt<ret>");
    check_text(shown(), "a.txt");
    check(ed.status_is_error);
    stop();
    says(":n<ret>:mv q<ret>", "Scratch buffer cannot be moved. Use :write instead");
}

static void folders(void)
{
    start();
    press(":o b.c<ret>");
    platform_restore_folder();
    press(":cd build<ret>");
    check(!ed.status_is_error && strstr(status(), "build"));
    check_text(shown(), "files/b.c");
    press(":cd files<ret>");
    check_text(shown(), "b.c");
    press(":cd nosuch<ret>");
    check(ed.status_is_error);
    press(":cd b.c<ret>");
    check(ed.status_is_error);
    press(":o a.txt<ret>");
    check(text_len(current_text()) == 19);
    press(":pwd<ret>");
    check(strstr(status(), "Current working directory is ") == status());
    stop();
}

static void changing_text(void)
{
    makes("%<A-s>:sort<ret>", "four\none two\nthree\n");
    makes("%<A-s>:sort --reverse<ret>", "three\none two\nfour\n");
    makes("%cb<ret>B<ret>a<ret>B<esc>%<A-s>:sort -i<ret>", "a\nb\nB\nB\n");
    says("%<A-s>:sort -x<ret>", "'sort': unknown flag '-x'");
    says(":sort<ret>", "Sorting requires multiple selections. Hint: split selection first");
    makes("%:reflow<ret>", "one two three four\n");
    makes("%:reflow 5<ret>", "one\ntwo\nthree\nfour\n");
    makes(":set text-width 5<ret>%:reflow<ret>", "one\ntwo\nthree\nfour\n");
    makes("%c# aa bb cc dd<ret># ee<esc>%:reflow 8<ret>", "# aa bb\n# cc dd\n# ee\n");
    makes("%c  aa bb<ret>  cc dd ee<ret><ret>  ff<esc>%:reflow 8<ret>", "  aa bb\ncc dd ee\nff\n");
    makes(":line-ending crlf<ret>", "one two\r\nthree\r\nfour\r\n");
    makes(":line-ending crlf<ret>:line-ending lf<ret>", "one two\nthree\nfour\n");
    says(":line-ending<ret>", "line feed");
    says(":line-ending x<ret>", "invalid line ending");
    says(":indent-style 1<ret>:indent-style<ret>", "1 space");
    says(":indent-style tabs<ret>:indent-style<ret>", "tabs");
    says(":indent-style 17<ret>", "invalid indent style");
    makes(":indent-style 3<ret><gt>", "   one two\nthree\nfour\n");
    makes("ix<esc>iy<esc>:earlier 2<ret>", "one two\nthree\nfour\n");
    makes("ix<esc>iy<esc>:earlier 2<ret>:later<ret>", "xone two\nthree\nfour\n");
    says(":earlier<ret>", "Already at oldest change");
    says(":earlier 5s<ret>", "amix can only go a number of steps, not '5s'");
    makes("%<A-s>:yank-join ,<ret>;p", "one twoone two,three,four\nthreeone two,three,four\nfourone two,three,four\n");
    makes("e:clipboard-yank<ret>:clipboard-paste-after<ret>", "oneone two\nthree\nfour\n");
    says("\"ay:clear-register a<ret>", "Register a cleared");
    says(":clear-register a<ret>", "Register a not found");
    says("y:clear-register<ret>", "All registers cleared");
    says(":clear-register ab<ret>", "Invalid register ab");
    says(":clear-register ''<ret>", "Invalid register ");
}

static void places_and_characters(void)
{
    says(":2<ret>:echo %{cursor_line}<ret>", "2");
    says(":2 <ret>:echo %{cursor_line}<ret>", "2");
    says(":12<ret>:echo %{cursor_line}<ret>", "3");
    says("j:0<ret>:echo %{cursor_line}<ret>", "1");
    says(":g 2<ret>:echo %{cursor_line}<ret>", "2");
    says("j:2x<ret>", "no such command: '2x'");
    says(":goto x<ret>", "'goto': 'x' isn't a line number");
    says(":char<ret>", "\"o\" (U+006f) Dec 111 Hex 6f");
    says("glvl:char<ret>", "\"\\n\" (U+000a) Dec 10 Hex 0a");
    says(":line-ending crlf<ret>glvl:char<ret>", "\"\\r\\n\" (U+000d U+000a) Hex 0d 0a");
    says(":lang<ret>", "text");
    says(":lang python<ret>:lang<ret>", "python");
    says(":lang nosuch<ret>", "invalid language id: nosuch");
}

static void options(void)
{
    says(":get scrolloff<ret>", "5");
    says(":set scrolloff 3<ret>:get scrolloff<ret>", "3");
    says(":set scrolloff x<ret>", "Could not parse field `x`");
    says(":set scrolloff -1<ret>", "Could not parse field `-1`");
    says(":set line-number relative<ret>:get line-number<ret>", "\"relative\"");
    says(":set line-number bad<ret>", "Could not parse field `bad`");
    says(":set soft-wrap.enable maybe<ret>", "Could not parse field `maybe`");
    says(":set nosuch 1<ret>", "Unknown key `nosuch`");
    says(":get nosuch<ret>", "Unknown key `nosuch`");
    says(":toggle soft-wrap.enable<ret>", "'soft-wrap.enable' is now set to true");
    says(":toggle line-number relative absolute<ret>", "'line-number' is now set to \"relative\"");
    says(":toggle line-number relative absolute<ret>:<ret>", "'line-number' is now set to \"absolute\"");
    says(":toggle scrolloff 1 2<ret>:<ret>", "'scrolloff' is now set to 2");
    says(":toggle scrolloff<ret>", "Bad arguments. Use: `:toggle scrolloff val1 val2 ...`");
    // And what they do.
    makes(":set auto-pairs false<ret>i(<esc>", "(one two\nthree\nfour\n");
    makes(":set auto-pairs false<ret>i)<left>)<esc>", "))one two\nthree\nfour\n");
    makes(":lang c<ret>i// <esc>:set continue-comments false<ret>ox<esc>", "// one two\nx\nthree\nfour\n");
    makes(":lang c<ret>:set continue-comments false<ret>i// a<ret>b<esc>", "// a\nbone two\nthree\nfour\n");
    says(":set search.smart-case false<ret>/T<ret>", "No more matches");
    says("ge:set search.wrap-around false<ret>/one<ret>", "No more matches");
    says("/two<ret>:set search.wrap-around false<ret>n", "No more matches");
}

static void theme_and_config(void)
{
    says(":theme<ret>", "default");
    start();
    editor_theme_is_new();
    press(":theme codecraft<ret>");
    check(editor_theme_is_new() && !editor_theme_is_new());
    press(":theme nosuch<ret>");
    check_text(status(), "There is no theme \"nosuch\"");
    check(!editor_theme_is_new());
    press(":theme<ret>");
    check_text(status(), "codecraft");
    // The user's own. What it says no more goes back to the usual.
    platform_settings_are_in = "";
    press(":set scrolloff 1<ret>");
    put_text("config.toml", "theme = \"codecraft\"\n\n[editor]\nline-number = \"relative\"\nscrolloff = 999 # centred\n[editor.soft-wrap]\nenable = true\n");
    press(":config-reload<ret>");
    check_text(status(), "Config refreshed");
    check(ed.settings.scrolloff == 999 && ed.settings.soft_wrap && ed.settings.line_numbers == LINE_NUMBERS_RELATIVE);
    put_text("config.toml", "[editor]\nmouse = false\nscrolloff = \"x\"\ntext-width = 70\n[keys.normal]\nq = \":q\"\n");
    press(":config-reload<ret>");
    check_text(status(), "config.toml, line 2: amix has no setting editor.mouse (and 2 more)");
    check(ed.settings.scrolloff == 5 && !ed.settings.soft_wrap && ed.settings.text_width == 70);
    check_text(buf_string(&ed.theme_name), "default");
    put_text("config.toml", "[editor]\nscrolloff = \"x\"\n");
    press(":config-reload<ret>");
    check_text(status(), "config.toml, line 2: wrong value for scrolloff");
    press(":config-open<ret>");
    check_text(shown(), "config.toml");
    platform_settings_are_in = "build/files/";
    stop();
}

// With the Nth request for memory failing, nothing is lost and nothing leaks.
static void the_tutor(void)
{
    start();
    press(":tutor<ret>");
    check(strstr(marked_text(), "The amix tutor") != NULL);
    // It has no name, so it can't be saved over anything.
    press("x:w<ret>");
    check(ed.status_is_error);
    stop();
}

static void little_memory(void)
{
    static const char *const lines[] = {":w c.txt<ret>", ":o b.c<ret>", ":vs b.c<ret>", ":bc!<ret>", ":reload<ret>", ":sort<ret>", ":reflow 5<ret>",
        ":line-ending crlf<ret>", ":yank-join<ret>", ":r b.c<ret>", ":echo 'a' %{selection}<ret>", ":mv c.txt<ret>", ":theme codecraft<ret>", ":set scrolloff 3<ret>",
        ":toggle line-number relative absolute<ret>"};
    for (unsigned i = 0; i < sizeof lines / sizeof *lines; i++)
        for (long nth = 1; nth < 25; nth++) {
            start();
            press("ix<esc>%<A-s>");
            Document *doc = ed.view->doc;
            mem_fail_at = nth;
            press(lines[i]);
            mem_fail_at = 0;
            bool is_open = false;
            for (Document *open = ed.documents; open; open = open->next)
                is_open = is_open || open == doc;
            check(is_open || i == 3);
            check(ed.view->split->view == ed.view);
            stop();
        }
}

void tests(void)
{
    the_line_itself();
    saving();
    saving_all();
    leaving();
    closing_buffers();
    opening();
    going_to_a_file();
    reloading();
    moving_a_file();
    folders();
    changing_text();
    places_and_characters();
    options();
    theme_and_config();
    the_tutor();
    little_memory();
}
