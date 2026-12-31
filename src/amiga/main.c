// amix: starting up, and passing what the user does on to the editor.
#include <dos/dosextens.h>
#include <exec/memory.h>
#include <graphics/gfxbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/keymap.h>
#include <workbench/startup.h>

#include "../app.h"
#include "../platform.h"
#include "keyboard.h"
#include "window.h"

#define VERSION "1.0"
#define DATE "31.12.2026"
#define WHEEL_UP 0x7a
#define WHEEL_DOWN 0x7b
#define ALT_KEYS (IEQUALIFIER_LALT | IEQUALIFIER_RALT)

static const char version[] __attribute__((used)) = "$VER: amix " VERSION " (" DATE ")";

struct Library *KeymapBase;

// ---- What the user does

// Each of these says whether the window may look different now.

static bool mouse_moved(const struct IntuiMessage *message)
{
    int x, y;
    window_cell_at(message->MouseX, message->MouseY, &x, &y);
    return editor_drag(x, y);
}

static bool mouse_button(const struct IntuiMessage *message)
{
    int x, y;
    // We only hear of the mouse moving while the button is down.
    if (message->Code == SELECTUP)
        ReportMouse(FALSE, window_get());
    if (message->Code != SELECTDOWN)
        return false;
    ReportMouse(TRUE, window_get());
    window_cell_at(message->MouseX, message->MouseY, &x, &y);
    editor_press(x, y, message->Qualifier & ALT_KEYS);
    return true;
}

static bool key_pressed(const struct IntuiMessage *message)
{
    if (message->Code == WHEEL_UP || message->Code == WHEEL_DOWN) {
        int x, y;
        window_cell_at(message->MouseX, message->MouseY, &x, &y);
        editor_wheel(x, y, message->Code == WHEEL_UP ? -1 : 1);
        return true;
    }
    int keys[MAX_KEYS_AT_ONCE];
    int count = keyboard_read(message, keys);
    for (int i = 0; i < count; i++)
        editor_key(keys[i]);
    return count > 0;
}

static bool handle(const struct IntuiMessage *message)
{
    switch (message->Class) {
    case IDCMP_CLOSEWINDOW:
        editor_close();
        return true;
    case IDCMP_NEWSIZE:
        window_resized();
        return true;
    case IDCMP_INTUITICKS:
        return editor_tick();
    case IDCMP_RAWKEY:
        return key_pressed(message);
    case IDCMP_MOUSEBUTTONS:
        return mouse_button(message);
    case IDCMP_MOUSEMOVE:
        return mouse_moved(message);
    }
    return false;
}

// Everything that is waiting is handled before the window is drawn once, so
// that drawing never falls behind a key held down. When nothing is, there may
// be work left that takes a moment at a time.
static void run_editor(void)
{
    struct MsgPort *port = window_get()->UserPort;
    ULONG wanted = 1UL << port->mp_SigBit | SIGBREAKF_CTRL_C;
    bool changed = true;
    while (!editor_is_closing()) {
        if (editor_theme_is_new()) {
            window_use_theme();
            window_resized();
        }
        if (changed)
            window_draw();
        ULONG signals = editor_has_work() ? SetSignal(0, wanted) & wanted : Wait(wanted);
        changed = signals == 0 && editor_work();
        if (signals & SIGBREAKF_CTRL_C) {
            editor_close();
            changed = true;
        }
        struct IntuiMessage *message;
        while (!editor_is_closing() && (message = (struct IntuiMessage *)GetMsg(port))) {
            changed |= handle(message);
            ReplyMsg((struct Message *)message);
        }
        window_want_ticks(editor_wants_ticks());
    }
}

// ---- Starting

static void complain(const char *what)
{
    struct EasyStruct request = {sizeof request, 0, (STRPTR)"amix", (STRPTR)what, (STRPTR)"OK"};
    if (Output())
        Printf("amix: %s\n", (ULONG)what);
    else
        EasyRequestArgs(NULL, &request, NULL, NULL);
}

static int edit(char **names, int count)
{
    int result = RETURN_FAIL;
    struct Process *process = (struct Process *)FindTask(NULL);
    APTR old_window = process->pr_WindowPtr;
    history_limit = AvailMem(MEMF_ANY) / 8;
    if (!window_open()) {
        complain("could not open a window");
        return result;
    }
    // No questions about ENVARC: when that isn't there.
    process->pr_WindowPtr = (APTR)-1;
    editor_draw_now = window_draw;
    bool started = editor_init(window_columns(), window_rows());
    if (started)
        settings_load();
    // Later ones such as "Please insert volume..." come up beside our window.
    process->pr_WindowPtr = window_get();
    if (started) {
        editor_open_files(names, count);
        run_editor();
        result = RETURN_OK;
    } else {
        complain("not enough memory");
    }
    editor_free();
    platform_restore_folder();
    process->pr_WindowPtr = old_window;
    window_close();
    platform_wait_for_commands();
    return result;
}

static int count_names(char **names)
{
    int count = 0;
    while (names && names[count])
        count++;
    return count;
}

static int start_from_shell(void)
{
    LONG names = 0;
    struct RDArgs *args = ReadArgs("FILE/M", &names, NULL);
    if (!args) {
        PrintFault(IoErr(), "amix");
        return RETURN_ERROR;
    }
    int result = edit((char **)names, count_names((char **)names));
    FreeArgs(args);
    return result;
}

#define MOST_ICONS 10

// Started by an icon: ours, or those of files that name amix as their tool.
static int start_from_workbench(const struct WBStartup *startup)
{
    static char full[MOST_ICONS][512];
    char *names[MOST_ICONS];
    int count = 0;
    for (int i = 1; i < startup->sm_NumArgs && count < MOST_ICONS; i++) {
        const struct WBArg *file = &startup->sm_ArgList[i];
        names[count] = full[count];
        if (NameFromLock(file->wa_Lock, full[count], sizeof *full) && AddPart(full[count], (STRPTR)file->wa_Name, sizeof *full))
            count++;
    }
    return edit(names, count);
}

// ---- A stack of our own. The shell gives 4 KB, and that isn't enough.

#define STACK_SIZE 65536UL

static struct StackSwapStruct stack;
static const struct WBStartup *startup_message; // NULL when started from a shell
static int exit_code = RETURN_FAIL;

static void __attribute__((noinline)) start(void)
{
    if (GfxBase->LibNode.lib_Version < 39) {
        complain("this needs AmigaOS 3.0 or later");
        return;
    }
    KeymapBase = OpenLibrary("keymap.library", 37);
    exit_code = startup_message ? start_from_workbench(startup_message) : start_from_shell();
    CloseLibrary(KeymapBase);
}

// Nothing here may be on the stack, as that changes halfway. So `start` takes
// no arguments, gives nothing back and is never made part of this.
static void __attribute__((noinline)) start_on_big_stack(void)
{
    StackSwap(&stack);
    start();
    StackSwap(&stack);
}

int main(int argc, char **argv)
{
    startup_message = argc == 0 ? (const struct WBStartup *)argv : NULL;
    stack.stk_Lower = AllocMem(STACK_SIZE, MEMF_ANY);
    if (!stack.stk_Lower) {
        complain("not enough memory");
        return RETURN_FAIL;
    }
    APTR memory = stack.stk_Lower;
    stack.stk_Upper = (ULONG)stack.stk_Lower + STACK_SIZE;
    stack.stk_Pointer = (APTR)stack.stk_Upper;
    start_on_big_stack();
    FreeMem(memory, STACK_SIZE);
    return exit_code;
}
