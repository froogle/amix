#include "memory.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

long mem_fail_at;

static bool should_fail(void)
{
    return mem_fail_at > 0 && --mem_fail_at == 0;
}

void *mem_get(size_t size)
{
    return should_fail() ? NULL : malloc(size ? size : 1);
}

void *mem_resize(void *old, size_t size)
{
    return should_fail() ? NULL : realloc(old, size ? size : 1);
}

void mem_free(void *memory)
{
    free(memory);
}

bool buf_reserve(Buf *buf, long extra)
{
    if (buf->len + extra <= buf->cap)
        return true;
    long cap = buf->len + extra + buf->cap / 2 + 16;
    char *data = mem_resize(buf->data, cap);
    if (!data) {
        buf->failed = true;
        return false;
    }
    buf->data = data;
    buf->cap = cap;
    return true;
}

void buf_add(Buf *buf, const void *data, long len)
{
    if (len <= 0 || buf->failed || !buf_reserve(buf, len))
        return;
    memcpy(buf->data + buf->len, data, len);
    buf->len += len;
}

void buf_add_char(Buf *buf, char c)
{
    buf_add(buf, &c, 1);
}

void buf_add_string(Buf *buf, const char *string)
{
    buf_add(buf, string, strlen(string));
}

void buf_printf(Buf *buf, const char *format, ...)
{
    char text[400];
    va_list args;
    va_start(args, format);
    int len = vsnprintf(text, sizeof text, format, args);
    va_end(args);
    if (len >= (int)sizeof text)
        len = sizeof text - 1;
    buf_add(buf, text, len);
}

void buf_clear(Buf *buf)
{
    buf->len = 0;
    buf->failed = false;
}

void buf_free(Buf *buf)
{
    mem_free(buf->data);
    memset(buf, 0, sizeof *buf);
}

const char *buf_string(Buf *buf)
{
    if (buf->failed || !buf_reserve(buf, 1))
        return "";
    buf->data[buf->len] = '\0';
    return buf->data;
}
