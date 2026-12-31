#include "registers.h"

#include <string.h>

#include "platform.h"

static Values registers[256];
static const char *problem;

const char *register_problem(void)
{
    return problem;
}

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

static bool is_complete(const Values *values)
{
    return !values->text.failed && !values->ends.failed;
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
    bool has_text = platform_clipboard_read(&theirs);
    Buf all = joined(ours);
    bool same = all.len == theirs.len && (all.len == 0 || memcmp(all.data, theirs.data, all.len) == 0);
    bool no_memory = theirs.failed || all.failed;
    if (has_text && !same && !no_memory) {
        Values fresh = {0};
        values_add(&fresh, theirs.data, theirs.len);
        no_memory = !is_complete(&fresh);
        if (no_memory)
            values_free(&fresh);
        else
            keep(ours, &fresh);
    }
    if (no_memory)
        problem = "Out of memory reading the clipboard";
    buf_free(&all);
    buf_free(&theirs);
}

// ---- Reading and writing

bool register_set(int name, Values *values)
{
    bool complete = is_complete(values);
    problem = complete ? NULL : "Out of memory";
    if (!complete || name == NO_REGISTER) {
        values_free(values);
        return complete;
    }
    if (is_clipboard(name)) {
        Buf all = joined(values);
        if (all.failed || !platform_clipboard_write(all.data, all.len))
            problem = "Copied for amix only: other programs can't see it";
        buf_free(&all);
    }
    keep(&registers[name & 255], values);
    return true;
}

#define MOST_PUSHED 50

bool register_push(int name, const char *text, long len)
{
    const Values *old = register_get(name);
    Values all = {0};
    values_add(&all, text, len);
    for (long i = 0; i < values_count(old) && i < MOST_PUSHED - 1; i++) {
        const char *value = values_get(old, i, &len);
        values_add(&all, value, len);
    }
    return register_set(name, &all);
}

const Values *register_get(int name)
{
    Values *values = &registers[name & 255];
    problem = NULL;
    if (is_clipboard(name))
        take_from_clipboard(values);
    return values;
}

void registers_free(void)
{
    for (int i = 0; i < 256; i++)
        values_free(&registers[i]);
}
