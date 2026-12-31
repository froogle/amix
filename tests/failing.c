#include "failing.h"

const char *real_platform_problem(void);
long real_platform_read(PlatformFile *file, void *to, long len);
PlatformFile *real_platform_create(const char *path);
bool real_platform_write(PlatformFile *file, const void *from, long len);
bool real_platform_close(PlatformFile *file);
bool real_platform_rename(const char *from, const char *to);
bool real_platform_delete(const char *path);
bool real_platform_copy_details(const char *from, const char *to);
bool real_platform_clipboard_write(const char *text, long len);
bool real_platform_clipboard_read(Buf *text);

long platform_fail_at;
long platform_fail_count = 1;
bool platform_read_fails;
bool platform_clipboard_fails;
bool platform_escape_waits;
long platform_escape_after;
const char *platform_settings_are_in = "build/files/";
static bool last_was_made_to_fail;

// Counts one step of saving, and says whether it is the one to fail.
static bool made_to_fail(void)
{
    last_was_made_to_fail = false;
    if (platform_fail_at <= 0)
        return false;
    if (platform_fail_at > 1) {
        platform_fail_at--;
        return false;
    }
    if (--platform_fail_count == 0) {
        platform_fail_at = 0;
        platform_fail_count = 1;
    }
    last_was_made_to_fail = true;
    return true;
}

const char *platform_problem(void)
{
    return last_was_made_to_fail ? "made to fail" : real_platform_problem();
}

bool platform_escape_is_waiting(void)
{
    if (platform_escape_after > 0 && --platform_escape_after == 0)
        platform_escape_waits = true;
    return platform_escape_waits;
}

void platform_drop_escape(void)
{
    platform_escape_waits = false;
}

const char *platform_settings_folder(void)
{
    return platform_settings_are_in;
}

PlatformFile *platform_create(const char *path)
{
    return made_to_fail() ? NULL : real_platform_create(path);
}

long platform_read(PlatformFile *file, void *to, long len)
{
    last_was_made_to_fail = platform_read_fails;
    return platform_read_fails ? -1 : real_platform_read(file, to, len);
}

bool platform_write(PlatformFile *file, const void *from, long len)
{
    if (made_to_fail()) {
        real_platform_write(file, from, len / 2);
        return false;
    }
    return real_platform_write(file, from, len);
}

bool platform_close(PlatformFile *file)
{
    bool closed = real_platform_close(file);
    return !made_to_fail() && closed;
}

bool platform_rename(const char *from, const char *to)
{
    return !made_to_fail() && real_platform_rename(from, to);
}

bool platform_delete(const char *path)
{
    return !made_to_fail() && real_platform_delete(path);
}

bool platform_copy_details(const char *from, const char *to)
{
    return !made_to_fail() && real_platform_copy_details(from, to);
}

bool platform_clipboard_write(const char *text, long len)
{
    return !platform_clipboard_fails && real_platform_clipboard_write(text, len);
}

bool platform_clipboard_read(Buf *text)
{
    return !platform_clipboard_fails && real_platform_clipboard_read(text);
}
