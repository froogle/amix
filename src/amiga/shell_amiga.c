// Running a command of AmigaDOS while still looking at the keyboard.
//
// A process of its own waits for the command, as AmigaDOS only tells how it
// ended to one that waits. The command reads and writes files in T:.
#include "../platform.h"

#include <dos/dosextens.h>
#include <dos/dostags.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <stdio.h>
#include <string.h>

#include "platform_amiga.h"

#define MOST_OUTPUT 200000
#define LONGEST_COMMAND 500    // of what the shell takes
#define LOOKS_TO_STOP 50       // about two seconds
#define COMMAND_STACK 40000    // compilers need more than the usual 4000
#define WAITER_STACK 8192

static struct {
    char text[LONGEST_COMMAND + 1];
    char input_name[40], output_name[40];
    BPTR input, output;
    LONG status, error;
    volatile bool is_done;
    bool is_left;               // it didn't stop, and nobody waits for it now
} job;

// This is the other process. Once is_done is set, amix may end, and its code
// goes from memory. So nobody else may run from then until we are gone.
static void wait_for_command(void)
{
    struct TagItem tags[] = {
        {SYS_Input, job.input}, {SYS_Output, job.output}, {SYS_UserShell, TRUE},
        {NP_StackSize, COMMAND_STACK}, {NP_WindowPtr, 0}, {TAG_END, 0},
    };
    job.status = SystemTagList(job.text, tags);
    job.error = IoErr();
    Forbid();
    job.is_done = true;
}

static void clean_up(void)
{
    if (job.input)
        Close(job.input);
    if (job.output)
        Close(job.output);
    if (job.input_name[0])
        DeleteFile(job.input_name);
    if (job.output_name[0])
        DeleteFile(job.output_name);
    job.input = job.output = 0;
    job.is_left = false;
}

// T: isn't there on every machine.
static BPTR create(char *name, const char *kind)
{
    static const char *const folders[] = {"T:", "RAM:"};
    BPTR file = 0;
    platform_ask_for_disks(false);
    for (int i = 0; i < 2 && !file; i++) {
        sprintf(name, "%samix-%s-%lx", folders[i], kind, (unsigned long)FindTask(NULL));
        file = Open(name, MODE_NEWFILE);
    }
    platform_ask_for_disks(true);
    return file;
}

static bool prepare(const char *input, long len)
{
    BPTR file = create(job.input_name, "in");
    bool ok = file && Write(file, (APTR)input, len) == len;
    LONG error = IoErr();
    if (file && !Close(file) && ok) {
        ok = false;
        error = IoErr();
    }
    job.input = ok ? Open(job.input_name, MODE_OLDFILE) : 0;
    job.output = job.input ? create(job.output_name, "out") : 0;
    if (job.output)
        return true;
    return failed_with(ok ? IoErr() : error);
}

static bool says_too_much(void)
{
    struct FileInfoBlock *info = AllocDosObject(DOS_FIB, NULL);
    bool is_too_much = info && ExamineFH(job.output, info) && info->fib_Size > MOST_OUTPUT;
    if (info)
        FreeDosObject(DOS_FIB, info);
    return is_too_much;
}

static void ask_to_stop(void)
{
    Forbid();
    for (LONG i = MaxCli(); i > 0; i--) {
        struct Process *process = FindCliProc(i);
        // Known by its output, as 3.1 gives it a name of its own.
        const struct CommandLineInterface *cli = process ? BADDR(process->pr_CLI) : NULL;
        if (cli && cli->cli_StandardOutput == job.output)
            Signal(&process->pr_Task, SIGBREAKF_CTRL_C | SIGBREAKF_CTRL_D);
    }
    Permit();
}

// Wait until it ends. When it has to stop before that, says why, else NULL.
static const char *wait_or_stop(void)
{
    const char *why = NULL;
    int left = LOOKS_TO_STOP;
    while (!job.is_done && left > 0) {
        if (!why && platform_escape_is_waiting()) {
            platform_drop_escape();
            why = "stopped";
        } else if (!why && says_too_much())
            why = "stopped, as it said more than amix can take";
        if (why) {
            ask_to_stop();
            left--;
        }
        Delay(1);
    }
    if (job.is_done)
        return why;
    job.is_left = true;
    return "it doesn't stop, and goes on by itself";
}

static bool read_output(Buf *text)
{
    static char chunk[512];
    BPTR file = Open(job.output_name, MODE_OLDFILE);
    if (!file)
        return failed_with(IoErr());
    long got;
    while ((got = Read(file, chunk, sizeof chunk)) > 0 && text->len <= MOST_OUTPUT)
        buf_add(text, chunk, got);
    LONG error = IoErr();
    Close(file);
    if (text->failed)
        return failed_with(ERROR_NO_FREE_STORE);
    // It may have ended before anyone saw how much it was.
    if (text->len > MOST_OUTPUT)
        return failed_because("it said more than amix can take");
    return got >= 0 || failed_with(error);
}

bool platform_run(const char *command, const char *input, long len, RunResult *result)
{
    if (job.is_left && !job.is_done)
        return failed_because("the one before is still running");
    if (job.is_left)
        clean_up();
    if (strlen(command) > LONGEST_COMMAND)
        return failed_because("the command is too long");
    memset(&job, 0, sizeof job);
    strcpy(job.text, command);
    struct TagItem tags[] = {
        {NP_Entry, (ULONG)wait_for_command}, {NP_Name, (ULONG)"amix waits for a command"},
        {NP_StackSize, WAITER_STACK}, {NP_Cli, TRUE}, {NP_WindowPtr, 0}, {TAG_END, 0},
    };
    bool started = prepare(input, len) && (CreateNewProc(tags) || failed_with(ERROR_NO_FREE_STORE));
    if (!started) {
        clean_up();
        return false;
    }
    const char *why = wait_or_stop();
    if (job.is_left)
        return failed_because(why);
    Close(job.output);
    job.output = 0;
    bool ok = read_output(&result->output);
    clean_up();
    if (why)
        return failed_because(why);
    if (job.status == -1)
        return failed_with(job.error);
    result->status = job.status;
    result->failed = job.status >= RETURN_ERROR;
    return ok;
}

void platform_wait_for_commands(void)
{
    if (!job.is_left)
        return;
    if (!job.is_done && Output())
        PutStr("amix: waiting for a command that is still running\n");
    while (!job.is_done)
        Delay(10);
    clean_up();
}
