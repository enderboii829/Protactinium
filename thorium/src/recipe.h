// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_RECIPE_H
#define TH_RECIPE_H

#define TH_LONG 512

typedef struct {
    char name[64];
    char version[64];
    char type[32];
    char source[TH_LONG];
    char sha256[65];
    char deps[TH_LONG];
    char configure[TH_LONG];
    char meson_options[TH_LONG];
    char make_args[TH_LONG];
    char install_path[TH_LONG];
} recipe;


int recipe_load(const char *path, recipe *r);

#endif
