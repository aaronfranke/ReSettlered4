/* SHA-256, shared by the recompiler and the runtime: both match a game file
 * to its config by hash. */
#ifndef S4R_SHA256_H
#define S4R_SHA256_H

#include <stddef.h>
#include <stdint.h>

void sha256_hex(const uint8_t *data, size_t n, char out[65]);

#endif
