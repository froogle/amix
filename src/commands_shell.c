// Running the machine's own commands on what is selected.
#include <string.h>

#include "commands.h"
#include "output.h"
#include "prompt.h"
#include "typed.h"

typedef enum { REPLACE_WITH_OUTPUT, ONLY_RUN, INSERT_OUTPUT, APPEND_OUTPUT, KEEP_SUCCESSFUL } ShellUse;

void (*editor_draw_now)(void);

// Says what went wrong. When the command fails, what it said tells why.
static bool run(const char *command, const Buf *input, RunResult *result, bool may_fail)
{
    *result = (RunResult){0};
    bool ran = platform_run(command, input ? input->data : NULL, input ? input->len : 0, result);
    bool ok = ran && (may_fail || !result->failed);
    if (!ran)
        show_error("Shell command: %s", platform_problem());
    else if (!ok)
        show_error("Shell command failed: status %d", result->status);
    if (!ok)
        output_show(result->output.data, result->output.len);
    return ok;
}

static void say_running(const char *command)
{
    show_status("Running %s (Esc stops it)", command);
    if (editor_draw_now)
        editor_draw_now();
    buf_clear(&ed.status);
}

static Buf selected_text(Range r)
{
    Buf text = {0};
    long from = range_from(r), len = range_to(r) - from;
    if (buf_reserve(&text, len)) {
        text_copy(current_text(), from, len, text.data);
        text.len = len;
    }
    return text;
}

// All commands run before anything changes, so that a failure changes nothing.
static void change_with_command(const char *command, ShellUse use)
{
    const Text *t = current_text();
    const Selection *s = &ed.view->selection;
    bool runs_once = use == INSERT_OUTPUT || use == APPEND_OUTPUT;
    EditList edits = {0};
    Selection after = {.primary = s->primary};
    RunResult result = {0};
    long moved = 0;
    bool ok = true;
    for (long i = 0; i < s->count && ok; i++) {
        long from = range_from(s->ranges[i]), to = range_to(s->ranges[i]);
        if (!runs_once) {
            Buf input = selected_text(s->ranges[i]);
            buf_free(&result.output);
            if (input.failed)
                show_error("Out of memory");
            ok = !input.failed && run(command, &input, &result, false);
            buf_free(&input);
        } else if (i == 0) {
            ok = run(command, NULL, &result, false);
        }
        long len = result.output.len;
        // Commands end what they say with a line break, which isn't wanted
        // inside a line.
        bool ends_line = to > 0 && text_at(t, to - 1) == '\n';
        if (len > 0 && result.output.data[len - 1] == '\n' && !ends_line)
            len--;
        if (use == INSERT_OUTPUT)
            to = from;
        if (use == APPEND_OUTPUT)
            from = to;
        if (ok && use != ONLY_RUN) {
            edit_add(&edits, from, to, result.output.data, len);
            selection_add(&after, range_make(from + moved, from + moved + len));
        }
        moved += len - (to - from);
    }
    if (ok && use != ONLY_RUN) {
        apply_edits(&edits, &after);
    } else {
        edit_free(&edits);
        selection_free(&after);
    }
    buf_free(&result.output);
}

static void keep_successful(const char *command)
{
    const Selection *s = &ed.view->selection;
    Selection kept = {0};
    bool ok = true;
    for (long i = 0; i < s->count && ok; i++) {
        RunResult result = {0};
        Buf input = selected_text(s->ranges[i]);
        if (input.failed)
            show_error("Out of memory");
        ok = !input.failed && run(command, &input, &result, true);
        if (i == s->primary)
            kept.primary = kept.count;
        if (ok && result.status == 0)
            selection_add(&kept, s->ranges[i]);
        buf_free(&input);
        buf_free(&result.output);
    }
    if (ok && kept.count == 0)
        show_error("No selections remaining");
    if (!ok || kept.count == 0) {
        selection_free(&kept);
        return;
    }
    if (kept.primary == kept.count)
        kept.primary--;
    set_selection(&kept);
}

static void use_command(const char *command, ShellUse use)
{
    say_running(command);
    if (use == KEEP_SUCCESSFUL)
        keep_successful(command);
    else
        change_with_command(command, use);
}

// ---- The keys

static ShellUse asked_use;

static void command_changed(void)
{
}

static void command_entered(bool entered)
{
    Buf line = {0};
    if (entered && prompt_take_entered(&line) && *buf_string(&line))
        use_command(line.data, asked_use);
    buf_free(&line);
}

static void ask_for_command(const char *label, ShellUse use)
{
    asked_use = use;
    prompt_open(label, SHELL_REGISTER, command_changed, command_entered);
}

void pipe_selections(void)
{
    ask_for_command("pipe:", REPLACE_WITH_OUTPUT);
}

void pipe_selections_to(void)
{
    ask_for_command("pipe-to:", ONLY_RUN);
}

void insert_command_output(void)
{
    ask_for_command("insert-output:", INSERT_OUTPUT);
}

void append_command_output(void)
{
    ask_for_command("append-output:", APPEND_OUTPUT);
}

void keep_with_command(void)
{
    ask_for_command("keep-pipe:", KEEP_SUCCESSFUL);
}

// ---- After a colon

static void run_and_show(const CommandLine *line)
{
    RunResult result;
    say_running(line->words[0]);
    if (run(line->words[0], NULL, &result, false)) {
        output_show(result.output.data, result.output.len);
        show_status("Command run");
    }
    buf_free(&result.output);
}

static void type_pipe(const CommandLine *line)
{
    use_command(line->words[0], REPLACE_WITH_OUTPUT);
}

static void type_pipe_to(const CommandLine *line)
{
    use_command(line->words[0], ONLY_RUN);
}

static void type_insert_output(const CommandLine *line)
{
    use_command(line->words[0], INSERT_OUTPUT);
}

static void type_append_output(const CommandLine *line)
{
    use_command(line->words[0], APPEND_OUTPUT);
}

const TypedCommand shell_commands[] = {
    {"insert-output", 0, type_insert_output, 1, -1, "Run shell command, inserting output before each selection.", 0, true, WORDS_NONE},
    {"append-output", 0, type_append_output, 1, -1, "Run shell command, appending output after each selection.", 0, true, WORDS_NONE},
    {"pipe", "|", type_pipe, 1, -1, "Pipe each selection to the shell command.", 0, true, WORDS_NONE},
    {"pipe-to", 0, type_pipe_to, 1, -1, "Pipe each selection to the shell command, ignoring output.", 0, true, WORDS_NONE},
    {"run-shell-command", "sh !", run_and_show, 1, -1, "Run a shell command", 0, true, WORDS_NONE},
    {0},
};
