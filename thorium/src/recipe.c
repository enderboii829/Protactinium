// SPDX-License-Identifier: GPL-3.0-or-later
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "recipe.h"

/* Copy value into dst (size bytes). Returns 0 on success, 1 if it doesn't fit. */
static int set_field(char *dst, size_t size, const char *value)
{
    int n = snprintf(dst, size, "%s", value);
    return (n < 0 || (size_t)n >= size) ? 1 : 0;
}

/* 64 characters, all lowercase hex digits (0-9 a-f). Returns 1 if valid, 0 if not. */
static int valid_sha256(const char *s)
{
    if (strlen(s) != 64)
        return 0;

    for (size_t i = 0; i < 64; i++) {
        unsigned char c = (unsigned char)s[i];
         int is_digit = (c >= '0' && c <= '9');
         int is_letter = (c >= 'a' && c <= 'f');
         if(!is_digit && !is_letter) {
            return 0;
         }
    }
    return 1;
}

static int valid_install_path(const char *s)
{
    if (s[0] == '\0' || s[0] == '/' || s[strlen(s) - 1] == '/')
        return 0;

    const char *p = s;
    for (;;) {
        size_t n = strcspn(p, "/");
        if (n == 0 || (n == 1 && p[0] == '.') || (n == 2 && p[0] == '.' && p[1] == '.'))
            return 0;
        if (p[n] == '\0')
            break;
        p += n + 1;
    }
    return 1;
}

int recipe_load(const char *path, recipe *r)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        perror(path);
        return 1;
    }

    memset(r, 0, sizeof(*r));

    char line[1024];
    int lineno = 0;

    while (fgets(line, sizeof(line), f)) {
        lineno++;
        size_t len = strlen(line);

        /* a full buffer with no newline means the line was cut off */
        if (len == sizeof(line) - 1 && line[len - 1] != '\n') {
            fprintf(stderr, "%s:%d: line too long\n", path, lineno);
            fclose(f);
            return 1;
        }

        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) {
            line[len - 1] = '\0';
            len = len - 1;
        }

        /* skip blank lines and comments */
        if (len == 0 || line[0] == '#') {
            continue;
        }
        char *eq = strchr(line, '=');
        if (!eq) {
            fprintf(stderr, "%s:%d: expected key=value\n", path, lineno);
            fclose(f);
            return 1;
        }
        *eq = '\0';                 /* cut the line in two at the '=' */
        const char *key = line;
        const char *val = eq + 1;

        int bad;
        if      (strcmp(key, "name") == 0)    bad = set_field(r->name, sizeof(r->name), val);
        else if (strcmp(key, "version") == 0) bad = set_field(r->version, sizeof(r->version), val);
        else if (strcmp(key, "type") == 0)    bad = set_field(r->type, sizeof(r->type), val);
        else if (strcmp(key, "source") == 0) bad = set_field(r->source, sizeof(r->source), val);
        else if (strcmp(key, "sha256") == 0) bad = set_field(r->sha256, sizeof(r->sha256), val);
        else if (strcmp(key, "deps") == 0) bad = set_field(r->deps, sizeof(r->deps), val);
        else if (strcmp(key, "configure") == 0) bad = set_field(r->configure, sizeof(r->configure), val);
        else if (strcmp(key, "meson_options") == 0) bad = set_field(r->meson_options, sizeof(r->meson_options), val);
        else if (strcmp(key, "make_args") == 0) bad = set_field(r->make_args, sizeof(r->make_args), val);
        else if (strcmp(key, "install_path") == 0) bad = set_field(r->install_path, sizeof(r->install_path), val);
        else {
            fprintf(stderr, "%s:%d: unknown key '%s'\n", path, lineno, key);
            fclose(f);
            return 1;
        }
        if (bad) {
            fprintf(stderr, "%s:%d: value for '%s' is too long\n", path, lineno, key);
            fclose(f);
            return 1;
        }
    }

    if (ferror(f)) {
        perror(path);
        fclose(f);
        return 1;
    }
    fclose(f);

    /* TODO 4: validate the result.
     *  - if name, version or source is empty (first byte is '\0'), print
     *    "<path>: name, version and source are required" to stderr and return 1
     *  - if valid_sha256(r->sha256) is false, print
     *    "<path>: sha256 must be 64 lowercase hex characters" to stderr and return 1 */
     if(r->name[0] == '\0' || r->source[0] == '\0' || r->version[0] == '\0') {
        fprintf(stderr, "%s: name, version and source are required\n", path);
        return 1;
     } 
     if(!valid_sha256(r->sha256)) {
        fprintf(stderr, "%s: sha256 must be 64 lowercase hex characters\n", path);
        return 1;
     }
    if (r->type[0] != '\0' &&
        strcmp(r->type, "autotools") != 0 && strcmp(r->type, "meson") != 0 &&
        strcmp(r->type, "make") != 0 && strcmp(r->type, "wheel") != 0 &&
        strcmp(r->type, "file") != 0) {
        fprintf(stderr, "%s: type must be autotools, meson, make, wheel, or file\n", path);
        return 1;
    }

    if (strcmp(r->type, "file") == 0 && r->install_path[0] == '\0') {
        fprintf(stderr, "%s: install_path is required for type=file\n", path);
        return 1;
    }
    if (strcmp(r->type, "file") == 0 && !valid_install_path(r->install_path)) {
        fprintf(stderr, "%s: install_path must be a safe relative path\n", path);
        return 1;
    }
    if (strcmp(r->type, "file") != 0 && r->install_path[0] != '\0') {
        fprintf(stderr, "%s: install_path is only valid for type=file\n", path);
        return 1;
    }

    return 0;
}
