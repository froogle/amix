// Themes from files, in the format of Helix's.
#ifndef THEME_FILES_H
#define THEME_FILES_H

#include "memory.h"

// Use the theme with this name: "default", a file in the folder themes beside
// the settings, or one that amix has in itself. False when there is none or it
// can't be read, and then the theme stays as it was. `problem` may also say
// what is wrong with a theme that is used all the same.
bool theme_load(const char *name, Buf *problem);

// The themes that amix has in itself. NULL after the last.
const char *built_in_theme(int number);
// Where the others are. Ends so that a name can follow.
void themes_folder_name(Buf *name);

#endif
