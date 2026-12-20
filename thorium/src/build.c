// SPDX-License-Identifier: GPL-3.0-or-later
#include <dirent.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "build.h"
#include "exec.h"
#include "util.h"

/* Split s IN PLACE into words separated by spaces or tabs: each separator is
 * overwritten with '\0', and out[] receives a pointer to the start of each word.
 * At most max-1 words are stored and out[] always ends with NULL.
 * Returns the number of words. */
static int split_args(char *s, char **out, int max)
{
    int n = 0;

    while (*s != '\0') {
        while(*s == ' ' || *s == '\t'){
            s++;
        }
        if(*s =='\0'){
            break;
        }
        if (n >= max - 1)
            return -1;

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
    long N = sysconf(_SC_NPROCESSORS_ONLN);
    if(N < 1)
        N = 1;
    char jobs[32];
    snprintf(jobs, sizeof(jobs), "-j%ld", N);

    char destdir[PATH_MAX + 16];
    int len = snprintf(destdir, sizeof(destdir), "DESTDIR=%s", stagedir);
    if (len < 0 || (size_t)len >= sizeof(destdir)) {
        fprintf(stderr, "th: staging path is too long\n");
        return 1;
    }

    const char *type = r->type[0] ? r->type : "autotools";

    if (strcmp(type, "file") == 0) {
        if (!th_safe_relpath(r->install_path)) {
            fprintf(stderr, "th: invalid file install_path '%s'\n", r->install_path);
            return 1;
        }
        const char *filename = strrchr(r->source, '/');
        filename = filename ? filename + 1 : r->source;
        if (!th_plain_name(filename)) {
            fprintf(stderr, "th: invalid file source name '%s'\n", filename);
            return 1;
        }

        char dest[PATH_MAX];
        int dlen = snprintf(dest, sizeof(dest), "%s/%s", stagedir, r->install_path);
        if (dlen < 0 || (size_t)dlen >= sizeof(dest)) {
            fprintf(stderr, "th: file install path is too long\n");
            return 1;
        }
        char *install_argv[] = {"install", "-D", "-m", "0644", (char *)filename, dest, NULL};
        printf("%s-%s: staging verified file at %s\n", r->name, r->version, r->install_path);
        if (th_run_in(srcdir, install_argv) != 0) {
            fprintf(stderr, "th: installing verified file failed\n");
            return 1;
        }
        return 0;
    }

    if (strcmp(type, "autotools") == 0) {
        char cfg[TH_LONG];
        snprintf(cfg, sizeof(cfg), "%s", r->configure);
        char *configure_argv[65];
        configure_argv[0] = "./configure";
        if (split_args(cfg, configure_argv + 1, 64) < 0) {
            fprintf(stderr, "th: too many configure arguments\n");
            return 1;
        }

        printf("%s-%s: configuring\n", r->name, r->version);
        if (th_run_in(srcdir, configure_argv) != 0) {
            fprintf(stderr, "th: configure failed\n");
            return 1;
        }

        printf("%s-%s: compiling\n", r->name, r->version);
        char *make_argv[] = {"make", jobs, NULL};
        if (th_run_in(srcdir, make_argv) != 0) {
            fprintf(stderr, "th: make failed\n");
            return 1;
        }

        printf("%s-%s: installing\n", r->name, r->version);
        char *install_argv[] = {"make", destdir, "install", NULL};
        if (th_run_in(srcdir, install_argv) != 0) {
            fprintf(stderr, "th: make install failed\n");
            return 1;
        }
        return 0;
    }

    if (strcmp(type, "meson") == 0) {
        char options[TH_LONG];
        snprintf(options, sizeof(options), "%s", r->meson_options);
        char *extra[64];
        int extra_count = split_args(options, extra, 64);
        if (extra_count < 0) {
            fprintf(stderr, "th: too many Meson options\n");
            return 1;
        }

        char *rm_argv[] = {"rm", "-rf", ".thorium-meson-build", NULL};
        if (th_run_in(srcdir, rm_argv) != 0) {
            fprintf(stderr, "th: could not remove the previous Meson build directory\n");
            return 1;
        }

        char *setup_argv[68];
        int n = 0;
        setup_argv[n++] = "meson";
        setup_argv[n++] = "setup";
        setup_argv[n++] = ".thorium-meson-build";
        for (int i = 0; i < extra_count; i++)
            setup_argv[n++] = extra[i];
        setup_argv[n++] = "--prefix=/usr";
        setup_argv[n] = NULL;

        printf("%s-%s: configuring with Meson\n", r->name, r->version);
        if (th_run_in(srcdir, setup_argv) != 0) {
            fprintf(stderr, "th: Meson setup failed\n");
            return 1;
        }

        char worker_count[32];
        snprintf(worker_count, sizeof(worker_count), "%ld", N);
        char *compile_argv[] = {"meson", "compile", "-C", ".thorium-meson-build",
                                "-j", worker_count, NULL};
        printf("%s-%s: compiling with Meson\n", r->name, r->version);
        if (th_run_in(srcdir, compile_argv) != 0) {
            fprintf(stderr, "th: Meson compile failed\n");
            return 1;
        }

        char *install_argv[] = {"meson", "install", "-C", ".thorium-meson-build",
                                "--destdir", (char *)stagedir, NULL};
        printf("%s-%s: installing with Meson\n", r->name, r->version);
        if (th_run_in(srcdir, install_argv) != 0) {
            fprintf(stderr, "th: Meson install failed\n");
            return 1;
        }
        return 0;
    }

    if (strcmp(type, "make") == 0) {
        char args[TH_LONG];
        snprintf(args, sizeof(args), "%s", r->make_args);
        char *extra[64];
        int extra_count = split_args(args, extra, 64);
        if (extra_count < 0) {
            fprintf(stderr, "th: too many Make arguments\n");
            return 1;
        }

        char *make_argv[68];
        int n = 0;
        make_argv[n++] = "make";
        make_argv[n++] = jobs;
        for (int i = 0; i < extra_count; i++)
            make_argv[n++] = extra[i];
        make_argv[n++] = "prefix=/usr";
        make_argv[n] = NULL;
        printf("%s-%s: compiling with Make\n", r->name, r->version);
        if (th_run_in(srcdir, make_argv) != 0) {
            fprintf(stderr, "th: make failed\n");
            return 1;
        }

        char *install_argv[69];
        n = 0;
        install_argv[n++] = "make";
        install_argv[n++] = destdir;
        for (int i = 0; i < extra_count; i++)
            install_argv[n++] = extra[i];
        install_argv[n++] = "prefix=/usr";
        install_argv[n++] = "install";
        install_argv[n] = NULL;
        printf("%s-%s: installing with Make\n", r->name, r->version);
        if (th_run_in(srcdir, install_argv) != 0) {
            fprintf(stderr, "th: make install failed\n");
            return 1;
        }
        return 0;
    }

    if (strcmp(type, "wheel") == 0) {
        char *pip_argv[] = {"python3", "-m", "pip", "install", "--no-deps",
                            "--no-build-isolation", "--no-compile", "--root",
                            (char *)stagedir, "--prefix=/usr", ".", NULL};
        printf("%s-%s: building and installing Python wheel\n", r->name, r->version);
        if (th_run_in(srcdir, pip_argv) != 0) {
            fprintf(stderr, "th: Python wheel build/install failed (python3 and pip are required)\n");
            return 1;
        }
        return 0;
    }

    fprintf(stderr, "th: unsupported build type '%s'\n", type);
    return 1;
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
