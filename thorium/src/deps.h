// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_DEPS_H
#define TH_DEPS_H

/* Install a package and, first, whatever it depends on. With dry_run set, only
 * print the plan. Returns 0 on success. */
int th_enter_with_deps(const char *name, int dry_run);

#endif