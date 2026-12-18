// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_BUILD_H
#define TH_BUILD_H

#include <stdio.h>
#include "recipe.h"

int th_build(const recipe *r, const char *srcdir, const char *stagedir);

int th_list_files(const char *stagedir, FILE *out);

#endif