// Running commands on what is selected, with the machine's own shell. H stands
// for the command of helper.c. What is expected is what Helix does, except
// that here a command that fails never changes the text.
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "disk.h"
#include "failing.h"
#include "output.h"
#include "prompt.h"
#include "typing.h"

// As press, with each H as the name of the helper.
static void run(const char *keys)
{
    Buf all = {0};
    for (; *keys; keys++) {
        if (*keys == 'H')
            buf_add_string(&all, disk_helper());
        else
            buf_add_char(&all, *keys);
    }
    press(buf_string(&all));
    buf_free(&all);
}

static void check_run(const char *before, const char *keys, const char *after, int line)
{
    open_marked(before);
    run(keys);
    check_same(marked_text(), after, __FILE__, line);
    close_editor();
}
#define runs(before, keys, after) check_run((before), (keys), (after), __LINE__)

static const char *status(void)
{
    return buf_string(&ed.status);
}

static void piping(void)
{
    runs("#[one|]# two\n", "|H upper<ret>", "#[ONE|]# two\n");
    runs("#[|one]# two\n", "|H upper<ret>", "#[ONE|]# two\n");
    runs("#[one|]# #(two|)#\n", "|H upper<ret>", "#[ONE|]# #(TWO|)#\n");
    runs("#(one|)# #[two|]#\n", "|H say longer<ret>", "#(longer|)# #[longer|]#\n");
    // The last line break only stays where one was selected.
    runs("#[one|]# two\n", "|H say hi<ret>", "#[hi|]# two\n");
    runs("#[one\n|]#two\n", "|H say hi<ret>", "#[hi\n|]#two\n");
    runs("#[one\n|]#two\n", "|H upper<ret>", "#[ONE\n|]#two\n");
    runs("#[one|]# two\n", "|H say a b<ret>", "#[a\nb|]# two\n");
    runs("#[one|]# two\n", "|H none<ret>", "#[ |]#two\n");
    // It is one change, and select mode stays.
    runs("#[one|]# #(two|)#\n", "|H upper<ret>u", "#[one|]# #(two|)#\n");
    runs("#[o|]#ne two\n", "ve|H say hi<ret>l", "#[hi |]#two\n");
    runs("#[one|]# two\n", "<A-|>H upper<ret>", "#[one|]# two\n");
    runs("#[one|]# two\n", ":pipe H upper<ret>", "#[ONE|]# two\n");
    runs("#[one|]# two\n", ":| H upper<ret>", "#[ONE|]# two\n");
    runs("#[one|]# two\n", ":pipe-to H upper<ret>", "#[one|]# two\n");
    // Enter alone does the last one again.
    runs("#[one|]# two\n", "|H say hi<ret>;|<ret>", "h#[hi|]# two\n");
    runs("#[one|]# two\n", "|<ret>", "#[one|]# two\n");
    runs("#[one|]# two\n", "|H upper<esc>", "#[one|]# two\n");
}

static void inserting(void)
{
    runs("#[one|]# two\n", "!H say hi<ret>", "#[hi|]#one two\n");
    runs("#[one|]# #(two|)#\n", "!H say hi<ret>", "#[hi|]#one #(hi|)#two\n");
    runs("#[one\n|]#two\n", "!H say hi<ret>", "#[hi\n|]#one\ntwo\n");
    runs("#[one|]# two\n", "<A-!>H say hi<ret>", "one#[hi|]# two\n");
    runs("#[one|]# #(two|)#\n", "<A-!>H say hi<ret>", "one#[hi|]# two#(hi|)#\n");
    runs("#[one|]# two\n", ":insert-output H say hi<ret>", "#[hi|]#one two\n");
    runs("#[one|]# two\n", ":append-output H say hi<ret>", "one#[hi|]# two\n");
    runs("#[one|]# two\n", ":insert-output H say %{cursor_column}<ret>", "#[3|]#one two\n");
    runs("#[|]#", "!H say hi<ret>", "#[hi|]#");
}

static void keeping(void)
{
    runs("#[one|]# #(two|)# #(three|)#\n", "$H has-o<ret>", "#[one|]# #(two|)# three\n");
    runs("#(one|)# #(two|)# #[three|]#\n", "$H has-o<ret>", "#(one|)# #[two|]# three\n");
    open_marked("#[a|]# #(b|)#\n");
    run("$H has-o<ret>");
    check_text(marked_text(), "#[a|]# #(b|)#\n");
    check_text(status(), "No selections remaining");
    check(!output_is_open());
    close_editor();
}

static void going_wrong(void)
{
    // The first one works, and yet nothing changes.
    open_marked("#[one|]# #(two|)#\n");
    run("|H fail-on-two<ret>");
    check_text(marked_text(), "#[one|]# #(two|)#\n");
    check_text(status(), "Shell command failed: status 20");
    run("<esc>|H fail<ret>");
    check_text(marked_text(), "#[one|]# #(two|)#\n");
    check(output_is_open());
    check(strncmp(buf_string(&output.text), "line 3: a mistake\n", 18) == 0);
    run("<esc>!H fail<ret>");
    check_text(marked_text(), "#[one|]# #(two|)#\n");
    check_text(status(), "Shell command failed: status 20");
    run("<esc>|no-such-command<ret>");
    check_text(marked_text(), "#[one|]# #(two|)#\n");
    check(ed.status_is_error && strstr(status(), "Shell command"));
    close_editor();

    // Esc ends one that would never end, and then the next still runs.
    open_marked("#[one|]# two\n");
    platform_escape_after = 10;
    run("|H loop<ret>");
    check(!platform_escape_waits); // nor does it do anything else
    check_text(status(), "Shell command: stopped");
    check_text(marked_text(), "#[one|]# two\n");
    run("<esc>|H flood<ret>");
    check_text(status(), "Shell command: stopped, as it said more than amix can take");
    check_text(marked_text(), "#[one|]# two\n");
    // It may have ended before anyone looked how much it said.
    run("<esc>|H much<ret>");
    check(ed.status_is_error && strstr(status(), "it said more than amix can take"));
    check_text(marked_text(), "#[one|]# two\n");
    run("<esc>|H upper<ret>");
    check_text(marked_text(), "#[ONE|]# two\n");
    // One that doesn't listen is left behind.
    platform_escape_after = 20; // it has begun by then
    run("|H stubborn<ret>");
    check(!platform_escape_waits); // nor does it do anything else
    check_text(status(), "Shell command: it doesn't stop, and goes on by itself");
    close_editor();
    platform_wait_for_commands();
    runs("#[one|]# two\n", "|H upper<ret>", "#[ONE|]# two\n");
}

static void showing(void)
{
    open_marked("#[o|]#ne\ntwo\nthree\n");
    run(":sh H say a b c d e f g h i j<ret>");
    check_text(status(), "Command run");
    check(output_is_open() && output.count == 10 && output.width == 1);
    // Other keys go on. These two are for the box, until Esc.
    run("j");
    check_text(marked_text(), "one\n#[t|]#wo\nthree\n");
    run("<C-d>");
    check(output.first == 5 && output.text.data[output.at] == 'f');
    run("<C-d><C-d><C-d>");
    check(output.first == 9 && output.text.data[output.at] == 'j');
    run("<C-u>");
    check(output.first == 4 && output.text.data[output.at] == 'e');
    run("ix<esc>");
    check(output_is_open());
    run("<esc>");
    check(!output_is_open());
    run(":sh H none<ret>");
    check(!output_is_open());
    check_text(status(), "Command run");
    run(":sh<ret>");
    check_text(status(), "'run-shell-command': expected at least 1 argument, got 0");
    run(":! H say \"%{cursor_line}\"<ret>");
    check_text(buf_string(&output.text), "2\n");
    run(":sh H fail<ret>");
    check_text(status(), "Shell command failed: status 20");
    check(strncmp(buf_string(&output.text), "line 3: a mistake\n", 18) == 0);
    // It reads nothing, rather than wait.
    run(":sh H upper<ret>");
    check_text(status(), "Command run");
    close_editor();
    output_show("a\tb\n\tc", 6);
    check_text(buf_string(&output.text), "a       b\n        c");
    check(output.count == 2 && output.width == 9);
    output_close();
}

static void little_memory(void)
{
    static const char *const lines[] = {"|H upper", "!H say hi", "$H has-o", ":sh H say hi"};
    for (unsigned i = 0; i < sizeof lines / sizeof *lines; i++)
        for (long nth = 1; nth < 14; nth++) {
            open_marked("#[one|]# #(two|)#\n");
            run(lines[i]);
            mem_fail_at = nth;
            press("<ret>");
            mem_fail_at = 0;
            const char *now = marked_text();
            check(strcmp(now, "#[one|]# #(two|)#\n") == 0 || strcmp(now, "#[ONE|]# #(TWO|)#\n") == 0 || strcmp(now, "#[hi|]#one #(hi|)#two\n") == 0);
            close_editor();
        }
}

void tests(void)
{
    disk_helper();
    piping();
    inserting();
    keeping();
    going_wrong();
    showing();
    little_memory();
}
