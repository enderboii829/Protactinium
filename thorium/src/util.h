// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_UTIL_H
#define TH_UTIL_H

/* 1 if s is a plain name: not empty, no '/', not "." and not "..". Otherwise 0. */
int th_plain_name(const char *s);

/* 1 if s is a safe relative path: not empty, not absolute (no leading '/'), and
 * no component equal to "..". Otherwise 0. */
int th_safe_relpath(const char *s);

/* Where recipes are read from: $TH_RECIPE_DIR, or "repo/recipes" if unset. */
const char *th_recipe_dir(void);

#endif
