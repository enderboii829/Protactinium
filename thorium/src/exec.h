// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_EXEC_H
#define TH_EXEC_H

/* Run a program and wait for it. argv[0] is looked up in PATH and argv must
 * end with NULL. Returns the program's exit status (0-255), or -1 if it could
 * not be run or was killed by a signal. */
int th_run(char *const argv[]);


/* Same, but the program runs with dir as its working directory
 * (dir may be NULL to stay in the current one). */
int th_run_in(const char *dir, char *const argv[]);

#endif