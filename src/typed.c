// The colon: finding the command that was typed, and running it.
#include "typed.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#include "commands.h"
#include "completion.h"
#include "prompt.h"

const TypedCommand *const command_lists[] = {file_commands, text_commands, shell_commands, NULL};

bool has_alias(const TypedCommand *command, const char *name, long len)
{
    for (const char *alias = command->aliases; alias && *alias; alias += strspn(alias, " ")) {
        long alias_len = strcspn(alias, " ");
        if (alias_len == len && memcmp(alias, name, len) == 0)
            return true;
        alias += alias_len;
    }
    return false;
}

static bool is_called(const TypedCommand *command, const char *name, long len)
{
    bool is_its_name = (long)strlen(command->name) == len && memcmp(command->name, name, len) == 0;
    return is_its_name || has_alias(command, name, len);
}

const TypedCommand *find_typed_command(const char *name, long len)
{
    bool force = len > 1 && name[len - 1] == '!';
    for (int i = 0; command_lists[i]; i++)
        for (const TypedCommand *command = command_lists[i]; command->name; command++)
            if ((!force || command->force_help) && is_called(command, name, force ? len - 1 : len))
                return command;
    return NULL;
}

static bool has_right_count(const TypedCommand *command, int count)
{
    bool is_fine = count >= command->least && (command->most < 0 || count <= command->most);
    bool is_exact = command->least == command->most;
    int wanted = count < command->least ? command->least : command->most;
    if (!is_fine)
        show_error("'%s': expected %s %d argument%s, got %d", command->name, is_exact ? "exactly" : wanted == command->least ? "at least" : "at most",
            wanted, wanted == 1 ? "" : "s", count);
    return is_fine;
}

static bool is_line_number(const char *text, long len)
{
    for (long i = 0; i < len; i++)
        if (!isdigit((unsigned char)text[i]))
            return false;
    return len > 0;
}

static void run_line(const char *text, long len)
{
    while (len > 0 && is_blank_char((unsigned char)text[len - 1]))
        len--;
    long name_len = command_name_length(text, len);
    if (is_line_number(text, len)) {
        go_to_line_number(atol(text));
        return;
    }
    const TypedCommand *command = find_typed_command(text, name_len);
    CommandLine line;
    if (!command)
        show_error("no such command: '%.*s'", (int)name_len, text);
    else if (command_line_read(&line, text, len, command->is_raw)) {
        if (has_right_count(command, line.count))
            command->run(&line);
        command_line_free(&line);
    }
}

static void line_closed(bool entered)
{
    Buf line = {0};
    completion_stop();
    if (entered && prompt_take_entered(&line))
        run_line(line.data, line.len);
    buf_free(&line);
}

void type_command(void)
{
    prompt_open(":", COMMAND_REGISTER, completion_restart, line_closed);
    completion_restart();
}

void run_or_type_command(const char *name)
{
    if (find_typed_command(name, strlen(name))->least == 0) {
        run_line(name, strlen(name));
        return;
    }
    Buf line = {0};
    type_command();
    buf_add_string(&line, name);
    buf_add_char(&line, ' ');
    prompt_show_line(&line);
    completion_restart();
    buf_free(&line);
}
