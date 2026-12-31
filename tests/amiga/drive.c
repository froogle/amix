// drive <file of commands>: use amix as a person would. It presses keys and
// moves the mouse through input.device, and reads the text on screen back
// from the pixels. What it finds goes to its output.
//
//   screen <width> <height> <depth>   a public screen for amix to open on
//   start <command line>              run it and wait for its window
//   keys <keys, as Helix writes them> all at once, then wait until amix rests
//   press <keys>                      the same, without waiting
//   time <n> <keys>                   the same n times, and say how long each took
//   busy <keys>                       those, then j without waiting, and say how long until amix takes it
//   wait <n>                          fiftieths of a second
//   click <x> <y> [alt]               in characters; drag <x> <y> <x> <y>
//   wheel <x> <y> up|down             with the pointer there
//   close                             click on the close gadget
//   size <width> <height>             in pixels
//   show | colors                     the text on screen, or each cell's background pen
//   picture <name>                    <name>.png, in the folder of this run
//   copy <text> | paste               the clipboard
//   state                             window, pens and free memory
//   gone                              wait for the window to close
//   altkey <raw code> <letter>         make Alt with that key type the letter
//   icon <program> <file>             start it as Workbench does for a file's icon
//   fill <bytes left>                 use up memory
//   assign <name> <folder>            as the Assign command
#include <devices/input.h>
#include <devices/inputevent.h>
#include <dos/dostags.h>
#include <graphics/gfxbase.h>
#include <intuition/intuitionbase.h>
#include <proto/dos.h>
#include <proto/exec.h>
#include <proto/graphics.h>
#include <proto/intuition.h>
#include <proto/keymap.h>
#include <workbench/startup.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "key.h"
#include "platform.h"

struct Library *KeymapBase;
static struct IOStdReq *input;
static struct Screen *own_screen;

// ---- amix's window, seen from outside

static struct Window *find_window(void)
{
    struct Window *found = NULL;
    ULONG lock = LockIBase(0);
    for (struct Screen *screen = IntuitionBase->FirstScreen; screen; screen = screen->NextScreen)
        for (struct Window *window = screen->FirstWindow; window; window = window->NextWindow)
            if (window->Title && strcmp((char *)window->Title, "amix") == 0)
                found = window;
    UnlockIBase(lock);
    return found;
}

// It has nothing left to do: no messages, and its program is asleep.
static bool is_resting(void)
{
    struct Window *window = find_window();
    if (!window)
        return true;
    Forbid();
    struct MsgPort *port = window->UserPort;
    struct Task *task = port->mp_SigTask;
    ULONG signal = 1UL << port->mp_SigBit;
    bool resting = IsListEmpty(&port->mp_MsgList) && task->tc_State == TS_WAIT && task->tc_SigWait & signal && !(task->tc_SigRecvd & signal);
    Permit();
    return resting;
}

static void wait_until_resting(void)
{
    // Let input.device and Intuition pass on what they have first.
    for (int i = 0; i < 3000 && !is_resting(); i++)
        Delay(1);
}

static struct Window *wait_for_window(bool open)
{
    for (int i = 0; i < 1500 && (find_window() != NULL) != open; i++)
        Delay(1);
    if ((find_window() != NULL) != open)
        printf("the window did not %s\n", open ? "open" : "close");
    return find_window();
}

// ---- Keys and the mouse

static void send(int class, int subclass, int code, int qualifier, APTR address)
{
    struct InputEvent event;
    memset(&event, 0, sizeof event);
    event.ie_Class = class;
    event.ie_SubClass = subclass;
    event.ie_Code = code;
    event.ie_Qualifier = qualifier;
    event.ie_EventAddress = address;
    input->io_Command = IND_WRITEEVENT;
    input->io_Data = &event;
    input->io_Length = sizeof event;
    DoIO((struct IORequest *)input);
}

static const struct {
    int key;
    UBYTE code, qualifier;
} special[] = {
    {KEY_UP, 0x4c, 0}, {KEY_DOWN, 0x4d, 0}, {KEY_RIGHT, 0x4e, 0}, {KEY_LEFT, 0x4f, 0},
    {KEY_PAGE_UP, 0x4c, 1}, {KEY_PAGE_DOWN, 0x4d, 1}, {KEY_END, 0x4e, 1}, {KEY_HOME, 0x4f, 1},
    {KEY_BACKSPACE, 0x41, 0}, {KEY_DELETE, 0x46, 0}, {KEY_ESC, 0x45, 0}, {KEY_ENTER, 0x44, 0}, {KEY_TAB, 0x42, 0},
};

// Each press comes with the two before it, which is how accents find their letter.
static void press_code(int code, int qualifier)
{
    static ULONG before;
    send(IECLASS_RAWKEY, 0, code, qualifier, (APTR)before);
    send(IECLASS_RAWKEY, 0, code | IECODE_UP_PREFIX, qualifier, (APTR)before);
    before = (ULONG)code << 24 | (ULONG)(qualifier & 255) << 16 | before >> 16;
}

static void press_key(int key)
{
    int extra = (key & KEY_CTRL ? IEQUALIFIER_CONTROL : 0) | (key & KEY_ALT ? IEQUALIFIER_LALT : 0) | (key & KEY_SHIFT ? IEQUALIFIER_LSHIFT : 0);
    int base = key & 0xfff;
    for (unsigned i = 0; i < sizeof special / sizeof *special; i++)
        if (special[i].key == base) {
            press_code(special[i].code, special[i].qualifier | extra);
            return;
        }
    char letter = base;
    UBYTE codes[8];
    LONG count = MapANSI(&letter, 1, (STRPTR)codes, 4, NULL);
    for (int i = 0; i < count; i++)
        press_code(codes[i * 2], codes[i * 2 + 1] | extra);
}

static void press_keys(const char *keys)
{
    for (int key; (key = key_read(&keys));)
        press_key(key);
}

// Before amix gets to see any of them.
static void press_at_once(const char *keys)
{
    SetTaskPri(FindTask(NULL), 15);
    press_keys(keys);
    SetTaskPri(FindTask(NULL), 0);
}

static void point_at(int x, int y)
{
    struct IEPointerPixel place = {find_window()->WScreen, {x, y}};
    send(IECLASS_NEWPOINTERPOS, IESUBCLASS_PIXEL, IECODE_NOBUTTON, 0, &place);
}

static void point_at_cell(int x, int y)
{
    struct Window *window = find_window();
    struct TextFont *font = window->RPort->Font;
    point_at(window->LeftEdge + window->BorderLeft + x * font->tf_XSize + 3, window->TopEdge + window->BorderTop + y * font->tf_YSize + 3);
}

static void button(bool down, int qualifier)
{
    send(IECLASS_RAWMOUSE, 0, IECODE_LBUTTON | (down ? 0 : IECODE_UP_PREFIX), IEQUALIFIER_RELATIVEMOUSE | qualifier, NULL);
    Delay(5);
}

static void click(int x, int y, int qualifier)
{
    point_at_cell(x, y);
    button(true, qualifier);
    button(false, qualifier);
}

static void turn_wheel(int x, int y, bool up)
{
    point_at_cell(x, y);
    send(IECLASS_RAWKEY, 0, up ? 0x7a : 0x7b, 0, NULL);
}

static void drag(int x, int y, int to_x, int to_y)
{
    point_at_cell(x, y);
    button(true, 0);
    point_at_cell(to_x, to_y);
    Delay(5);
    button(false, 0);
}

// ---- Reading the screen

#define MAX_CELL 16

typedef struct {
    UWORD rows[MAX_CELL];
} Glyph;

static struct RastPort one_line; // ReadPixelLine8 works in here

static Glyph glyphs[256];

// The shape in a cell, turned so that its first pixel is always clear.
static Glyph shape_at(struct RastPort *rp, int x, int y, struct TextFont *font, int *background)
{
    Glyph glyph;
    static UBYTE cell[MAX_CELL * 16 + 16];
    memset(&glyph, 0, sizeof glyph);
    int first = -1;
    for (int row = 0; row < font->tf_YSize; row++) {
        ReadPixelLine8(rp, x, y + row, font->tf_XSize, cell, &one_line);
        if (first < 0)
            first = cell[0];
        for (int column = 0; column < font->tf_XSize; column++)
            glyph.rows[row] = glyph.rows[row] << 1 | (cell[column] != first);
    }
    *background = first;
    return glyph;
}

static void learn_glyphs(struct TextFont *font)
{
    static struct TextFont *learnt;
    if (font == learnt)
        return;
    learnt = font;
    struct RastPort rp;
    InitRastPort(&rp);
    rp.BitMap = AllocBitMap(32, 32, 1, BMF_CLEAR, NULL);
    SetFont(&rp, font);
    SetAPen(&rp, 1);
    SetDrMd(&rp, JAM2);
    for (int c = ' '; c < 256; c++) {
        char letter = c;
        int background;
        Move(&rp, 0, font->tf_Baseline);
        Text(&rp, &letter, 1);
        glyphs[c] = shape_at(&rp, 0, 0, font, &background);
    }
    WaitBlit();
    FreeBitMap(rp.BitMap);
}

static int letter_of(const Glyph *glyph)
{
    for (int c = ' '; c < 256; c++)
        if (memcmp(glyph, &glyphs[c], sizeof *glyph) == 0)
            return c;
    return '?';
}

static void read_screen(bool colors)
{
    struct Window *window = find_window();
    if (!window)
        return;
    struct RastPort *rp = window->RPort;
    struct TextFont *font = rp->Font;
    if (!one_line.BitMap) {
        InitRastPort(&one_line);
        one_line.BitMap = AllocBitMap(64, 1, 8, BMF_CLEAR, NULL);
    }
    learn_glyphs(font);
    int columns = (window->Width - window->BorderLeft - window->BorderRight) / font->tf_XSize;
    int rows = (window->Height - window->BorderTop - window->BorderBottom) / font->tf_YSize;
    printf("%s %dx%d\n", colors ? "colors" : "show", columns, rows);
    for (int y = 0; y < rows; y++) {
        char line[300];
        int end = 0;
        for (int x = 0; x < columns && x < 299; x++) {
            int background;
            Glyph glyph = shape_at(rp, window->BorderLeft + x * font->tf_XSize, window->BorderTop + y * font->tf_YSize, font, &background);
            line[x] = colors ? '0' + background : letter_of(&glyph);
            if (colors || line[x] != ' ')
                end = x + 1;
        }
        line[end] = '\0';
        printf("|%s\n", line);
    }
}

// ---- The rest

static long ticks(void)
{
    struct DateStamp now;
    DateStamp(&now);
    return now.ds_Minute * 3000 + now.ds_Tick;
}

static void time_keys(int times, const char *keys)
{
    long start = ticks();
    for (int i = 0; i < times; i++) {
        press_at_once(keys);
        SetTaskPri(FindTask(NULL), -5); // only looks when amix has nothing to do
        for (long j = 0; j < 1000000 && !is_resting(); j++) {
        }
    }
    SetTaskPri(FindTask(NULL), 0);
    printf("time %ld ms for %s\n", (ticks() - start) * 20 / times, keys);
}

static void wait_until_taken(void)
{
    struct List *waiting = &find_window()->UserPort->mp_MsgList;
    for (int i = 0; i < 1500 && !IsListEmpty(waiting); i++)
        Delay(1);
}

static void time_while_busy(const char *keys)
{
    press_at_once(keys);
    wait_until_taken();
    Delay(25); // to draw them
    long start = ticks();
    press_at_once("j");
    wait_until_taken();
    long taken = (ticks() - start) * 20;
    // It also sleeps for a moment while it works, so look twice.
    bool rests = is_resting();
    Delay(2);
    printf("time %ld ms until taken, then %s\n", taken, rests && is_resting() ? "resting" : "busy");
}

static long pens_in_use(void)
{
    struct Screen *screen = LockPubScreen(NULL);
    struct PaletteExtra *extra = screen->ViewPort.ColorMap->PalExtra;
    long used = 0;
    for (int i = 0; extra && i <= extra->pe_SharableColors; i++)
        used += extra->pe_RefCnt[i];
    UnlockPubScreen(NULL, screen);
    return used;
}

static void open_screen(int width, int height, int depth)
{
    static UWORD pens[] = {(UWORD)~0};
    SetChipRev(SETCHIPREV_BEST); // SetPatch does this on a real system
    own_screen = OpenScreenTags(NULL, SA_Width, width, SA_Height, height, SA_Depth, depth, SA_DisplayID, HIRES_KEY,
        SA_PubName, (ULONG)"TEST", SA_Title, (ULONG)"Test", SA_Pens, (ULONG)pens, SA_SharePens, TRUE, TAG_DONE);
    if (!own_screen) {
        printf("no screen\n");
        return;
    }
    PubScreenStatus(own_screen, 0);
    SetDefaultPubScreen("TEST");
}

// The emulator's side takes the picture and then writes "taken" in the file.
static void take_picture(const char *name)
{
    Delay(10);
    BPTR file = Open("SYS:picture", MODE_NEWFILE);
    Write(file, (APTR)name, strlen(name));
    Close(file);
    char answer[6] = "";
    for (int i = 0; i < 3000 && memcmp(answer, "taken", 5) != 0; i++) {
        Delay(5);
        file = Open("SYS:picture", MODE_OLDFILE);
        Read(file, answer, 5);
        Close(file);
    }
}

static void start_amix(const char *command)
{
    BPTR nothing_in = Open("NIL:", MODE_OLDFILE), out = Open("SYS:said.txt", MODE_NEWFILE);
    SystemTags(command, SYS_Asynch, TRUE, SYS_Input, nothing_in, SYS_Output, out, NP_StackSize, 4096, TAG_DONE);
    struct Window *window = wait_for_window(true);
    for (int i = 0; window && i < 250 && IntuitionBase->ActiveWindow != window; i++)
        Delay(1);
    wait_until_resting();
}

// A keymap as many countries have: Alt is needed to type some symbols.
static void type_with_alt(int code, int letter)
{
    struct KeyMap *map = AskKeyMapDefault();
    static struct KeyMap changed;
    static ULONG letters[64];
    static UBYTE types[64];
    memcpy(letters, map->km_LoKeyMap, sizeof letters);
    memcpy(types, map->km_LoKeyMapTypes, sizeof types);
    changed = *map;
    changed.km_LoKeyMap = letters;
    changed.km_LoKeyMapTypes = types;
    // The four bytes are for Alt+Shift, Alt, Shift and the key alone.
    letters[code] = (letters[code] & 0xff00ffffUL) | (ULONG)letter << 16;
    SetKeyMapDefault(&changed);
}

static void start_by_icon(const char *program, const char *file)
{
    static struct WBStartup startup;
    static struct WBArg args[2];
    BPTR code = LoadSeg(program), folder = Lock("SYS:", SHARED_LOCK);
    struct MsgPort *reply = CreateMsgPort();
    struct Process *process = CreateNewProcTags(NP_Seglist, code, NP_FreeSeglist, FALSE, NP_Name, (ULONG)"amix", NP_StackSize, 4096, TAG_DONE);
    args[0] = (struct WBArg){folder, (BYTE *)"amix"};
    args[1] = (struct WBArg){folder, (BYTE *)file};
    startup.sm_Message.mn_ReplyPort = reply;
    startup.sm_Message.mn_Length = sizeof startup;
    startup.sm_Process = &process->pr_MsgPort;
    startup.sm_Segment = code;
    startup.sm_NumArgs = 2;
    startup.sm_ArgList = args;
    PutMsg(&process->pr_MsgPort, &startup.sm_Message);
    wait_for_window(true);
    Delay(25);
}

// Given back when this program ends: it is all in one list.
static struct Remember *used_up;

static void use_up_memory(ULONG left)
{
    for (ULONG size = 65536; size >= 1024; size /= 2)
        while (AvailMem(MEMF_ANY) > left + size && AllocRemember(&used_up, size, MEMF_ANY)) {
        }
}

static void run(const char *command, const char *rest)
{
    int a = 0, b = 0, c = 0, d = 0;
    char word[20] = "", path[200] = "";
    if (strcmp(command, "screen") == 0 && sscanf(rest, "%d %d %d", &a, &b, &c) == 3) {
        open_screen(a, b, c);
    } else if (strcmp(command, "start") == 0) {
        start_amix(rest);
    } else if (strcmp(command, "keys") == 0) {
        press_at_once(rest);
    } else if (strcmp(command, "time") == 0) {
        time_keys(atoi(rest), strchr(rest, ' ') + 1);
    } else if (strcmp(command, "press") == 0) {
        press_at_once(rest);
        return;
    } else if (strcmp(command, "busy") == 0) {
        time_while_busy(rest);
    } else if (strcmp(command, "wait") == 0) {
        Delay(atoi(rest));
        return;
    } else if (strcmp(command, "click") == 0 && sscanf(rest, "%d %d %19s", &a, &b, word) >= 2) {
        click(a, b, word[0] ? IEQUALIFIER_LALT : 0);
    } else if (strcmp(command, "drag") == 0 && sscanf(rest, "%d %d %d %d", &a, &b, &c, &d) == 4) {
        drag(a, b, c, d);
    } else if (strcmp(command, "wheel") == 0 && sscanf(rest, "%d %d %19s", &a, &b, word) == 3) {
        turn_wheel(a, b, strcmp(word, "up") == 0);
    } else if (strcmp(command, "close") == 0) {
        point_at(find_window()->LeftEdge + 6, find_window()->TopEdge + 4);
        button(true, 0);
        button(false, 0);
    } else if (strcmp(command, "size") == 0 && sscanf(rest, "%d %d", &a, &b) == 2) {
        ChangeWindowBox(find_window(), 0, find_window()->TopEdge, a, b);
        Delay(10);
    } else if (strcmp(command, "show") == 0 || strcmp(command, "colors") == 0) {
        read_screen(command[0] == 'c');
        return;
    } else if (strcmp(command, "picture") == 0) {
        take_picture(rest);
    } else if (strcmp(command, "copy") == 0) {
        platform_clipboard_write(rest, strlen(rest));
    } else if (strcmp(command, "paste") == 0) {
        Buf text = {0};
        platform_clipboard_read(&text);
        printf("paste %s\n", buf_string(&text));
        buf_free(&text);
    } else if (strcmp(command, "state") == 0) {
        printf("state %s, %ld pens, %ld free\n", find_window() ? "open" : "closed", pens_in_use(), (long)AvailMem(MEMF_ANY));
    } else if (strcmp(command, "gone") == 0) {
        wait_for_window(false);
        Delay(25);
    } else if (strcmp(command, "altkey") == 0 && sscanf(rest, "%d %19s", &a, word) == 2) {
        type_with_alt(a, word[0]);
    } else if (strcmp(command, "icon") == 0 && sscanf(rest, "%19s %199s", word, path) == 2) {
        start_by_icon(word, path);
    } else if (strcmp(command, "fill") == 0) {
        use_up_memory(atol(rest));
    } else if (strcmp(command, "assign") == 0 && sscanf(rest, "%19s %199s", word, path) == 2) {
        AssignLock(word, Lock(path, SHARED_LOCK));
    } else {
        printf("what is \"%s %s\"?\n", command, rest);
    }
    Delay(1);
    wait_until_resting();
}

int main(int argc, char **argv)
{
    static char line[1000];
    FILE *commands = argc > 1 ? fopen(argv[1], "r") : NULL;
    if (!commands)
        return 20;
    KeymapBase = OpenLibrary("keymap.library", 37);
    struct MsgPort *port = CreateMsgPort();
    input = CreateIORequest(port, sizeof *input);
    OpenDevice("input.device", 0, (struct IORequest *)input, 0);
    while (fgets(line, sizeof line, commands)) {
        line[strcspn(line, "\n")] = '\0';
        char *rest = strchr(line, ' ');
        if (rest)
            *rest++ = '\0';
        run(line, rest ? rest : "");
        fflush(stdout);
    }
    fclose(commands);
    FreeRemember(&used_up, TRUE);
    if (own_screen) {
        SetDefaultPubScreen(NULL);
        CloseScreen(own_screen);
    }
    CloseDevice((struct IORequest *)input);
    DeleteIORequest(input);
    DeleteMsgPort(port);
    CloseLibrary(KeymapBase);
    return 0;
}
