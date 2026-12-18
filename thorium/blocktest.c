// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdio.h>
#include "src/sha256.c"

int main(void)
{
    uint8_t block[64] = {0};
    block[0] = 'a'; block[1] = 'b'; block[2] = 'c';
    block[3] = 0x80;          /* the padding marker */
    block[63] = 24;           /* message length in bits: 3 bytes * 8 */

    sha256_ctx ctx;
    sha256_init(&ctx);
    sha256_block(&ctx, block);

    for (int i = 0; i < 8; i++) printf("%08x", ctx.state[i]);
    printf("\n");
    return 0;
}