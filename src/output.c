#include "output.h"

#include <string.h>

#define TAB_WIDTH 8

Output output;

bool output_is_open(void)
{
    return output.count > 0;
}

void output_close(void)
{
    buf_free(&output.text);
    output = (Output){0};
}

void output_show(const char *text, long len)
{
    int column = 0;
    output_close();
    for (long i = 0; i < len; i++) {
        if (text[i] == '\t') {
            do
                buf_add_char(&output.text, ' ');
            while (++column % TAB_WIDTH);
        } else if (text[i] != '\r') {
            buf_add_char(&output.text, text[i]);
            column++;
        }
        bool ends_line = text[i] == '\n' || i == len - 1;
        if (!ends_line)
            continue;
        output.count++;
        int width = column - (text[i] == '\n');
        output.width = width > output.width ? width : output.width;
        column = 0;
    }
    if (output.text.failed)
        output_close();
}

void output_scroll(long lines)
{
    const char *text = output.text.data;
    for (; lines > 0 && output.first < output.count - 1; lines--) {
        output.at = (const char *)memchr(text + output.at, '\n', output.text.len - output.at) + 1 - text;
        output.first++;
    }
    for (; lines < 0 && output.first > 0; lines++) {
        output.at--;
        while (output.at > 0 && text[output.at - 1] != '\n')
            output.at--;
        output.first--;
    }
}
