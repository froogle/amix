// A command for the tests of shell commands, as a bare Amiga has few: what it
// does is its first word.
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef __amigaos__
#include <proto/dos.h>
#include <proto/exec.h>
static void sleep_a_little(void)
{
    Delay(5);
}
static int was_told_to_stop(void)
{
    return SetSignal(0, SIGBREAKF_CTRL_C) & SIGBREAKF_CTRL_C;
}
#else
static volatile sig_atomic_t is_told;
static void told(int number)
{
    (void)number;
    is_told = 1;
}
static void sleep_a_little(void)
{
    struct timespec left = {0, 100000000};
    while (nanosleep(&left, &left) != 0) { // a signal woke it
    }
}
static int was_told_to_stop(void)
{
    signal(SIGINT, told);
    return is_told;
}
#endif

static void copy_in_capitals(void)
{
    for (int c; (c = getchar()) != EOF;)
        putchar(c >= 'a' && c <= 'z' ? c - 32 : c);
}

int main(int argc, char **argv)
{
    const char *task = argc > 1 ? argv[1] : "";
    if (strcmp(task, "upper") == 0)
        copy_in_capitals();
    else if (strcmp(task, "say") == 0) // each word on a line
        for (int i = 2; i < argc; i++)
            printf("%s\n", argv[i]);
    else if (strcmp(task, "fail") == 0) {
        printf("line 3: a mistake\n");
        return 20;
    } else if (strcmp(task, "fail-on-two") == 0) {
        printf("fine\n");
        return getchar() == 't' ? 20 : 0;
    } else if (strcmp(task, "much") == 0) {
        for (int i = 0; i < 6000; i++)
            printf("a lot of text all at once, and then it is done\n");
    } else if (strcmp(task, "has-o") == 0) {
        for (int c; (c = getchar()) != EOF;)
            if (c == 'o')
                return 0;
        return 5;
    } else if (strcmp(task, "loop") == 0) {
        printf("waiting\n");
        while (!was_told_to_stop())
            sleep_a_little();
    } else if (strcmp(task, "flood") == 0) {
        while (!was_told_to_stop())
            for (int i = 0; i < 100; i++)
                printf("a lot of text to fill the disk with, and then some\n");
    } else if (strcmp(task, "stubborn") == 0) { // for some five seconds
        for (int i = 0; i < 50; i++) {
            was_told_to_stop();
            sleep_a_little();
        }
    }
    return 0;
}
