// play <file> <keys>: open the file, press the keys, print the text.
// compare_helix.py checks it against the real Helix.
#include <stdio.h>

#include "../typing.h"
#include "files.h"
#include "splits.h"

void no_tests(void)
{
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    editor_init(40, 12);
    Document *doc = open_document(argv[1]);
    if (!doc || !show_document(doc))
        return 2;
    press(argv[2]);
    for (long pos = 0; pos < text_len(current_text()); pos++)
        putchar(text_at(current_text(), pos));
    editor_free();
    return 0;
}
