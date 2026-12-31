// What the user can set, in config.toml or with :set, by Helix's names.
#ifndef SETTINGS_H
#define SETTINGS_H

#include "memory.h"

typedef enum { SETTING_BOOLEAN, SETTING_NUMBER, SETTING_CHOICE } SettingKind;

typedef struct {
    const char *name;
    SettingKind kind;
    void *value;                // a bool or an int
    const char *const *choices; // for the third kind, what 0, 1... are called
} Setting;

extern const Setting all_settings[];
extern const int setting_count;

void settings_use_defaults(void);
// NULL when there is none with this name.
const Setting *setting_named(const char *name);
// False, with nothing changed, when it can't be that.
bool setting_set(const Setting *setting, const char *value);
void setting_write(const Setting *setting, Buf *to);

// Where config.toml is.
void settings_file_name(Buf *name);

// Use the theme and remember its name. As theme_load.
bool use_theme(const char *name, Buf *problem);

#endif
