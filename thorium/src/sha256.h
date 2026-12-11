// SPDX-License-Identifier: GPL-3.0-or-later
#ifndef TH_SHA256_H
#define TH_SHA256_H

#include <stddef.h>
#include <stdint.h>

#define SHA256_DIGEST_SIZE 32



typedef struct {
    uint32_t state[8]; /* the running hash, H0..H7 */
    uint64_t total_bytes; /* message length so far */
    uint8_t buf[64]; /* a partial block waiting to be filled */
    size_t buf_len; /* how much of buf is used */
} sha256_ctx;

void sha256_init(sha256_ctx *ctx);
void sha256_update(sha256_ctx *ctx, const void *data, size_t len);
void sha256_final(sha256_ctx *ctx, uint8_t out[SHA256_DIGEST_SIZE]);

int sha256_file(const char *path, char hex[SHA256_DIGEST_SIZE * 2 + 1]);


#endif