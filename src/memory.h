// Memory, and a growable run of bytes.
#ifndef MEMORY_H
#define MEMORY_H

#include <stdbool.h>
#include <stddef.h>

void *mem_get(size_t size);
void *mem_resize(void *old, size_t size);
void mem_free(void *memory);

// Tests set this to N to make the Nth request from now fail. Zero: never.
extern long mem_fail_at;

// A growable run of bytes. When memory runs out it keeps what it had and
// sets `failed`, so a caller can add many pieces and check once at the end.
typedef struct {
    char *data;
    long len;
    long cap;
    bool failed;
} Buf;

bool buf_reserve(Buf *buf, long extra);
void buf_add(Buf *buf, const void *data, long len);
void buf_add_char(Buf *buf, char c);
void buf_add_string(Buf *buf, const char *string);
void buf_printf(Buf *buf, const char *format, ...) __attribute__((format(printf, 2, 3)));
void buf_clear(Buf *buf);
void buf_free(Buf *buf);
// The bytes as a C string. An empty or failed buffer gives "".
const char *buf_string(Buf *buf);

#endif
