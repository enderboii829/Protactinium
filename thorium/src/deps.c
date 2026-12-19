// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "deps.h"
#include "enter.h"
#include "install.h"
#include "recipe.h"
#include "util.h"

#define TH_MAX_PKGS 64
#define TH_MAX_NAME 64

typedef struct {
    char names[TH_MAX_PKGS][TH_MAX_NAME];
    int count;
} plan;

/* Is the package installed? (its record db/<name>.files exists) */
static int is_installed(const char *name)
{
    /* TODO 1: build "<TH_DB_DIR>/<name>.files" with snprintf into a char array of
     * 1024 bytes, then return 1 if access(path, F_OK) == 0, otherwise 0. */
    char path[1024];

    int len = snprintf(path,  sizeof(path), "%s/%s.files", TH_DB_DIR, name);
    if (len < 0 || (size_t)len >= sizeof(path)) {
        return 0;
    }

    return access(path, F_OK) == 0;

}

static int in_plan(const plan *p, const char *name)
{
    for (int i = 0; i < p->count; i++)
        if (strcmp(p->names[i], name) == 0)
            return 1;
    return 0;
}

/* Resolve name and its dependencies into p, dependencies first. stack[0..depth-1]
 * holds the packages we are in the middle of resolving (the chain that led here). */
static int visit(const char *name, plan *p, char stack[][TH_MAX_NAME], int depth)
{
    if (!th_plain_name(name) || strlen(name) >= TH_MAX_NAME) {
        fprintf(stderr, "th: '%s' is not a valid package name\n", name);
        return 1;
    }

    /* TODO 2: cycle detection. If name equals one of stack[0] .. stack[depth-1]
     * (strcmp), we are asking for a package we are already in the middle of
     * resolving. Print the chain, from the matching entry to the end of the stack and
     * then name again, like
     *     th: dependency cycle: ca -> cb -> cc -> ca
     * and return 1. Build the line with several printf/fprintf calls to stderr. */
    for (int i = 0; i < depth; i++ ) {
        if(strcmp(stack[i], name) == 0) {
            fprintf(stderr, "th: dependency cycle");
            for(int j = i; j < depth; j++) {
                fprintf(stderr, "%s -> ", stack[j]);
            }
            fprintf(stderr, "%s\n", name);
            return 1;
        }
    }
    /* depth 0 is the package the user asked for: it is always (re)installed.
     * Dependencies are skipped when they are installed already, or planned. */
    if ((depth > 0 && is_installed(name)) || in_plan(p, name))
        return 0;

    if (depth >= TH_MAX_PKGS) {
        fprintf(stderr, "th: dependency chain too deep at '%s'\n", name);
        return 1;
    }

    char path[1024];
    int path_len = snprintf(path, sizeof(path), "%s/%s.recipe", th_recipe_dir(), name);
    if (path_len < 0 || (size_t)path_len >= sizeof(path)) {
        fprintf(stderr, "th: recipe path is too long\n");
        return 1;
    }

    recipe r;
    if (recipe_load(path, &r) != 0)
        return 1;
    if (strcmp(r.name, name) != 0) {
        fprintf(stderr, "th: %s is a recipe for '%s', not '%s'\n", path, r.name, name);
        return 1;
    }

    snprintf(stack[depth], TH_MAX_NAME, "%s", name);   /* we are now resolving name */

    /* strtok_r cuts the string in place, so work on a copy of the recipe's line */
    char deps[TH_LONG];
    snprintf(deps, sizeof(deps), "%s", r.deps);
    char *save = NULL;

    /* TODO 3: visit every dependency listed in deps (separated by spaces or tabs):
     *   for (char *dep = strtok_r(deps, " \t", &save); dep != NULL;
     *        dep = strtok_r(NULL, " \t", &save)) { ... }
     * In the body call visit(dep, p, stack, depth + 1); if it returns nonzero,
     * return 1 right away. */
    for(char *dep = strtok_r(deps, " \t", &save); dep != NULL; dep = strtok_r(NULL, " \t", &save)) {
        if(visit(dep, p, stack, depth + 1) != 0) {
            return 1;
        }
    }

    /* TODO 4: all dependencies are in the plan now, so add the package itself:
     *   - if p->count >= TH_MAX_PKGS: print "th: too many packages in one plan" to
     *     stderr and return 1
     *   - copy name into p->names[p->count] with snprintf(..., TH_MAX_NAME, "%s", name)
     *   - p->count++
     * Adding it AFTER the dependencies is what makes the order work. */
    if (p->count >= TH_MAX_PKGS) {
        fprintf(stderr, "th: too many packages in one install");
        return 1;
    }
    snprintf(p->names[p->count], TH_MAX_NAME, "%s", name);
    p->count ++;

    return 0;
}

int th_enter_with_deps(const char *name, int dry_run)
{
    plan p;
    p.count = 0;
    char stack[TH_MAX_PKGS][TH_MAX_NAME];

    if (visit(name, &p, stack, 0) != 0)
        return 1;

    if (p.count == 0) {
        printf("%s: nothing to do\n", name);
        return 0;
    }

    printf("plan:");
    for (int i = 0; i < p.count; i++)
        printf(" %s", p.names[i]);
    printf("\n");

    if (dry_run) {
        printf("dry run: nothing installed\n");
        return 0;
    }

    /* TODO 5: install the packages in plan order. For each i from 0 to p.count - 1
     * call th_enter(p.names[i]). If it returns nonzero, print
     * "th: <package> failed, stopping" to stderr and return 1. */
     for(int i = 0; i < p.count ;i++) {
        if (th_enter(p.names[i]) != 0) {
            fprintf(stderr, "th: %s failed, stopping\n", p.names[i]);
            return 1;
        }
     }

    return 0;
}
