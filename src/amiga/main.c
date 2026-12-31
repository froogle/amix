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
#include "keyboard.h"
#include "window.h"

#define VERSION "1.0"
#define DATE "31.12.2026"
#define WHEEL_ROWS 3
#define WHEEL_UP 0x7a
#define WHEEL_DOWN 0x7b
#define ALT_KEYS (IEQUALIFIER_LALT | IEQUALIFIER_RALT)

static const char version[] __attribute__((used)) = "$VER: amix " VERSION " (" DATE ")";

struct Library *KeymapBase;

// ---- What the user does

static bool dragging;

static void mouse_moved(const struct IntuiMessage *message)
{
    int x, y;
    if (!dragging)
        return;
    window_cell_at(message->MouseX, message->MouseY, &x, &y);
    editor_drag(x, y);
}

static void mouse_button(const struct IntuiMessage *message)
{
    int x, y;
    if (message->Code == SELECTUP)
        dragging = false;
    if (message->Code != SELECTDOWN)
        return;
    window_cell_at(message->MouseX, message->MouseY, &x, &y);
    editor_press(x, y, message->Qualifier & ALT_KEYS);
    dragging = true;
}

static void key_pressed(const struct IntuiMessage *message)
{
    if (message->Code == WHEEL_UP || message->Code == WHEEL_DOWN) {
        int x, y;
        window_cell_at(message->MouseX, message->MouseY, &x, &y);
        editor_wheel(x, y, message->Code == WHEEL_UP ? -WHEEL_ROWS : WHEEL_ROWS);
        return;
    }
    int keys[MAX_KEYS_AT_ONCE];
    int count = keyboard_read(message, keys);
    for (int i = 0; i < count; i++)
        editor_key(keys[i]);
}

static void handle(const struct IntuiMessage *message)
{
    switch (message->Class) {
    case IDCMP_CLOSEWINDOW:
        editor_close();
        break;
    case IDCMP_NEWSIZE:
        window_resized();
        break;
    case IDCMP_RAWKEY:
        key_pressed(message);
        break;
    case IDCMP_MOUSEBUTTONS:
        mouse_button(message);
        break;
    case IDCMP_MOUSEMOVE:
        mouse_moved(message);
        break;
    }
}

// Everything that is waiting is handled before the window is drawn once, so
// that drawing never falls behind a key held down.
static void run_editor(void)
{
    struct MsgPort *port = window_get()->UserPort;
    while (!editor_is_closing()) {
        window_draw();
        ULONG signals = Wait(1UL << port->mp_SigBit | SIGBREAKF_CTRL_C);
        if (signals & SIGBREAKF_CTRL_C)
            editor_close();
        struct IntuiMessage *message;
        while (!editor_is_closing() && (message = (struct IntuiMessage *)GetMsg(port))) {
            handle(message);
            ReplyMsg((struct Message *)message);
        }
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
    // Questions such as "Please insert volume..." come up beside our window.
    process->pr_WindowPtr = window_get();
    if (editor_init(window_columns(), window_rows())) {
        editor_open_files(names, count);
        window_use_theme();
        window_resized();
        run_editor();
        result = RETURN_OK;
    } else {
        complain("not enough memory");
    }
    editor_free();
    process->pr_WindowPtr = old_window;
    window_close();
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

// Started by an icon: ours, or that of a file that names amix as its tool.
static int start_from_workbench(const struct WBStartup *startup)
{
    static char full[512];
    char *name = full;
    bool has_file = startup->sm_NumArgs > 1;
    if (has_file) {
        const struct WBArg *file = &startup->sm_ArgList[1];
        has_file = NameFromLock(file->wa_Lock, full, sizeof full) && AddPart(full, (STRPTR)file->wa_Name, sizeof full);
    }
    return edit(&name, has_file ? 1 : 0);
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
