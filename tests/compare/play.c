// play <file> <keys>: open the file, press the keys, print the text.
// compare_helix.py checks it against the real Helix.
#include <stdio.h>
#include <string.h>

#include "../typing.h"

void no_tests(void)
{
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return 2;
    char text[20000];
    FILE *file = fopen(argv[1], "rb");
    if (!file)
        return 2;
    text[fread(text, 1, sizeof text - 1, file)] = '\0';
    fclose(file);
    open_marked(text);
    ed.view->doc->indent_with_tabs = true; // Helix's default for plain text
    press(argv[2]);
    for (long pos = 0; pos < text_len(current_text()); pos++)
        putchar(text_at(current_text(), pos));
    close_editor();
    return 0;
}
