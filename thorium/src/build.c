// SPDX-License-Identifier: GPL-3.0-or-later
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "build.h"
#include "exec.h"

/* Split s IN PLACE into words separated by spaces or tabs: each separator is
 * overwritten with '\0', and out[] receives a pointer to the start of each word.
 * At most max-1 words are stored and out[] always ends with NULL.
 * Returns the number of words. */
static int split_args(char *s, char **out, int max)
{
    int n = 0;

    while(*s != '\0' && n < max -1){
        while(*s == ' ' || *s == '\t'){
            s++;
        }
        if(*s =='\0'){
            break;
        }

        out[n++] = s;

        while (*s != ' ' && *s != '\t' && *s != '\0') {
            s++;
        }
        if(*s == ' ' || *s =='\t') {
            *s = '\0';
            s++;
        }
    }
    out[n] = NULL;
    return n;
}

int th_build(const recipe *r, const char *srcdir, const char *stagedir)
{
    /* split_args writes into the string, so work on a copy of the recipe's line */
    char cfg[TH_LONG];
    snprintf(cfg, sizeof(cfg), "%s", r->configure);

    char *argv[64];
    argv[0] = "./configure";
    split_args(cfg, argv + 1, 63);

    printf("%s-%s: configuring\n", r->name, r->version);
    if (th_run_in(srcdir, argv) != 0) {
        fprintf(stderr, "th: configure failed\n");
        return 1;
    }

    long N = sysconf(_SC_NPROCESSORS_ONLN);
    if(N < 1)
        N = 1;
    char jobs[32];
    snprintf(jobs, sizeof(jobs), "-j%ld", N);

    printf("%s-%s: xompiling\n", r->name, r->version);
    char *make_argv[] = { "make", jobs, NULL };
    if(th_run_in(srcdir, make_argv) != 0) {
        fprintf(stderr, "th: make failed\n");
        return 1;
    }

    char destdir[PATH_MAX + 16];
    int len = snprintf(destdir, sizeof(destdir), "DESTDIR=%s", stagedir);
    if (len < 0 || (size_t)len >= sizeof(destdir)) {
        fprintf(stderr, "th: make install failed\n");
        return 1;
    }

    printf("%s-%s: installing\n", r->name, r->version);
    char *install_argv[] = { "make", destdir, "install", NULL };
    if (th_run_in(srcdir, install_argv) != 0) {
        fprintf(stderr, "th: make install failed\n");
        return 1;
    }

    return 0;
}

/* Recursive helper: list everything under root/rel. rel is "" for the top. */
/* Recursive helper: list everything under root/rel. rel is "" for the top. */
static int walk(const char *root, const char *rel, FILE *out) {
    char dirpath[PATH_MAX];
    int dn = snprintf(dirpath, sizeof(dirpath), "%s/%s", root, rel);
    if (dn < 0 || (size_t)dn >= sizeof(dirpath)) {
        fprintf(stderr, "th: path too long\n");
        return 1;
    }

    DIR *d = opendir(dirpath);
    if (!d) {
        perror(dirpath);
        return 1;
    }

    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;

        char relpath[PATH_MAX], full[PATH_MAX];
        int n;
        if (rel[0])
            n = snprintf(relpath, sizeof(relpath), "%s/%s", rel, e->d_name);
        else
            n = snprintf(relpath, sizeof(relpath), "%s", e->d_name);
        if (n < 0 || (size_t)n >= sizeof(relpath)) {
            fprintf(stderr, "th: path too long\n");
            closedir(d);
            return 1;
        }

        n = snprintf(full, sizeof(full), "%s/%s", root, relpath);
        if (n < 0 || (size_t)n >= sizeof(full)) {
            fprintf(stderr, "th: path too long\n");
            closedir(d);
            return 1;
        }

        /* TODO 4: look at what this entry is.
         *   struct stat st;
         *   - call lstat(full, &st); if it fails: perror(full), closedir(d), return 1
         *   - if S_ISDIR(st.st_mode): recurse with walk(root, relpath, out); if that
         *     returns nonzero, closedir(d) and return 1
         *   - otherwise (a file or a symlink): fprintf(out, "%s\n", relpath)
         * Use lstat, not stat: stat follows symlinks, and a symlink pointing at a
         * directory must be listed as one entry, not walked into. */
	struct stat st;
	if (lstat(full, &st) == -1) {
		perror(full);
		closedir(d);
		return 1;
	}
	if (S_ISDIR(st.st_mode)) {
		if(walk(root, relpath, out) != 0) {
			closedir(d);
			return 1;
		} 
	} else {
            fprintf(out, "%s\n", relpath);
        }

    }

    closedir(d);
    return 0;
}

int th_list_files(const char *stagedir, FILE *out)
{
    return walk(stagedir, "", out);
}
