#include "registers.h"

#include <string.h>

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

bool register_set(int name, Values *values)
{
    bool complete = !values->text.failed && !values->ends.failed;
    if (!complete || name == NO_REGISTER) {
        values_free(values);
        return complete;
    }
    values_free(&registers[name & 255]);
    registers[name & 255] = *values;
    memset(values, 0, sizeof *values);
    return true;
}

const Values *register_get(int name)
{
    return &registers[name & 255];
}

void registers_free(void)
{
    for (int i = 0; i < 256; i++)
        values_free(&registers[i]);
}
