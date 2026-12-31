// play <file> <keys>: open the file, press the keys, print the text with the
// selections marked. compare_helix.py checks this against the real Helix.
#include <stdio.h>
#include <string.h>

#include "../typing.h"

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
    press(argv[2]);
    fputs(marked_text(), stdout);
    close_editor();
    return 0;
}
