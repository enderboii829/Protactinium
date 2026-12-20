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
#include "recipe.h"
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

static void chomp(char *s);
static int read_header(FILE *f, char *version, size_t vsize, char *deps, size_t dsize);
static void prune_parents(const char *root, const char *relpath);

static int record_has_path(const char *record, const char *relpath)
{
    FILE *f = fopen(record, "r");
    if (!f)
        return 0;

    char version[64], deps[TH_LONG];
    if (read_header(f, version, sizeof(version), deps, sizeof(deps)) != 0) {
        fclose(f);
        return 0;
    }

    char line[PATH_MAX + 2];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        chomp(line);
        if (strcmp(line, relpath) == 0) {
            found = 1;
            break;
        }
    }
    fclose(f);
    return found;
}

/* Return 0 if absent, 1 if valid, and -1 if present but unusable. */
static int record_status(const char *record)
{
    FILE *f = fopen(record, "r");
    if (!f)
        return errno == ENOENT ? 0 : -1;

    char version[64], deps[TH_LONG], line[PATH_MAX + 2];
    if (read_header(f, version, sizeof(version), deps, sizeof(deps)) != 0) {
        fclose(f);
        return -1;
    }
    while (fgets(line, sizeof(line), f)) {
        size_t n = strlen(line);
        if (n == sizeof(line) - 1 && line[n - 1] != '\n') {
            fclose(f);
            return -1;
        }
        chomp(line);
        if (!th_safe_relpath(line)) {
            fclose(f);
            return -1;
        }
    }
    int bad = ferror(f);
    fclose(f);
    return bad ? -1 : 1;
}

/* Remove paths introduced by a failed update, leaving paths from the old record alone. */
static int remove_new_only(const char *newrecord, const char *oldrecord, const char *root)
{
    FILE *f = fopen(newrecord, "r");
    if (!f)
        return 1;

    char version[64], deps[TH_LONG], rel[PATH_MAX + 2];
    if (read_header(f, version, sizeof(version), deps, sizeof(deps)) != 0) {
        fclose(f);
        return 1;
    }

    int failed = 0;
    while (fgets(rel, sizeof(rel), f)) {
        chomp(rel);
        if (!th_safe_relpath(rel) || record_has_path(oldrecord, rel))
            continue;
        char full[PATH_MAX];
        if (join_path(full, sizeof(full), root, rel) != 0) {
            failed++;
        } else if (unlink(full) != 0 && errno != ENOENT) {
            perror(full);
            failed++;
        } else {
            prune_parents(root, rel);
        }
    }
    if (ferror(f))
        failed++;
    fclose(f);
    return failed;
}

/* A package record begins with two header lines,
 *     version=<version>
 *     deps=<space separated package names>
 * and then lists one installed path per line. This is the ONE place that knows the
 * format. On success the values are copied into version and deps and 0 is returned.
 * If the header is missing or malformed, the result is 1. */
static int read_header(FILE *f, char *version, size_t vsize, char *deps, size_t dsize)
{
    char line[TH_LONG + 16];

    /* TODO 1: read and check both header lines.
     *   - first line: fgets(line, sizeof(line), f); return 1 if it returns NULL;
     *     chomp(line); it must start with "version=" (strncmp(line, "version=", 8) == 0),
     *     otherwise return 1; copy the part after the prefix into version with
     *     snprintf(version, vsize, "%s", line + 8)
     *   - second line: the same, with "deps=" (5 characters) and the deps buffer
     * Return 0 once both are done. */
    
    if (fgets(line, sizeof(line), f) == NULL) 
        return 1;
    
    chomp(line);
    if(strncmp(line, "version=", 8) != 0)
        return 1;
    
    snprintf(version, vsize, "%.*s", (int)(vsize - 1), line + 8);

    if (fgets(line, sizeof(line), f) == NULL)
        return 1;
    
    chomp(line);
    
    if(strncmp(line, "deps=", 5) != 0)
        return 1;
    
    snprintf(deps, dsize, "%.*s", (int)(dsize - 1), line + 5);

    return 0;
}

/* Is relpath listed in the record of some package other than self? If so, copy
 * that package's name into owner (size bytes) and return 1. Otherwise return 0. */
static int owned_by_other(const char *dbdir, const char *relpath, const char *self,
                          char *owner, size_t size)
{
    DIR *d = opendir(dbdir);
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
        int plen = snprintf(path, sizeof(path), "%s/%s", dbdir, e->d_name);
        if (plen < 0 || (size_t)plen >= sizeof(path))
            continue;

        FILE *rec = fopen(path, "r");
        if (!rec)
            continue;

        char ver[64], deps[TH_LONG];
        if (read_header(rec, ver, sizeof(ver), deps, sizeof(deps)) != 0) {
            fclose(rec);
            continue;
        }

        char line[PATH_MAX + 2];
        while (fgets(line, sizeof(line), rec)) {
            chomp(line);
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

/* Which installed packages (other than name itself) list name in their deps= line?
 * Their names are written to who (size bytes), separated by spaces. Returns how many. */
static int required_by(const char *dbdir, const char *name, char *who, size_t size)
{
    who[0] = '\0';
    int count = 0;

    DIR *d = opendir(dbdir);
    if (!d)
        return 0;

    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t n = strlen(e->d_name);
        if (n <= 6 || strcmp(e->d_name + n - 6, ".files") != 0)
            continue;

        char pkg[256];
        snprintf(pkg, sizeof(pkg), "%.*s", (int)(n - 6), e->d_name);
        if (strcmp(pkg, name) == 0)
            continue;

        char path[1024];
        int plen = snprintf(path, sizeof(path), "%s/%s", dbdir, e->d_name);
        if (plen < 0 || (size_t)plen >= sizeof(path))
            continue;

        FILE *rec = fopen(path, "r");
        if (!rec)
            continue;

        char ver[64], deps[TH_LONG];
        int bad = read_header(rec, ver, sizeof(ver), deps, sizeof(deps));
        fclose(rec);
        if (bad)
            continue;

        char *saveptr = NULL;

        for(char *tok = strtok_r(deps, " \t", &saveptr); tok != NULL; tok = strtok_r(NULL, " \t", &saveptr)) {
            if(strcmp(tok, name) == 0) {
                size_t len = strlen(who);
                snprintf(who + len, size - len, "%s%s", len ? " " : "", pkg);
                count++;
                break;
            }
        }

    }

    closedir(d);
    return count;
}

int th_install(const char *name, const char *stagedir, const char *root)
{
    if (!th_plain_name(name)) {
        fprintf(stderr, "th: '%s' is not a valid package name\n", name);
        return 1;
    }

    char dbdir[PATH_MAX], newdb[PATH_MAX], db[PATH_MAX];
    if (th_db_dir(dbdir, sizeof(dbdir), root) != 0) {
        fprintf(stderr, "th: database path is too long\n");
        return 1;
    }
    int nlen = snprintf(newdb, sizeof(newdb), "%s/%s.files.new", dbdir, name);
    int dlen = snprintf(db, sizeof(db), "%s/%s.files", dbdir, name);
    if (nlen < 0 || (size_t)nlen >= sizeof(newdb) ||
        dlen < 0 || (size_t)dlen >= sizeof(db)) {
        fprintf(stderr, "th: database path is too long\n");
        return 1;
    }

    FILE *f = fopen(newdb, "r");
    if (!f) {
        perror(newdb);
        return 1;
    }

    char ver[64], deps[TH_LONG];
    if (read_header(f, ver, sizeof(ver), deps, sizeof(deps)) != 0) {
        fprintf(stderr, "th: %s: bad record header\n", newdb);
        fclose(f);
        remove(newdb);
        return 1;
    }

    char line[PATH_MAX + 2];
    int bad = 0;
    while (fgets(line, sizeof(line), f)) {
        chomp(line);
        if (!th_safe_relpath(line)) {
            fprintf(stderr, "th: unsafe path in %s: %s\n", newdb, line);
            bad++;
            continue;
        }
        char owner[256];
        if (strncmp(line, "var/lib/thorium/db/", 19) == 0 ||
            strcmp(line, "var/lib/thorium/db") == 0) {
            fprintf(stderr, "th: /%s is reserved for Thorium's database\n", line);
            bad++;
        } else if (owned_by_other(dbdir, line, name, owner, sizeof(owner))) {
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

    if (record_status(db) < 0) {
        fprintf(stderr, "th: %s: previous install record is invalid; refusing to replace it\n", db);
        remove(newdb);
        return 1;
    }

    if (mkdir(root, 0755) != 0 && errno != EEXIST) {
        perror(root);
        remove(newdb);
        return 1;
    }

    char src[PATH_MAX];
    if (join_path(src, sizeof(src), stagedir, ".") != 0) {
        fprintf(stderr, "th: path too long\n");
        remove(newdb);
        return 1;
    }

    char *cp_argv[] = {"cp", "-a", src, (char *)root, NULL};
    if (th_run(cp_argv) != 0) {
        if (remove_new_only(newdb, db, root) != 0)
            fprintf(stderr, "th: warning: some partial-copy files could not be cleaned\n");
        remove(newdb);
        fprintf(stderr, "th: copy failed; the previous install record was kept\n");
        return 1;
    }

    /* Remove files that belonged to the previous version but are absent from this one. */
    FILE *old = fopen(db, "r");
    if (old) {
        char oldver[64], olddeps[TH_LONG], rel[PATH_MAX + 2];
        if (read_header(old, oldver, sizeof(oldver), olddeps, sizeof(olddeps)) != 0) {
            fprintf(stderr, "th: %s: bad previous record; refusing to replace it\n", db);
            fclose(old);
            remove(newdb);
            return 1;
        }
        int stale_failed = 0;
        while (fgets(rel, sizeof(rel), old)) {
            chomp(rel);
            if (!th_safe_relpath(rel)) {
                fprintf(stderr, "th: unsafe path in previous record: %s\n", rel);
                stale_failed++;
                continue;
            }
            if (record_has_path(newdb, rel))
                continue;
            char owner[256];
            if (owned_by_other(dbdir, rel, name, owner, sizeof(owner))) {
                fprintf(stderr, "th: obsolete /%s is also recorded by %s; leaving it\n", rel, owner);
                stale_failed++;
                continue;
            }
            char full[PATH_MAX];
            if (join_path(full, sizeof(full), root, rel) != 0) {
                fprintf(stderr, "th: path too long: %s\n", rel);
                stale_failed++;
            } else if (unlink(full) != 0 && errno != ENOENT) {
                perror(full);
                stale_failed++;
            } else {
                prune_parents(root, rel);
            }
        }
        fclose(old);
        if (stale_failed) {
            if (remove_new_only(newdb, db, root) != 0)
                fprintf(stderr, "th: warning: some new files could not be rolled back\n");
            remove(newdb);
            fprintf(stderr, "th: could not remove all obsolete files; previous record kept\n");
            return 1;
        }
    } else if (errno != ENOENT) {
        perror(db);
        remove(newdb);
        return 1;
    }

    /* Publish the new manifest only after copying and stale-file cleanup succeeded. */
    if (rename(newdb, db) != 0) {
        perror(db);
        if (remove_new_only(newdb, db, root) != 0)
            fprintf(stderr, "th: warning: some new files could not be rolled back\n");
        remove(newdb);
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

int th_remove(const char *name, const char *root, int force)
{
    if (!th_plain_name(name)) {
        fprintf(stderr, "th: '%s' is not a valid package name\n", name);
        return 1;
    }

    char dbdir[PATH_MAX], db[PATH_MAX];
    if (th_db_dir(dbdir, sizeof(dbdir), root) != 0) {
        fprintf(stderr, "th: database path is too long\n");
        return 1;
    }
    int dlen = snprintf(db, sizeof(db), "%s/%s.files", dbdir, name);
    if (dlen < 0 || (size_t)dlen >= sizeof(db)) {
        fprintf(stderr, "th: database path is too long\n");
        return 1;
    }

    FILE *f = fopen(db, "r");
    if (!f) {
        if (errno == ENOENT)
            fprintf(stderr, "th: %s is not installed\n", name);
        else
            perror(db);
        return 1;
    }

    /* Check BEFORE touching any file: does something installed need this package? */
    char who[1024];
    int users = required_by(dbdir, name, who, sizeof(who));
    if (users > 0 && !force) {
        fprintf(stderr, "th: cannot remove %s: required by %s. Please dont unless something is that bad\n", name, who);
        fprintf(stderr, "th: I mean like y (use --force to remove it anyway)\n");
        fclose(f);
        return 1;
    }
    if (users > 0 && force)
        fprintf(stderr, "th: warning: %s is required by %s\n", name, who);

    char ver[64], deps[TH_LONG];
    if (read_header(f, ver, sizeof(ver), deps, sizeof(deps)) != 0) {
        fprintf(stderr, "th: %s: bad record header\n", db);
        fclose(f);
        return 1;
    }

    char line[PATH_MAX + 2];
    int failed = 0, removed = 0;
    while (fgets(line, sizeof(line), f)) {
        chomp(line);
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
