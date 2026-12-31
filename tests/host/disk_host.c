#include "../disk.h"

#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

const char disk_up[] = "/../";

void disk_empty_folder(const char *path)
{
    mkdir(path, 0777);
    DIR *dir = opendir(path);
    for (struct dirent *entry; (entry = readdir(dir));) {
        char name[400];
        snprintf(name, sizeof name, "%s/%s", path, entry->d_name);
        if (entry->d_name[0] != '.')
            remove(name);
    }
    closedir(dir);
}

const char *disk_helper(void)
{
    static char name[PATH_MAX];
    if (!name[0] && !realpath("build/host/helper", name))
        return "no-helper";
    return name;
}

int disk_count_files(const char *path)
{
    int count = 0;
    DIR *dir = opendir(path);
    for (struct dirent *entry; (entry = readdir(dir));)
        count += entry->d_name[0] != '.';
    closedir(dir);
    return count;
}

bool disk_link(const char *path, const char *link)
{
    char full[PATH_MAX];
    struct stat st;
    if (stat(path, &st) == 0 && S_ISDIR(st.st_mode))
        return realpath(path, full) && symlink(full, link) == 0;
    const char *slash = strrchr(path, '/');
    return symlink(slash ? slash + 1 : path, link) == 0;
}

static const mode_t modes[] = {0644, 0555, 0, 0751};

bool disk_protect(const char *path, Protection protection)
{
    return chmod(path, modes[protection]) == 0;
}

bool disk_is_unusual(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && (st.st_mode & 0777) == modes[UNUSUAL];
}

bool disk_dead_link(const char *link)
{
    return symlink("NoSuch:x", link) == 0;
}
