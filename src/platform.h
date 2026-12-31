// What the editor needs from the machine it runs on. The Amiga's is in
// src/amiga, and the one the tests use on Linux is in tests/host.
//
// Where a call can fail it says false, and platform_problem says why. Names
// come back as C strings: the byte after the last is zero.
#ifndef PLATFORM_H
#define PLATFORM_H

#include "memory.h"

// A few words for the user, about the last call that failed.
const char *platform_problem(void);

typedef struct {
    bool exists;
    bool is_folder;
    bool read_only;
    long size;
    long changed[3];  // when it was last written; only good for comparing
} FileInfo;

// A file that isn't there is not a failure.
bool platform_file_info(const char *path, FileInfo *info);
// The whole name of a file, links followed, whether or not it exists yet.
bool platform_full_name(const char *path, Buf *name);
// True when both names lead to one file, or would if it existed.
bool platform_same_file(const char *a, const char *b);
// The folder that short names start from.
bool platform_current_folder(Buf *name);
bool platform_change_folder(const char *path);
// Back to the one it was at the start, which must be done before the end.
void platform_restore_folder(void);
// While this is false, a disk that isn't there is a failure, and the user isn't
// asked to put it in. Set it back to true soon.
void platform_ask_for_disks(bool asks);

// What is in a folder, one at a time and in no order. NULL when it can't be
// read. "" is the current one. These never ask for a disk.
typedef struct PlatformFolder PlatformFolder;

PlatformFolder *platform_folder_open(const char *path);
// NULL when there is no more. The name is good until the next call.
const char *platform_folder_next(PlatformFolder *folder, bool *is_folder);
void platform_folder_close(PlatformFolder *folder);

// Another name in the same folder as path.
bool platform_name_beside(const char *path, const char *name, Buf *result);

// Where the user's settings are. Ends so that a name can follow.
const char *platform_settings_folder(void);

typedef struct PlatformFile PlatformFile;

PlatformFile *platform_open(const char *path);
PlatformFile *platform_create(const char *path);
// How many bytes came; 0 at the end, -1 when it failed.
long platform_read(PlatformFile *file, void *to, long len);
bool platform_write(PlatformFile *file, const void *from, long len);
bool platform_close(PlatformFile *file);

// Text that every program can paste. Say false when it can't be reached.
bool platform_clipboard_write(const char *text, long len);
bool platform_clipboard_read(Buf *text);

bool platform_rename(const char *from, const char *to);
bool platform_delete(const char *path);
// Give `to` the protection bits and comment of `from`.
bool platform_copy_details(const char *from, const char *to);

typedef struct {
    int status;  // what it ended with; 0 when all went well
    bool failed; // by the customs of this machine
    Buf output;  // for the caller to free, whatever is returned
} RunResult;

// Run a command line with the machine's shell, which reads `input`. Esc stops
// it. False when it was stopped or couldn't start.
bool platform_run(const char *command, const char *input, long len, RunResult *result);
// One that couldn't be stopped goes on by itself. Wait for that, before the end.
void platform_wait_for_commands(void);

// Whether Esc was pressed and is waiting to be read. Long work stops then.
bool platform_escape_is_waiting(void);
// It did its work: nobody will read it.
void platform_drop_escape(void);

#endif
