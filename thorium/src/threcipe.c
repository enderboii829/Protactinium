// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include "recipe.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        fputs("usage: threcipe <recipe-file>\n", stderr);
        return 2;
    }

    recipe r;
    if (recipe_load(argv[1], &r) != 0)
        return 1;

    printf("name:      %s\n", r.name);
    printf("version:   %s\n", r.version);
    printf("source:    %s\n", r.source);
    printf("sha256:    %s\n", r.sha256);
    printf("deps:      [%s]\n", r.deps);
    printf("configure: [%s]\n", r.configure);
    return 0;
}