/* PEPEW Miner: self-contained SHA-256 used for Stratum coinbase/Merkle hashes.
 * Avoids dependence on mbedTLS header layout across Arduino ESP32 cores.
 * Copyright (c) 2026 PEPEW Miner contributors. GPL-3.0-or-later.
 */
#ifndef PEPEW_SHA256_COMPAT_H
#define PEPEW_SHA256_COMPAT_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void pepew_sha256(const uint8_t *data, size_t size, uint8_t digest[32]);
void pepew_sha256d(const uint8_t *data, size_t size, uint8_t digest[32]);
#ifdef __cplusplus
}
#endif
#endif