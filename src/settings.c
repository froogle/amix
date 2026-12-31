// The user's config.toml.
#include <string.h>

#include "app.h"
#include "editor.h"
#include "files.h"
#include "platform.h"
#include "theme_files.h"
#include "toml.h"

static void use_value(void *user, const char *path, const char *value, int line)
{
    Buf *problem = user;
    (void)line;
    if (value && strcmp(path, "theme") == 0)
        theme_load(value, problem);
}

void settings_load(void)
{
    Buf path = {0}, text = {0}, problem = {0}, mistake = {0};
    FileInfo info;
    buf_printf(&path, "%sconfig.toml", platform_settings_folder());
    bool exists = platform_file_info(buf_string(&path), &info) && info.exists;
    if (exists && !read_small_file(buf_string(&path), &text, &mistake))
        buf_printf(&problem, "config.toml: %s", buf_string(&mistake));
    else if (exists && !toml_read(text.data, text.len, use_value, &problem, &mistake))
        buf_printf(&problem, "%sconfig.toml, %s", problem.len ? "; " : "", buf_string(&mistake));
    if (problem.len)
        show_error("%s", buf_string(&problem));
    buf_free(&path);
    buf_free(&text);
    buf_free(&problem);
    buf_free(&mistake);
}
