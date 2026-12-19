// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdlib.h>
#include <string.h>
#include "util.h"

int th_plain_name(const char *s)
{
    if (s[0] == '\0')
        return 0;
    if (strchr(s, '/') != NULL)
        return 0;
    if (strcmp(s, ".") == 0)
        return 0;
    if (strcmp(s, "..") == 0)
        return 0;
    return 1;
}

int th_safe_relpath(const char *s)
{
    if (s[0] == '\0' || s[0] == '/')
        return 0;

    const char *p = s;
    for (;;) {
        size_t len = strcspn(p, "/");
        if (len == 2 && strncmp(p, "..", 2) == 0)
            return 0;
        if (p[len] == '\0')
            break;
        p += len + 1;
    }
    return 1;
}

const char *th_recipe_dir(void)
{
    const char *d = getenv("TH_RECIPE_DIR");
    return (d && d[0]) ? d : "repo/recipes";
}
