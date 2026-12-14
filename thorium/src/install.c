// SPDX-License-Identifier: GPL-3.0-or-later
#include <dirent.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "exec.h"
#include "install.h"
#include "util.h"

const char *th_root(void)
{
    const char *r = getenv("TH_ROOT");
    return (r && r[0]) ? r : "root";
}

/* remove a trailing newline / carriage return in place */
static void chomp(char *s)
{
    size_t n = strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r'))
        s[--n] = '\0';
}

/* out = a + "/" + b. Returns 0 on success, 1 if it did not fit. */
static int join_path(char *out, size_t size, const char *a, const char *b)
{
    int n = snprintf(out, size, "%s/%s", a, b);
    return (n < 0 || (size_t)n >= size) ? 1 : 0;
}

/* Is relpath listed in the record of some package other than self? If so, copy
 * that package's name into owner (size bytes) and return 1. Otherwise return 0. */
static int owned_by_other(const char *relpath, const char *self, char *owner, size_t size)
{
    DIR *d = opendir(TH_DB_DIR);
    if (!d)
        return 0;                           /* no database yet: nobody owns anything */

    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t n = strlen(e->d_name);
        if (n <= 6 || strcmp(e->d_name + n - 6, ".files") != 0)
            continue;                       /* not a package record */

        char pkg[256];
        snprintf(pkg, sizeof(pkg), "%.*s", (int)(n - 6), e->d_name);
        if (strcmp(pkg, self) == 0)
            continue;                       /* our own earlier install does not count */

        char path[1024];
        snprintf(path, sizeof(path), "%s/%s", TH_DB_DIR, e->d_name);

        FILE *rec = fopen(path, "r");
        if (!rec)
            continue;

        char line[PATH_MAX + 2];
        int first = 1;
        while (fgets(line, sizeof(line), rec)) {
            chomp(line);
            if (first) {                    /* the "version=" line */
                first = 0;
                continue;
            }
            if (strcmp(line, relpath) == 0) {
                snprintf(owner, size, "%s", pkg);
                fclose(rec);
                closedir(d);
                return 1;
            }
        }
        fclose(rec);
    }

    closedir(d);
    return 0;
}

int th_install(const char *name, const char *stagedir, const char *root)
{
    if (!th_plain_name(name)) {
        fprintf(stderr, "th: '%s' is not a valid package name\n", name);
        return 1;
    }

    char newdb[1024], db[1024];
    snprintf(newdb, sizeof(newdb), "%s/%s.files.new", TH_DB_DIR, name);
    snprintf(db, sizeof(db), "%s/%s.files", TH_DB_DIR, name);

    FILE *f = fopen(newdb, "r");
    if (!f) {
        perror(newdb);
        return 1;
    }

    char line[PATH_MAX + 2];
    int first = 1, bad = 0;
    while (fgets(line, sizeof(line), f)) {
        chomp(line);
        if (first) {                        /* the "version=" line */
            first = 0;
            continue;
        }
        if (!th_safe_relpath(line)) {
            fprintf(stderr, "th: unsafe path in %s: %s\n", newdb, line);
            bad++;
            continue;
        }
        char owner[256];
        if (owned_by_other(line, name, owner, sizeof(owner))) {
            fprintf(stderr, "th: /%s is already owned by %s\n", line, owner);
            bad++;
        }
    }
    fclose(f);

    if (bad) {
        fprintf(stderr, "th: %d problem(s), nothing installed\n", bad);
        remove(newdb);
        return 1;
    }

    if (mkdir(root, 0755) != 0 && errno != EEXIST) {
        perror(root);
        remove(newdb);
        return 1;
    }

    /* Record first: whatever the copy below manages to write is then always known
     * to th -r. The rename is atomic, so db is either the old record or the new one. */
    if (rename(newdb, db) != 0) {
        perror(db);
        remove(newdb);
        return 1;
    }

    char src[PATH_MAX];
    if (join_path(src, sizeof(src), stagedir, ".") != 0) {
        fprintf(stderr, "th: path too long\n");
        return 1;
    }

    char *cp_argv[] = {"cp", "-a", src, (char *)root, NULL};
    if (th_run(cp_argv) != 0) {
        fprintf(stderr, "th: copy failed (the record was kept, so th -r can clean up)\n");
        return 1;
    }
    return 0;
}

/* After deleting root/relpath, remove its parent directories while they are empty,
 * but never root itself. */
static void prune_parents(const char *root, const char *relpath)
{
    char dir[PATH_MAX];
    snprintf(dir, sizeof(dir), "%s", relpath);

    for (;;) {
    char *slash = strrchr(dir, '/');
    if (slash == NULL)
        break;
    *slash = '\0';
    char full[PATH_MAX];
    if (join_path(full, sizeof(full), root, dir) != 0)
        break;
    if (rmdir(full) != 0)
        break;
    }
}

int th_remove(const char *name, const char *root)
{
    if (!th_plain_name(name)) {
        fprintf(stderr, "th: '%s' is not a valid package name\n", name);
        return 1;
    }

    char db[1024];
    snprintf(db, sizeof(db), "%s/%s.files", TH_DB_DIR, name);

    FILE *f = fopen(db, "r");
    if (!f) {
        if (errno == ENOENT)
            fprintf(stderr, "th: %s is not installed\n", name);
        else
            perror(db);
        return 1;
    }

    char line[PATH_MAX + 2];
    int first = 1, failed = 0, removed = 0;
    while (fgets(line, sizeof(line), f)) {
        chomp(line);
        if (first) {                        /* the "version=" line */
            first = 0;
            continue;
        }
        if (!th_safe_relpath(line)) {
            fprintf(stderr, "th: refusing unsafe path: %s\n", line);
            failed++;
            continue;
        }

        char full[PATH_MAX];
        if (join_path(full, sizeof(full), root, line) != 0) {
            fprintf(stderr, "th: path too long: %s\n", line);
            failed++;
            continue;
        }

        if (unlink(full) == 0) {
            removed++;
            prune_parents(root, line);
        } else if (errno == ENOENT) {
            prune_parents(root, line);
        } else {
            perror(full);
            failed++;
        }
    }
    fclose(f);

    if (failed) {
        fprintf(stderr, "th: %d problem(s), record kept so you can retry\n", failed);
        return 1;
    }
    if (remove(db) != 0) {
        perror(db);
        return 1;
    }
    printf("%s: removed %d files\n", name, removed);
    return 0;
}