// colours <file>: the style of every byte, as one letter each, line by line.
// colours --names: what Helix calls each style, in the order of the letters.
// compare_colours.py checks them against the real Helix.
#include <limits.h>
#include <stdio.h>
#include <string.h>

#include "../typing.h"
#include "files.h"
#include "highlight.h"
#include "theme.h"

void no_tests(void)
{
}

int main(int argc, char **argv)
{
    if (argc != 2)
        return 2;
    if (strcmp(argv[1], "--names") == 0) {
        for (int i = 0; i < STYLE_COUNT; i++)
            puts(style_scopes[i]);
        return 0;
    }
    editor_init(40, 12);
    Document *doc = open_document(argv[1]);
    if (!doc)
        return 2;
    highlight_work(doc, LONG_MAX);
    for (long line = 0; line < text_line_count(&doc->text); line++) {
        const unsigned char *styles = highlight_line(doc, line);
        for (long i = text_line_start(&doc->text, line); i < text_line_end(&doc->text, line); i++)
            putchar('!' + (styles ? *styles++ : UI_TEXT));
        putchar('\n');
    }
    editor_free();
    return 0;
}
