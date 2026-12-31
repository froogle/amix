// Reading TOML, themes and config.toml. The files are in build/files.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "disk.h"
#include "failing.h"
#include "theme.h"
#include "theme_files.h"
#include "toml.h"
#include "typing.h"

#define FOLDER "build/files"

static void put_file(const char *path, const char *text)
{
    FILE *file = fopen(path, "wb");
    fwrite(text, 1, strlen(text), file);
    fclose(file);
}

static void put_theme(const char *name, const char *text)
{
    char path[100];
    snprintf(path, sizeof path, FOLDER "/themes/%s.toml", name);
    put_file(path, text);
}

// ---- TOML

static void write_down(void *user, const char *path, const char *value, int line)
{
    Buf *out = user;
    buf_printf(out, "%d ", line);
    for (; *path; path++)
        buf_add_char(out, *path == TOML_STEP ? '>' : *path);
    buf_printf(out, value ? "=%s|" : ">|", value);
}

static void check_toml(const char *text, const char *values, const char *problem, int line)
{
    Buf got = {0}, mistake = {0};
    bool ok = toml_read(text, strlen(text), write_down, &got, &mistake);
    check(ok == (problem[0] == '\0'));
    check_same(buf_string(&got), values, __FILE__, line);
    check_same(buf_string(&mistake), problem, __FILE__, line);
    buf_free(&got);
    buf_free(&mistake);
}
#define toml_gives(text, values) check_toml(text, values, "", __LINE__)
#define toml_fails(text, values, problem) check_toml(text, values, problem, __LINE__)

static void toml_values(void)
{
    toml_gives("", "");
    toml_gives("# a\r\n\r\na = 1 # b\r\n\"b.c\" = 'x\\y'\nd.e = true", "3 a=1|4 b.c=x\\y|5 d>e=true|");
    toml_gives("a = \"1\\t\\\"\\u00e9#\"", "1 a=1\t\"\xc3\xa9#|");
    toml_gives("[a.'b c']\nd = -1.5\n[[e]]\nf = \"\"", "1 a>b c>|2 a>b c>d=-1.5|3 e>|4 e>f=|");
    toml_gives("a = { b = \"x\", c = [\"y\", 'z',], d = {} }\ne=1", "1 a>|1 a>b=x|1 a>c>|1 a>c=y|1 a>c=z|1 a>d>|2 e=1|");
    toml_gives("a = [ # b\n  1,\n\n  [2]\n]\n", "1 a>|2 a=1|4 a>|4 a=2|");
    toml_gives("a = \"\"\"\nx\n  y \\\n   z\"\"\"\"\nb = '''\\'''", "1 a=x\n  y z\"|5 b=\\|");
}

static void toml_mistakes(void)
{
    toml_fails("a = 1\nb = \"x\nc = 2", "1 a=1|", "line 2: a quote is missing");
    toml_fails("a = '''\n\nx", "", "line 3: a quote is missing");
    toml_fails("a = blue", "", "line 1: this needs quotes around it");
    toml_fails("a =\nb = 1", "", "line 1: a value was expected here");
    toml_fails("a\n", "", "line 1: an = was expected here");
    toml_fails("= 1", "", "line 1: a name was expected here");
    toml_fails("a = 1 b = 2", "1 a=1|", "line 1: there is more here than one setting");
    toml_fails("a = [1, 2\nb = 3", "1 a>|1 a=1|1 a=2|", "line 2: a ] is missing");
    toml_fails("a = [1", "1 a>|1 a=1|", "line 1: a ] is missing");
    toml_fails("a = {b = 1", "1 a>|1 a>b=1|", "line 1: a } is missing");
    toml_fails("[a", "", "line 1: a ] is missing");
    toml_fails("a = \"\\q\"", "", "line 1: there is no such \\ in a string");
    toml_fails("a = \"\\u12\"", "", "line 1: this \\u needs more digits");
    toml_fails("a = [[[[[[[[[1]]]]]]]]]", "1 a>|1 a>|1 a>|1 a>|1 a>|1 a>|1 a>|1 a>|", "line 1: this is too deep in other lists");
}

// ---- Themes

static void start(void)
{
    // Twice, as a folder must be empty before it can be deleted.
    for (int i = 0; i < 2; i++) {
        disk_empty_folder(FOLDER);
        disk_empty_folder(FOLDER "/themes");
    }
    editor_init(80, 25);
}

static long fg(StyleName style)
{
    int place = theme.styles[style].fg;
    return place ? theme.colors[place] : NO_COLOR;
}

static long bg(StyleName style)
{
    int place = theme.styles[style].bg;
    return place ? theme.colors[place] : NO_COLOR;
}

static void check_load(const char *name, bool wanted, const char *problem, int line)
{
    Buf got = {0};
    check(theme_load(name, &got) == wanted);
    check_same(buf_string(&got), problem, __FILE__, line);
    buf_free(&got);
}
#define load(name, wanted, problem) check_load(name, wanted, problem, __LINE__)

static void a_theme(void)
{
    start();
    put_theme("mine",
        "keyword = \"plum\"\n"
        "'keyword.control' = { fg = '#112233', bg = \"196\", modifiers = ['bold', 'dim', \"italic\"] }\n"
        "comment = { underline = { style = 'curl' } }\n"
        "'ui.background' = { bg = 'plum' }\n"
        "'ui.text' = 'light-gray'\n"
        "string = '232'\n"
        "constant = '255'\n"
        "'ui.cursor' = {}\n"
        "'ui.cursor.insert' = { bg = 'red' }\n"
        "'ui.popup' = 'no such colour'\n" // amix doesn't have that
        "[palette]\n"
        "plum = '#8E4585ff'\n");
    load("mine", true, "");
    check(fg(UI_TEXT) == 0xe5e5e5 && bg(UI_TEXT) == 0x8e4585);
    check(fg(SYN_KEYWORD) == 0x8e4585 && fg(SYN_DIRECTIVE) == 0x8e4585);
    check(fg(SYN_REPEAT) == 0x112233 && bg(SYN_REPEAT) == 0xff0000 && theme.styles[SYN_REPEAT].mods == (BOLD | ITALIC));
    check(theme.styles[SYN_COMMENT].mods == UNDERLINED);
    check(fg(SYN_STRING) == 0x080808 && fg(SYN_CONSTANT) == 0xeeeeee);
    check(fg(SYN_FUNCTION) == NO_COLOR);
    // A cursor always shows.
    check(theme.styles[UI_CURSOR].mods == REVERSED && theme.styles[UI_CURSOR_PRIMARY_INSERT].mods == REVERSED);
    check(bg(UI_CURSOR_INSERT) == 0xcd0000 && theme.styles[UI_CURSOR_INSERT].mods == 0);
    editor_free();
}

static void themes_based_on_others(void)
{
    start();
    put_theme("base", "keyword = 'one'\nstring = { fg = 'two', bg = 'one' }\ntype = 'two'\n[palette]\none = '#000001'\ntwo = '#000002'");
    put_theme("mine", "inherits = 'base'\nstring = 'two'\n[palette]\none = '#000011'");
    load("mine", true, "");
    check(fg(SYN_KEYWORD) == 0x11 && fg(SYN_TYPE) == 2);
    check(fg(SYN_STRING) == 2 && bg(SYN_STRING) == NO_COLOR);

    put_theme("mine", "inherits = 'default'\nstring = '#000003'");
    load("mine", true, "");
    check(fg(SYN_STRING) == 3 && fg(SYN_COMMENT) == 0x697c81 && bg(UI_TEXT) == 0x3b224c);

    put_theme("mine", "inherits = 'mine'\nstring = '#000004'");
    load("mine", false, "mine.toml is based on too many others");
    check(fg(SYN_STRING) == 3); // as it was
    editor_free();
}

static void themes_that_come_with_amix(void)
{
    start();
    load("amix-light", true, "");
    check(bg(UI_TEXT) == 0xfaf8f2);
    load("codecraft", true, "");
    check(bg(UI_TEXT) == 0x1a1411);
    load("default", true, "");
    check(bg(UI_TEXT) == 0x3b224c);
    // One of your own with the same name is used instead.
    put_theme("codecraft", "'ui.background' = { bg = '#000005' }");
    load("codecraft", true, "");
    check(bg(UI_TEXT) == 5 && fg(UI_TEXT) == 0xffffff);
    put_theme("codecraft", "'ui.text' = '#000005'");
    load("codecraft", true, "");
    check(bg(UI_TEXT) == 0xffffff);
    editor_free();
}

static void bad_themes(void)
{
    start();
    load("none", false, "There is no theme \"none\"");
    // What can be used is, and the first mistake is reported.
    put_theme("mine", "string = '#000006'\ntype = 'blu'\nkeyword = 'pale'\nlabel = {modifiers = ['fat']}\n[palette]\npale = 'white'");
    load("mine", true, "mine.toml, line 4: there is no modifier \"fat\"");
    check(fg(SYN_STRING) == 6 && fg(SYN_TYPE) == NO_COLOR);
    put_theme("mine", "string = '#000007'\n\ntype = 'blu'");
    load("mine", true, "mine.toml, line 3: there is no colour \"blu\"");
    put_theme("mine", "type = 'pale'\n[palette]\npale = '#12345'");
    load("mine", true, "mine.toml, line 3: this is no colour: \"#12345\"");

    theme_use_default();
    put_theme("mine", "string = '#000008'\ntype = 'blue");
    load("mine", false, "mine.toml, line 2: a quote is missing");
    put_theme("child", "inherits = 'mine'");
    load("child", false, "mine.toml, line 2: a quote is missing");
    platform_read_fails = true;
    load("mine", false, "mine.toml: made to fail");
    platform_read_fails = false;
    check(fg(SYN_STRING) == 0xcccccc); // as it was

    for (int n = 1; n < 40; n++) {
        Buf problem = {0};
        theme_use_default();
        mem_fail_at = n;
        bool ok = theme_load("codecraft", &problem);
        bool failed = mem_fail_at == 0;
        mem_fail_at = 0;
        check(ok || failed);
        check(bg(UI_TEXT) == (ok ? 0x1a1411 : 0x3b224c));
        buf_free(&problem);
    }
    editor_free();
}

// ---- config.toml

static void check_settings(const char *text, const char *message, int line)
{
    if (text)
        put_file(FOLDER "/config.toml", text);
    buf_clear(&ed.status);
    theme_use_default();
    settings_load();
    check_same(buf_string(&ed.status), message, __FILE__, line);
}
#define settings(text, message) check_settings(text, message, __LINE__)

static void settings_at_the_start(void)
{
    start();
    settings(NULL, "");
    check(bg(UI_TEXT) == 0x3b224c);
    settings("theme = \"codecraft\"\n[editor]\nscrolloff = 5\n", "");
    check(bg(UI_TEXT) == 0x1a1411);
    settings("theme = \"nothing\"", "There is no theme \"nothing\"");
    // Opening a file, which comes next, doesn't hide it.
    char *names[] = {FOLDER "/config.toml"};
    editor_open_files(names, 1);
    check_text(buf_string(&ed.status), "There is no theme \"nothing\"");
    settings("theme = \"codecraft\"\n[editor\n", "config.toml, line 2: a ] is missing");
    check(bg(UI_TEXT) == 0x1a1411);
    settings("theme = \"nothing\"\n[editor\n", "There is no theme \"nothing\"; config.toml, line 2: a ] is missing");
    platform_read_fails = true;
    settings("theme = \"codecraft\"", "config.toml: made to fail");
    platform_read_fails = false;
    editor_free();
}

void tests(void)
{
    toml_values();
    toml_mistakes();
    a_theme();
    themes_based_on_others();
    themes_that_come_with_amix();
    bad_themes();
    settings_at_the_start();
}
