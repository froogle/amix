// What Tab offers for typed commands. Everything happens in build/files, which
// is the current folder while it runs. The order is amix's own, and simpler
// than Helix's.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "buffers.h"
#include "completion.h"
#include "disk.h"
#include "failing.h"
#include "prompt.h"
#include "render.h"
#include "typing.h"

#define FOLDER "build/files"

static void start(void)
{
    disk_empty_folder(FOLDER);
    disk_empty_folder(FOLDER "/sub");
    disk_empty_folder(FOLDER "/big dir");
    put_text(FOLDER "/a.txt", "one\n");
    put_text(FOLDER "/a.txt.info", "an icon");
    put_text(FOLDER "/b.c", "int main;\n");
    put_text(FOLDER "/it's", "");
    put_text(FOLDER "/My file", "my text\n");
    put_text(FOLDER "/z's two", "");
    put_text(FOLDER "/z100%", "");
    put_text(FOLDER "/z5%%", "");
    put_text(FOLDER "/sub/c.py", "x = 1\n");
    put_text(FOLDER "/sub/two words", "");
    platform_change_folder(FOLDER);
    editor_init(81, 25);
}

static void stop(void)
{
    editor_free();
    remove("sub/c.py");
    remove("sub/two words");
    platform_restore_folder();
}

static void rest(void)
{
    while (editor_wants_ticks())
        editor_tick();
    while (completion_has_work())
        completion_work();
}

// What is offered, with | between.
static const char *offered(void)
{
    static Buf names;
    Completion completion;
    buf_clear(&names);
    if (completion_shown(&completion))
        for (int i = 0; i < completion.count; i++)
            buf_printf(&names, "%s%s", i ? "|" : "", completion_name(i));
    return buf_string(&names);
}

static void check_offers(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    check_same(offered(), "", __FILE__, line); // not before a rest
    rest();
    check_same(offered(), want, __FILE__, line);
    stop();
}
#define offers(keys, want) check_offers((keys), (want), __LINE__)

static void check_line(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    check(prompt.is_open && prompt.cursor == prompt.line.len);
    check_same(buf_string(&prompt.line), want, __FILE__, line);
    stop();
}
#define gives(keys, want) check_line((keys), (want), __LINE__)

static void check_starts(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    rest();
    check_that(strncmp(offered(), want, strlen(want)) == 0, offered(), __FILE__, line);
    stop();
}
#define offers_first(keys, want) check_starts((keys), (want), __LINE__)

static void names_of_commands(void)
{
    offers_first(":", "quit|quit!|open|buffer-close|buffer-close!|");
    // By an alias, then at the start, inside, and by the letters.
    offers(":wq", "write-quit|write-quit!|write-quit-all|write-quit-all!");
    offers_first(":rl", "reload|earlier|");
    offers_first(":q!", "quit!|");
    offers_first(":qu", "quit|quit!|quit-all|quit-all!|write-quit|");
    offers(":nosuch", "");
    offers(":12", "");
    gives(":<tab>", "quit");
    gives(":<tab><tab><tab><S-tab>", "quit!");
    gives(":wq<tab><tab><tab><tab><tab>", "write-quit");
    gives(":wq<S-tab>", "write-quit-all!");
    gives(":nosuch<tab>", "nosuch");
    // Another edit starts it again.
    gives(":wq<tab><backspace>", "write-qui");
    gives(":wq<tab>-<tab><tab>", "write-quit-all!");
    gives(":set-l<tab> py<tab>", "set-language python");
    // From the middle of the line it is still the whole of it.
    gives(":set-l<left><left><tab>", "set-language");
    // The other prompts have none.
    gives("/<tab>", "");
}

// The ! of :! is its name, and doesn't mean that it is forced.
static void help_without_force(void)
{
    start();
    press(":!");
    rest();
    Completion completion;
    check(completion_shown(&completion) && !completion.force);
    Grid grid = {0};
    grid_resize(&grid, 81, 25);
    render(&grid);
    grid_free(&grid);
    stop();
}

static void names_of_files(void)
{
    offers(":o ", "a.txt|b.c|big dir/|it's|My file|sub/|z's two|z100%|z5%%");
    offers(":nosuch ", "");
    offers(":o t", "a.txt|it's|z's two");
    offers(":o MY", "My file");
    offers(":o b.c i", "it's|big dir/|My file");
    offers(":o sub/", "c.py|two words");
    offers(":o nosuch/", "");
    offers(":o b.c/", "");
    offers(":cd ", "big dir|sub");
    offers(":cd 'big dir/", "");
    offers(":o z100%%", "z100%");
    offers(":o %{nosuch", "");
    offers(":cd sub x", "");
    offers(":w a.txt x", "");
    offers(":pwd ", "");
    gives(":o <tab><tab>", "o b.c");
    gives(":o a.txt b<tab>", "o a.txt b.c");
    gives(":cd s<tab>", "cd sub");
    gives(":o sub/c<tab>", "o sub/c.py");
    // Quotes only where they are needed. A folder's stay open to type on.
    gives(":o my<tab>", "o 'My file'");
    gives(":o \"my f<tab>", "o 'My file'");
    gives(":o it<tab>", "o it's");
    gives(":o sub/tw<tab>", "o 'sub/two words'");
    gives(":o big<tab>", "o 'big dir/");
    gives(":cd big<tab>", "cd 'big dir");
    gives(":o z'<tab>", "o 'z''s two'");
    gives(":o z1<tab>", "o 'z100%'");
    gives(":o nosuch<tab>", "o nosuch");
}

static void check_opens(const char *keys, const char *want, int line)
{
    start();
    press(keys);
    check(!prompt.is_open);
    check_same(document_name(ed.view->doc), want, __FILE__, line);
    stop();
}
#define opens(keys, want) check_opens((keys), (want), __LINE__)

static void entering(void)
{
    opens(":o my<tab><ret>", "My file");
    opens(":o it<tab><ret>", "it's");
    opens(":o z'<tab><ret>", "z's two");
    opens(":o z5<tab><ret>", "z5%%");
    opens(":o sub/two<tab><ret>", "sub/two words");
    opens(":o a.txt my<tab> b.c<ret>", "b.c");
    // Into a folder: by itself when it is the only one, else with Enter.
    opens(":o su<tab><tab><ret>", "sub/c.py");
    opens(":o <tab><tab><tab><tab><tab><tab><ret><tab><ret>", "sub/c.py");
    gives(":o <S-tab>", "o 'z5%%'");
    gives(":cd <tab><tab>", "cd sub");
    // Nothing is left of it afterwards.
    start();
    press(":o <tab><esc>");
    check(!editor_wants_ticks() && !completion_has_work());
    check_text(offered(), "");
    check(ed.view->doc->path.len == 0);
    stop();
}

static void other_names(void)
{
    offers(":lang ", "c|cpp|m68k|python|text");
    offers(":set soft", "soft-wrap.enable");
    offers(":set line-number ", "");
    offers(":toggle auto", "auto-pairs");
    start();
    press(":o b.c<ret>:o a.txt<ret>:bc ");
    rest();
    check_text(offered(), "a.txt|b.c");
    press("b<tab>");
    check_text(buf_string(&prompt.line), "bc b.c");
    stop();
    // The user's own stand between those of amix, each once.
    start();
    platform_settings_are_in = "";
    disk_empty_folder("themes");
    put_text("themes/mine.toml", "");
    put_text("themes/codecraft.toml", "");
    put_text("themes/readme", "");
    press(":theme ");
    rest();
    check(strstr(offered(), "codecraft|default|") && strstr(offered(), "mine") && !strstr(offered(), "readme") && !strstr(offered(), "codecraft|codecraft"));
    press("mi<tab>");
    check_text(buf_string(&prompt.line), "theme mine");
    platform_settings_are_in = "build/files/";
    remove("themes/mine.toml");
    remove("themes/codecraft.toml");
    remove("themes/readme");
    stop();
}

static void many_files(void)
{
    start();
    char name[40];
    for (int i = 0; i < 400; i++) {
        sprintf(name, "sub/f%03d", (i * 7) % 400);
        put_text(name, "");
    }
    press(":o sub/");
    rest();
    // The first 200 by the alphabet, whatever the disk's order.
    check(strncmp(offered(), "c.py|f000|f001|f002|", 20) == 0);
    check(strlen(offered()) > 5 && strcmp(offered() + strlen(offered()) - 5, "|f198") == 0);
    press("39<tab><tab>");
    check_text(buf_string(&prompt.line), "o sub/f139");
    // A little at a time while keys may come, and Esc stops one that Tab waits for.
    press("<esc>:o sub/");
    while (editor_wants_ticks())
        editor_tick();
    check(completion_has_work() && !completion_work());
    press("f");
    check(!completion_has_work());
    platform_escape_after = 20;
    press("<tab>");
    platform_escape_waits = false;
    check_text(buf_string(&prompt.line), "o sub/f");
    press("<esc>");
    for (int i = 0; i < 400; i++) {
        sprintf(name, "sub/f%03d", i);
        remove(name);
    }
    stop();
}

static void little_memory(void)
{
    static const char *const lines[][3] = {{":wq", "wq", "write-quit"}, {":o my", "o my", "o 'My file'"}, {":theme def", "theme def", "theme default"}, {":cd big", "cd big", "cd 'big dir"}};
    for (unsigned i = 0; i < sizeof lines / sizeof *lines; i++) {
        int unchanged = 0, completed = 0;
        for (long nth = 1; nth < 12; nth++) {
            start();
            press(lines[i][0]);
            mem_fail_at = nth;
            press("<tab>");
            mem_fail_at = 0;
            const char *line = buf_string(&prompt.line);
            unchanged += strcmp(line, lines[i][1]) == 0;
            completed += strcmp(line, lines[i][2]) == 0;
            stop();
        }
        check(unchanged > 0 && completed > 0 && unchanged + completed == 11);
    }
}

void tests(void)
{
    names_of_commands();
    help_without_force();
    names_of_files();
    entering();
    other_names();
    many_files();
    little_memory();
}
