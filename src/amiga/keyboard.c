#include "keyboard.h"

#include <ctype.h>
#include <devices/inputevent.h>
#include <proto/exec.h>
#include <proto/keymap.h>
#include <stdbool.h>
#include <string.h>

#include "../app.h"

#define SHIFT (IEQUALIFIER_LSHIFT | IEQUALIFIER_RSHIFT)
#define EITHER_ALT (IEQUALIFIER_LALT | IEQUALIFIER_RALT)
#define AMIGA_KEYS (IEQUALIFIER_LCOMMAND | IEQUALIFIER_RCOMMAND)
#define CSI 0x9b // begins what a function key sends

// An Amiga has no Home, End, or Page keys, so Shift and an arrow stand in for
// them. Newer keyboards and adapters do send codes for the real ones.
static const struct {
    UBYTE code;
    int key, shifted;
} named_keys[] = {
    {0x4c, KEY_UP, KEY_PAGE_UP},     {0x4d, KEY_DOWN, KEY_PAGE_DOWN}, {0x4e, KEY_RIGHT, KEY_END},
    {0x4f, KEY_LEFT, KEY_HOME},      {0x41, KEY_BACKSPACE, KEY_BACKSPACE}, {0x46, KEY_DELETE, KEY_DELETE},
    {0x45, KEY_ESC, KEY_ESC},        {0x44, KEY_ENTER, KEY_ENTER},    {0x43, KEY_ENTER, KEY_ENTER},
    {0x42, KEY_TAB, KEY_SHIFT | KEY_TAB}, {0x48, KEY_PAGE_UP, KEY_PAGE_UP}, {0x49, KEY_PAGE_DOWN, KEY_PAGE_DOWN},
    {0x70, KEY_HOME, KEY_HOME},      {0x71, KEY_END, KEY_END},
};

static int named_key(int code, UWORD qualifiers)
{
    for (unsigned i = 0; i < sizeof named_keys / sizeof *named_keys; i++) {
        if (named_keys[i].code != code)
            continue;
        int key = qualifiers & SHIFT ? named_keys[i].shifted : named_keys[i].key;
        return key | (qualifiers & EITHER_ALT ? KEY_ALT : 0) | (qualifiers & IEQUALIFIER_CONTROL ? KEY_CTRL : 0);
    }
    return 0;
}

// The last key was a command, so it isn't an accent for the next one.
static bool was_command;

// What the user's keymap gives for the key. An accent typed before it is
// taken into account when `message` has one.
static int characters(const struct IntuiMessage *message, UWORD qualifiers, unsigned char *text)
{
    struct InputEvent event;
    memset(&event, 0, sizeof event);
    event.ie_Class = IECLASS_RAWKEY;
    event.ie_Code = message->Code;
    event.ie_Qualifier = qualifiers;
    event.ie_EventAddress = was_command ? NULL : *(APTR *)message->IAddress;
    int count = MapRawKey(&event, (STRPTR)text, MAX_KEYS_AT_ONCE, NULL);
    return count > 0 && text[0] != CSI ? count : 0;
}

static bool is_ascii(int c)
{
    return c > ' ' && c < 127;
}

// Alt is Helix's Alt. But many keymaps need it to type [ ] { } | \ or @, and
// while typing text it gives the other letters the keymap has.
static bool alt_types_text(int without, int with)
{
    if (is_ascii(with) && with != without)
        return true;
    return !editor_takes_alt(without);
}

static int control_key(int c)
{
    return c == '[' ? KEY_ESC : KEY_CTRL | tolower(c);
}

// Shift, Control, Alt and the Amiga keys by themselves.
static bool is_qualifier(int code)
{
    return code >= 0x60 && code <= 0x67;
}

static int typed_keys(const struct IntuiMessage *message, UWORD qualifiers, int keys[MAX_KEYS_AT_ONCE])
{
    unsigned char plain[MAX_KEYS_AT_ONCE], text[MAX_KEYS_AT_ONCE];
    bool control = qualifiers & IEQUALIFIER_CONTROL, alt = qualifiers & EITHER_ALT;
    int plain_count = characters(message, qualifiers & ~(IEQUALIFIER_CONTROL | EITHER_ALT), plain);
    if (control) {
        keys[0] = plain_count ? control_key(plain[0]) | (alt ? KEY_ALT : 0) : 0;
        return plain_count ? 1 : 0;
    }
    int count = characters(message, qualifiers, text);
    if (alt && plain_count && !alt_types_text(plain[0], count == 1 ? text[0] : 0)) {
        keys[0] = KEY_ALT | plain[0];
        return 1;
    }
    for (int i = 0; i < count; i++)
        keys[i] = text[i];
    return count;
}

int keyboard_read(const struct IntuiMessage *message, int keys[MAX_KEYS_AT_ONCE])
{
    UWORD qualifiers = message->Qualifier;
    if (message->Code & IECODE_UP_PREFIX || is_qualifier(message->Code) || qualifiers & AMIGA_KEYS)
        return 0;
    keys[0] = named_key(message->Code, qualifiers);
    int count = keys[0] ? 1 : typed_keys(message, qualifiers, keys);
    was_command = count == 1 && keys[0] & KEY_ALT;
    return count;
}
