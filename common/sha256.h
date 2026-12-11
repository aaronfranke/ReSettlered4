/* SHA-256, shared by the recompiler and the runtime: both match a game file
 * to its config by hash, and the updater checks a download with it. */
#ifndef S4R_SHA256_H
#define S4R_SHA256_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t h[8];
    uint64_t len;               /* bytes given to sha256_update */
    uint8_t buf[64];
    size_t fill;
} Sha256;

void sha256_init(Sha256 *s);
void sha256_update(Sha256 *s, const uint8_t *p, size_t n);
void sha256_final(Sha256 *s, char out[65]);

/* the whole buffer at once */
void sha256_hex(const uint8_t *data, size_t n, char out[65]);

#endif
