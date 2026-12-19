// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_UPDATE_H
#define TH_UPDATE_H

/* Download the recipe repository and replace the local copy (repo/).
 * Returns 0 on success; on any failure the old copy is left untouched. */
int th_update(void);

#endif
