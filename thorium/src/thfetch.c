// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include <string.h>
#include "fetch.h"
#include "sha256.h"

int main(int argc, char **argv) {
    if (argc != 4) {
        fputs("usage: thfetch <url> <sha256> <output-file>\n", stderr);
        return 2;
    }
    const char *url = argv[1], *want = argv[2], *out = argv[3];

    if(th_fetch(url, out) != 0)
        return 1;

    char got[SHA256_DIGEST_SIZE *2 + 1];
    if (sha256_file(out, got) != 0) {
        perror(out);
        return 1;
    }

    if (strcmp(got, want) != 0) {
        perror(out);
        return 1;
    }

    if (strcmp(got, want) != 0) {
        fprintf(stderr, "checksum MISMATCH\n wanted %s\n got    %s\n", want, got);
        remove(out);
        return 1;
    }

    printf("ok  %s\n", out);
    return 0;
}