// SPDX-License-Identifier: GPL-3.0-or-later
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "exec.h"
#include "fetch.h"
#include "recipe.h"
#include "update.h"
#include "util.h"

#define TH_DEFAULT_REPO "https://github.com/enderboii829/Americium/archive/refs/heads/main.tar.gz"
#define TH_REPO_DIR     "repo"
#define TH_CACHE_DIR    "cache"

/* Remove a path recursively. The paths passed here are fixed local names. */
static void rm_rf(const char *path)
{
    char *argv[] = {"rm", "-rf", (char *)path, NULL};
    (void)th_run(argv);
}

/* Load every *.recipe in dir. Returns how many there are, or -1 if any is unusable. */
static int check_recipes(const char *dir)
{
    DIR *d = opendir(dir);
    if (!d) {
        perror(dir);
        return -1;
    }

    int count = 0;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t n = strlen(e->d_name);
        if (n < 7 || strcmp(e->d_name + n - 7, ".recipe") != 0)
            continue;

        char stem[256];
        size_t stem_len = n - 7;
        if (stem_len >= sizeof(stem)) {
            fprintf(stderr, "th: bad recipe file name: %s\n", e->d_name);
            closedir(d);
            return -1;
        }
        memcpy(stem, e->d_name, stem_len);
        stem[stem_len] = '\0';
        if (!th_plain_name(stem)) {
            fprintf(stderr, "th: bad recipe file name: %s\n", e->d_name);
            closedir(d);
            return -1;
        }

        char path[1024];
        int path_len = snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        if (path_len < 0 || (size_t)path_len >= sizeof(path)) {
            fprintf(stderr, "th: recipe path is too long\n");
            closedir(d);
            return -1;
        }

        struct stat file_st;
        if (lstat(path, &file_st) != 0 || !S_ISREG(file_st.st_mode)) {
            fprintf(stderr, "th: %s: recipe is not a regular file\n", path);
            closedir(d);
            return -1;
        }

        recipe r;
        if (recipe_load(path, &r) != 0) {
            closedir(d);
            return -1;
        }
        if (strcmp(r.name, stem) != 0) {
            fprintf(stderr, "th: %s: recipe name does not match file name\n", path);
            closedir(d);
            return -1;
        }
        count++;
    }

    if (closedir(d) != 0) {
        perror(dir);
        return -1;
    }
    return count;
}

int th_update(void)
{
    const char *url = getenv("TH_REPO_URL");
    if (!url || !url[0])
        url = TH_DEFAULT_REPO;
    if (strncmp(url, "https://", 8) != 0) {
        fprintf(stderr, "th: refusing to update over a connection that is not https: %s\n", url);
        return 1;
    }

    if (mkdir(TH_CACHE_DIR, 0755) != 0 && errno != EEXIST) {
        perror(TH_CACHE_DIR);
        return 1;
    }

    const char *tarball = TH_CACHE_DIR "/repo.tar.gz";
    const char *newdir = TH_REPO_DIR ".new";
    const char *olddir = TH_REPO_DIR ".old";

    printf("updating recipes from %s\n", url);
    fflush(stdout);
    if (th_fetch(url, tarball) != 0)
        return 1;

    rm_rf(newdir);
    rm_rf(olddir);
    if (mkdir(newdir, 0755) != 0) {
        perror(newdir);
        return 1;
    }

    char *tar_argv[] = {"tar", "-xzf", (char *)tarball, "-C", (char *)newdir,
                        "--strip-components=1", NULL};
    if (th_run(tar_argv) != 0) {
        fprintf(stderr, "th: unpacking the repository failed\n");
        rm_rf(newdir);
        return 1;
    }

    char recipes[1024];
    int recipes_len = snprintf(recipes, sizeof(recipes), "%s/recipes", newdir);
    if (recipes_len < 0 || (size_t)recipes_len >= sizeof(recipes)) {
        fprintf(stderr, "th: recipes path is too long\n");
        rm_rf(newdir);
        return 1;
    }
    int count = check_recipes(recipes);
    if (count <= 0) {
        if (count == 0)
            fprintf(stderr, "th: the repository contains no recipes\n");
        fprintf(stderr, "th: update rejected, the old recipes were kept\n");
        rm_rf(newdir);
        return 1;
    }

    struct stat st;
    int have_old = stat(TH_REPO_DIR, &st) == 0;
    if (!have_old && errno != ENOENT) {
        perror(TH_REPO_DIR);
        rm_rf(newdir);
        return 1;
    }
    if (have_old && rename(TH_REPO_DIR, olddir) != 0) {
        perror(TH_REPO_DIR);
        rm_rf(newdir);
        return 1;
    }
    if (rename(newdir, TH_REPO_DIR) != 0) {
        perror(newdir);
        if (have_old)
            (void)rename(olddir, TH_REPO_DIR);
        rm_rf(newdir);
        return 1;
    }
    rm_rf(olddir);

    printf("updated: %d recipes in %s/recipes\n", count, TH_REPO_DIR);
    return 0;
}
