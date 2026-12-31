#include "registers.h"

#include <string.h>

#include "platform.h"

static Values registers[256];

void values_add(Values *values, const char *text, long len)
{
    buf_add(&values->text, text, len);
    buf_add(&values->ends, &values->text.len, sizeof(long));
}

long values_count(const Values *values)
{
    return values->ends.len / (long)sizeof(long);
}

const char *values_get(const Values *values, long index, long *len)
{
    const long *ends = (const long *)values->ends.data;
    long start = index > 0 ? ends[index - 1] : 0;
    *len = ends[index] - start;
    return *len ? values->text.data + start : "";
}

void values_free(Values *values)
{
    buf_free(&values->text);
    buf_free(&values->ends);
}

static void keep(Values *in, Values *values)
{
    values_free(in);
    *in = *values;
    memset(values, 0, sizeof *values);
}

// ---- The clipboard

static bool is_clipboard(int name)
{
    return name == CLIPBOARD_REGISTER || name == PRIMARY_CLIPBOARD_REGISTER;
}

// The values with a line break between them, as other programs see them.
static Buf joined(const Values *values)
{
    Buf all = {0};
    for (long i = 0; i < values_count(values); i++) {
        long len;
        const char *text = values_get(values, i, &len);
        if (i > 0)
            buf_add_char(&all, '\n');
        buf_add(&all, text, len);
    }
    return all;
}

// What we copied ourselves is still here, one value per selection. It is
// only replaced when another program has put something else there since.
static void take_from_clipboard(Values *ours)
{
    Buf theirs = {0};
    if (platform_clipboard_read(&theirs)) {
        Buf all = joined(ours);
        bool same = all.len == theirs.len && (all.len == 0 || memcmp(all.data, theirs.data, all.len) == 0);
        if (!same && !all.failed) {
            Values fresh = {0};
            values_add(&fresh, theirs.data, theirs.len);
            keep(ours, &fresh);
        }
        buf_free(&all);
    }
    buf_free(&theirs);
}

// ---- Reading and writing

bool register_set(int name, Values *values)
{
    bool complete = !values->text.failed && !values->ends.failed;
    if (!complete || name == NO_REGISTER) {
        values_free(values);
        return complete;
    }
    if (is_clipboard(name)) {
        Buf all = joined(values);
        if (!all.failed)
            platform_clipboard_write(all.data, all.len);
        buf_free(&all);
    }
    keep(&registers[name & 255], values);
    return true;
}

const Values *register_get(int name)
{
    Values *values = &registers[name & 255];
    if (is_clipboard(name))
        take_from_clipboard(values);
    return values;
}

void registers_free(void)
{
    for (int i = 0; i < 256; i++)
        values_free(&registers[i]);
}
