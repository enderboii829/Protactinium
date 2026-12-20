// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_UTIL_H
#define TH_UTIL_H

#include <stddef.h>

/* 1 if s is a plain name: not empty, no '/', not "." and not "..". Otherwise 0. */
int th_plain_name(const char *s);

/* 1 if s is a safe relative path: not empty, not absolute (no leading '/'), and
 * no component equal to "..". Otherwise 0. */
int th_safe_relpath(const char *s);

/* Where recipes are read from: $TH_RECIPE_DIR, or "repo/recipes" if unset. */
const char *th_recipe_dir(void);

/* Database directory scoped to one install root: <root>/var/lib/thorium/db. */
int th_db_dir(char *out, size_t size, const char *root);

#endif
