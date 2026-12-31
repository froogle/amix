// The clipboard, through clipboard.device. Text is in there as an IFF file:
// FORM <size> FTXT, then chunks, of which the CHRS ones hold the text.
#include "../platform.h"

#include <devices/clipboard.h>
#include <libraries/iffparse.h>
#include <proto/exec.h>
#include <string.h>

typedef struct {
    struct MsgPort *port;
    struct IOClipReq *io;
    bool open;
} Clipboard;

static void close_clipboard(Clipboard *clipboard)
{
    if (clipboard->open)
        CloseDevice((struct IORequest *)clipboard->io);
    DeleteIORequest(clipboard->io);
    DeleteMsgPort(clipboard->port);
}

static bool open_clipboard(Clipboard *clipboard)
{
    clipboard->port = CreateMsgPort();
    clipboard->io = CreateIORequest(clipboard->port, sizeof *clipboard->io);
    clipboard->open = clipboard->io && OpenDevice("clipboard.device", PRIMARY_CLIP, (struct IORequest *)clipboard->io, 0) == 0;
    if (!clipboard->open)
        close_clipboard(clipboard);
    return clipboard->open;
}

static bool transfer(Clipboard *clipboard, int command, void *data, long len)
{
    clipboard->io->io_Command = command;
    clipboard->io->io_Data = data;
    clipboard->io->io_Length = len;
    return DoIO((struct IORequest *)clipboard->io) == 0;
}

bool platform_clipboard_write(const char *text, long len)
{
    Clipboard clipboard;
    if (!open_clipboard(&clipboard))
        return false;
    long padded = len + (len & 1);
    ULONG header[] = {MAKE_ID('F', 'O', 'R', 'M'), 12 + padded, MAKE_ID('F', 'T', 'X', 'T'), MAKE_ID('C', 'H', 'R', 'S'), len};
    clipboard.io->io_Offset = 0;
    clipboard.io->io_ClipID = 0;
    bool ok = transfer(&clipboard, CMD_WRITE, header, sizeof header);
    if (ok && len > 0)
        ok = transfer(&clipboard, CMD_WRITE, (void *)text, len);
    if (ok && len & 1)
        ok = transfer(&clipboard, CMD_WRITE, "", 1);
    // This also ends a write that went wrong.
    ok = transfer(&clipboard, CMD_UPDATE, NULL, 0) && ok;
    close_clipboard(&clipboard);
    return ok;
}

static bool read_exactly(Clipboard *clipboard, void *to, long len)
{
    return transfer(clipboard, CMD_READ, to, len) && clipboard->io->io_Actual == (ULONG)len;
}

static bool read_text(Clipboard *clipboard, Buf *text)
{
    ULONG form[3], chunk[2];
    if (!read_exactly(clipboard, form, sizeof form) || form[0] != MAKE_ID('F', 'O', 'R', 'M') || form[2] != MAKE_ID('F', 'T', 'X', 'T'))
        return false;
    ULONG end = 8 + form[1];
    while (clipboard->io->io_Offset + sizeof chunk <= end && read_exactly(clipboard, chunk, sizeof chunk)) {
        ULONG start = clipboard->io->io_Offset, len = chunk[1];
        if (len > end - start)
            return false; // damaged
        if (chunk[0] == MAKE_ID('C', 'H', 'R', 'S') && len > 0) {
            if (!buf_reserve(text, len) || !read_exactly(clipboard, text->data + text->len, len))
                return false;
            text->len += len;
        }
        clipboard->io->io_Offset = start + len + (len & 1);
    }
    return true;
}

// Reading past the end tells the device that we are done.
static void finish_reading(Clipboard *clipboard)
{
    char left_over[64];
    clipboard->io->io_Offset = 0x7fffff00;
    while (transfer(clipboard, CMD_READ, left_over, sizeof left_over) && clipboard->io->io_Actual > 0) {
    }
}

bool platform_clipboard_read(Buf *text)
{
    Clipboard clipboard;
    if (!open_clipboard(&clipboard))
        return false;
    clipboard.io->io_Offset = 0;
    clipboard.io->io_ClipID = 0;
    bool ok = read_text(&clipboard, text);
    finish_reading(&clipboard);
    close_clipboard(&clipboard);
    return ok;
}
