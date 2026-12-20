// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_INSTALL_H
#define TH_INSTALL_H

/* The directory packages are installed into: $TH_ROOT, or "root" if unset. */
const char *th_root(void);

/* Install a staged package into root. Expects the root-specific
 * var/lib/thorium/db/<name>.files.new record (written by th_enter). Refuses on
 * file conflicts, keeps the previous record on copy failure, and removes files
 * made obsolete by a successful reinstall. Returns 0 on success. */
int th_install(const char *name, const char *stagedir, const char *root);

/* Delete every file recorded for the package, prune empty directories, and
 * delete its record. Refuses if an installed package depends on it, unless
 * force is set. Returns 0 on success. */
int th_remove(const char *name, const char *root, int force);

#endif
