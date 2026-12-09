#pragma once
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void pow_prepare(const uint8_t prefix[76]);
void pow_nonce(uint32_t nonce, uint8_t digest[32]);
// Diagnostic baseline matrix loop; same exclusive job ownership.
void pow_nonce_reference(uint32_t nonce, uint8_t digest[32]);

// Diagnostic-only profiling of a complete nonce, using the same PoW path.
// The caller owns the prepared job exclusively, as with pow_nonce().
typedef uint64_t (*pow_clock_us_fn)(void);
typedef struct {
    uint64_t first_blake3_us;
    uint64_t matrix_us;
    uint64_t final_blake3_us;
} pow_profile_sample;
void pow_nonce_profile(uint32_t nonce, uint8_t digest[32],
                       pow_clock_us_fn clock_us, pow_profile_sample *sample);
#ifdef __cplusplus
}
#endif