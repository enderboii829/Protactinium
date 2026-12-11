// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include "sha256.h"

int main(int argc, char **argv)
{
    if (argc != 2) {
        fputs("usage: thsum <file>\n", stderr);
        return 2;
    }

    char hex[SHA256_DIGEST_SIZE * 2 + 1];
    if (sha256_file(argv[1], hex) != 0) {
        perror(argv[1]);
        return 1;
    }

    printf("%s  %s\n", hex, argv[1]);
    return 0;
}