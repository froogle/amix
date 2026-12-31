#include "harness.h"

#include <stdio.h>
#include <string.h>

static int failures, checks;

void check_that(bool ok, const char *what, const char *file, int line)
{
    checks++;
    if (ok)
        return;
    failures++;
    printf("%s:%d: failed: %s\n", file, line, what);
}

void check_same(const char *got, const char *want, const char *file, int line)
{
    checks++;
    if (strcmp(got, want) == 0)
        return;
    failures++;
    printf("%s:%d: failed\n  want: %s\n  got:  %s\n", file, line, want, got);
}

long pick(long below)
{
    static unsigned long seed = 20261231;
    seed = (seed * 1103515245u + 12345u) & 0x7fffffffu;
    return below > 0 ? (long)((seed >> 8) % (unsigned long)below) : 0;
}

int main(int argc, char **argv)
{
    (void)argc;
    tests();
    printf("%s: %d checks, %d failed\n", argv[0], checks, failures);
    return failures ? 1 : 0;
}
