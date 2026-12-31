// A tiny test harness. Each test file defines `tests`, which calls its cases.
#ifndef HARNESS_H
#define HARNESS_H

#include <stdbool.h>

#define check(condition) check_that((condition), #condition, __FILE__, __LINE__)
#define check_text(got, want) check_same((got), (want), __FILE__, __LINE__)

void check_that(bool ok, const char *what, const char *file, int line);
void check_same(const char *got, const char *want, const char *file, int line);
// The same sequence on every machine.
long pick(long below);

void tests(void);

#endif
