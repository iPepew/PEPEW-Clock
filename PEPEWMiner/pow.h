#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void pow_prepare(const uint8_t prefix[76]);
void pow_nonce(uint32_t nonce, uint8_t digest[32]);
#ifdef __cplusplus
}
#endif