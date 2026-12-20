// SPDX-License-Identifier: GPL-3.0-or-later
#undef _POSIX_C_SOURCE
#define _XOPEN_SOURCE 700

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <limits.h>
#include <stdlib.h>
#include "enter.h"
#include "exec.h"
#include "fetch.h"
#include "recipe.h"
#include "sha256.h"
#include "build.h"
#include "install.h"
#include "util.h"

#define TH_CACHE_DIR  "cache"
#define TH_BUILD_DIR  "build"
#define TH_STAGE_DIR  "stage"

/* Create a directory if it does not exist yet. Returns 0 on success. */
static int ensure_dir(const char *path)
{
    if (mkdir(path, 0755) != 0 && errno != EEXIST) {
        perror(path);
        return 1;
    }
    return 0;
}

static int ensure_dir_tree(const char *path)
{
    char copy[PATH_MAX];
    int len = snprintf(copy, sizeof(copy), "%s", path);
    if (len < 0 || (size_t)len >= sizeof(copy)) {
        fprintf(stderr, "th: directory path is too long\n");
        return 1;
    }

    for (char *p = copy + 1; *p; p++) {
        if (*p != '/')
            continue;
        *p = '\0';
        if (mkdir(copy, 0755) != 0 && errno != EEXIST) {
            perror(copy);
            return 1;
        }
        *p = '/';
    }
    if (mkdir(copy, 0755) != 0 && errno != EEXIST) {
        perror(copy);
        return 1;
    }
    return 0;
}

/* A package or file name must be a plain name: not empty, no '/', and not "."
 * or "..". Returns 1 if s is safe, 0 if not. */
static int plain_name(const char *s)
{
    
    if(s[0] == '\0'){
        return 0;
    } 
    if(strchr(s, '/') != NULL){
        return 0;
    }
    if(strcmp(s, ".") == 0){
        return 0;
    }
    if(strcmp(s, "..") == 0) {
        return 0;
    }

    return 1;
}

int th_enter(const char *name)
{
    if (!plain_name(name)) {
        fprintf(stderr, "th: '%s' is not a valid package name\n", name);
        return 1;
    }

    char path[1024];
    int path_len = snprintf(path, sizeof(path), "%s/%s.recipe", th_recipe_dir(), name);
    if (path_len < 0 || (size_t)path_len >= sizeof(path)) {
        fprintf(stderr, "th: recipe path is too long\n");
        return 1;
    }

    recipe r;
    if (recipe_load(path, &r) != 0) {
        return 1;
    }
    
    if (!plain_name(r.name) || !plain_name(r.version) ||
    strcmp(r.name, name) != 0) {
    fprintf(stderr, "th: %s: bad name or version\n", path);
    return 1;
    }

    /* the tarball is stored under the last part of the source URL */
    const char *file = strrchr(r.source, '/');
    file = file ? file + 1 : r.source;
    if (!plain_name(file)) {
        fprintf(stderr, "th: %s: cannot use '%s' as a file name\n", path, file);
        return 1;
    }

    if (ensure_dir(TH_CACHE_DIR) != 0 || ensure_dir(TH_BUILD_DIR) != 0)
        return 1;

    char tarball[1024];
    snprintf(tarball, sizeof(tarball), "%s/%s", TH_CACHE_DIR, file);

    char got[SHA256_DIGEST_SIZE * 2 + 1];
    if (sha256_file(tarball, got) == 0 && strcmp(got, r.sha256) == 0) {
        printf("%s-%s: source already in cache\n", r.name, r.version);
    } else {
        printf("%s-%s: downloading\n", r.name, r.version);
        
        if (th_fetch(r.source, tarball) != 0) {
            return 1;
        }
    
        if (sha256_file(tarball, got) != 0) {
            perror(tarball);
            remove(tarball);
            return 1;
        }
        
        if (strcmp(got, r.sha256) != 0) {
            fprintf(stderr,
                "th: checksum mismatch for %s\nwanted %s\ngot    %s\n",
                file, r.sha256, got);

            remove(tarball);
            return 1;
        }
    }
    printf("%s-%s: checksum ok\n", r.name, r.version);
    

    char srcdir[1024];
    int srcdir_len = snprintf(srcdir, sizeof(srcdir), "%s/%s-%s", TH_BUILD_DIR, r.name, r.version);
    if (srcdir_len < 0 || (size_t)srcdir_len >= sizeof(srcdir)) {
        fprintf(stderr, "th: source path is too long\n");
        return 1;
    }

    if (ensure_dir(TH_BUILD_DIR) != 0)
        return 1;

    if (strcmp(r.type, "file") == 0) {
        char *rm_argv[] = {"rm", "-rf", srcdir, NULL};
        if (th_run(rm_argv) != 0 || ensure_dir(srcdir) != 0) {
            fprintf(stderr, "th: could not prepare file source directory\n");
            return 1;
        }
        char raw_source[PATH_MAX];
        int raw_len = snprintf(raw_source, sizeof(raw_source), "%s/%s", srcdir, file);
        if (raw_len < 0 || (size_t)raw_len >= sizeof(raw_source)) {
            fprintf(stderr, "th: source path is too long\n");
            return 1;
        }
        char *copy_argv[] = {"cp", "-f", tarball, raw_source, NULL};
        if (th_run(copy_argv) != 0) {
            fprintf(stderr, "th: copying the verified source file failed\n");
            return 1;
        }
        printf("%s-%s: verified file source prepared in %s\n", r.name, r.version, srcdir);
    } else {
        if (ensure_dir(srcdir) != 0)
            return 1;
        char *argv[] = {
            "tar", "-xf", tarball, "-C", srcdir, "--strip-components=1", NULL
        };
        if (th_run(argv) != 0) {
            fprintf(stderr, "th: unpacking failed\n");
            return 1;
        }
        printf("%s-%s: unpacked to %s\n", r.name, r.version, srcdir);
    }

    /* staging folder: it must be an ABSOLUTE path, because make runs in a different folder */
    char stage_rel[1024], stage[PATH_MAX];
    snprintf(stage_rel, sizeof(stage_rel), "%s/%s-%s", TH_STAGE_DIR, r.name, r.version);
    if (ensure_dir(TH_STAGE_DIR) != 0)
        return 1;

    /* start from an empty staging folder, so files from an older run can't linger */
    char *rm_argv[] = {"rm", "-rf", stage_rel, NULL};
    if (th_run(rm_argv) != 0) {
        fprintf(stderr, "th: could not clean %s\n", stage_rel);
        return 1;
    }
    if (ensure_dir(stage_rel) != 0)
        return 1;
    if (realpath(stage_rel, stage) == NULL) {
        perror(stage_rel);
        return 1;
    }

    if (th_build(&r, srcdir, stage) != 0)
        return 1;

    /* record what was installed */
    char dbdir[PATH_MAX];
    if (th_db_dir(dbdir, sizeof(dbdir), th_root()) != 0 ||
        ensure_dir_tree(dbdir) != 0)
        return 1;
    char dbpath[1024];
    int dbpath_len = snprintf(dbpath, sizeof(dbpath), "%s/%s.files.new", dbdir, r.name);
    if (dbpath_len < 0 || (size_t)dbpath_len >= sizeof(dbpath)) {
        fprintf(stderr, "th: database path is too long\n");
        return 1;
    }

    /* TODO 6: write the database file.
     *   - FILE *db = fopen(dbpath, "w"); on failure perror(dbpath) and return 1
     *   - fprintf(db, "version=%s\n", r.version);
     *   - call th_list_files(stage, db)
     *   - fclose(db)
     *   If th_list_files fails OR fclose returns nonzero: print
     *   "th: could not record files" to stderr, remove(dbpath) so no half-written
     *   record remains, and return 1. */
    FILE *db = fopen(dbpath, "w");
    if (db == NULL) {
        perror(dbpath);
        return 1;
    }
    fprintf(db, "version=%s\n", r.version);
    fprintf(db, "deps=%s\n", r.deps);
    int list_rc = th_list_files(stage, db);
    int close_rc = fclose(db);
    if (list_rc != 0 || close_rc != 0) {
        fprintf(stderr, "th: could not record files\n");
        remove(dbpath);
        return 1;
    }



        printf("%s-%s: staged in %s\n", r.name, r.version, stage_rel);

    if (th_install(r.name, stage, th_root()) != 0)
        return 1;

    printf("%s-%s: installed into %s\n", r.name, r.version, th_root());
    return 0;
}
