/*
 * This file is part of Hoosat Oy's project.
 *
 * Copyright (C) 2024 Toni Lukkaroinen
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * Author: Toni Lukkaroinen
 * Company: Hoosat Oy
 */

// Always turn off automatic FMA
#if defined(_MSC_VER) && !defined(__clang__)
#if _MSC_VER > 1200
#pragma fp_contract(off)
#endif
#elif defined(__GNUC__) &&  !defined(__clang__)
#pragma GCC optimize("fp-contract=off")
#else
#pragma STDC FP_CONTRACT OFF
#endif

#include "pow.h"
#include "pow_math.h"
#include "blake3.h"
#include <string.h>
#include <math.h>

// Constants
#define PI 3.14159265358979323846
#define EPS 1e-9
#define COMPLEX_TRANSFORM_MULTIPLIER 0.000001
#define HOOHASH_HASH_SIZE 32

// xoshiro256** PRNG state
typedef struct {
    uint64_t s0;
    uint64_t s1;
    uint64_t s2;
    uint64_t s3;
} xoshiro_state;

// Safe memory read functions to avoid UB from unaligned access
static inline uint64_t read_uint64_le(const uint8_t *data) {
    uint64_t result = 0;
    for (int i = 0; i < 8; i++) {
        result |= ((uint64_t)data[i]) << (i * 8);
    }
    return result;
}

static inline uint32_t read_uint32_le(const uint8_t *data) {
    return ((uint32_t)data[0]) |
           ((uint32_t)data[1] << 8) |
           ((uint32_t)data[2] << 16) |
           ((uint32_t)data[3] << 24);
}

static inline uint32_t read_uint32_be(const uint8_t *data) {
    return ((uint32_t)data[0] << 24) |
           ((uint32_t)data[1] << 16) |
           ((uint32_t)data[2] << 8) |
           (uint32_t)data[3];
}

// xoshiro256** functions
static inline uint64_t rotl64(const uint64_t x, int k) {
    return (x << k) | (x >> (64 - k));
}

static void xoshiro_init(xoshiro_state *state, const uint8_t *bytes) {
    state->s0 = read_uint64_le(&bytes[0]);
    state->s1 = read_uint64_le(&bytes[8]);
    state->s2 = read_uint64_le(&bytes[16]);
    state->s3 = read_uint64_le(&bytes[24]);
}

static uint64_t xoshiro_gen(xoshiro_state *x) {
    uint64_t res = rotl64(x->s0 + x->s3, 23) + x->s0;
    uint64_t t = x->s1 << 17;

    x->s2 ^= x->s0;
    x->s3 ^= x->s1;
    x->s1 ^= x->s2;
    x->s0 ^= x->s3;

    x->s2 ^= t;
    x->s3 = rotl64(x->s3, 45);

    return res;
}

// Complex nonlinear transformations
static double MediumComplexNonLinear(double x) {
    return exp(sin(x) + cos(x));
}

static double IntermediateComplexNonLinear(double x) {
    if (fabs(x - PI / 2) < EPS || fabs(x - 3 * PI / 2) < EPS) {
        return 0; // Avoid singularity
    }
    const double s = sin(x);
    return s * s;
}

static double HighComplexNonLinear(double x) {
    return 1.0 / sqrt(fabs(x) + 1);
}

static double ComplexNonLinear(double x) {
    const double scaled = x * COMPLEX_TRANSFORM_MULTIPLIER;
    const double one = scaled / 8.0, two = scaled / 4.0;
    double transformFactorOne = one - floor(one);
    double transformFactorTwo = two - floor(two);

    if (transformFactorOne < 0.33) {
        if (transformFactorTwo < 0.25) {
            return MediumComplexNonLinear(x + (1 + transformFactorTwo));
        } else if (transformFactorTwo < 0.5) {
            return MediumComplexNonLinear(x - (1 + transformFactorTwo));
        } else if (transformFactorTwo < 0.75) {
            return MediumComplexNonLinear(x * (1 + transformFactorTwo));
        } else {
            return MediumComplexNonLinear(x / (1 + transformFactorTwo));
        }
    } else if (transformFactorOne < 0.66) {
        if (transformFactorTwo < 0.25) {
            return IntermediateComplexNonLinear(x + (1 + transformFactorTwo));
        } else if (transformFactorTwo < 0.5) {
            return IntermediateComplexNonLinear(x - (1 + transformFactorTwo));
        } else if (transformFactorTwo < 0.75) {
            return IntermediateComplexNonLinear(x * (1 + transformFactorTwo));
        } else {
            return IntermediateComplexNonLinear(x / (1 + transformFactorTwo));
        }
    } else {
        if (transformFactorTwo < 0.25) {
            return HighComplexNonLinear(x + (1 + transformFactorTwo));
        } else if (transformFactorTwo < 0.5) {
            return HighComplexNonLinear(x - (1 + transformFactorTwo));
        } else if (transformFactorTwo < 0.75) {
            return HighComplexNonLinear(x * (1 + transformFactorTwo));
        } else {
            return HighComplexNonLinear(x / (1 + transformFactorTwo));
        }
    }
}

static double SafeComplexTransform(double input) {
    double transformedValue;
    double rounds = 1;
    transformedValue = ComplexNonLinear(input);
    while (isnan(transformedValue) || isinf(transformedValue)) {
        input = input * 0.1;
        if (input <= 0.0000000000001) {
            return 0;
        }
        rounds++;
    }
    return transformedValue * rounds;
}

static void generateHoohashMatrix(const uint8_t *hash, double mat[64][64]) {
    xoshiro_state state;
    xoshiro_init(&state, hash);
    double normalize = 1000000.0;
    for (int i = 0; i < 64; i++) {
        for (int j = 0; j < 64; j++) {
            uint64_t val = xoshiro_gen(&state);
            uint32_t lower_4_bytes = val & 0xFFFFFFFF;
            mat[i][j] = (double)lower_4_bytes / (double)UINT32_MAX * normalize;
        }
    }
}

static double TransformFactor(double x) {
    const double granularity = 1024.0;
    return x / granularity - floor(x / granularity);
}
static void ConvertBytesToUint32Array(uint32_t *H, const uint8_t *bytes) {
    for (int i = 0; i < 8; i++) {
        H[i] = read_uint32_be(&bytes[i * 4]);
    }
}

static void HoohashMatrixMultiplication(double mat[64][64], const uint8_t *hashBytes, uint8_t *output, uint64_t nonce,
                                        pow_clock_us_fn clock_us, pow_profile_sample *sample, uint64_t matrix_start, int reference,const double *linear_cache) {
    uint8_t scaledValues[32] = {0};
    uint8_t vector[64] = {0};
    double product[64] = {0};
    uint8_t result[32] = {0};
    uint32_t H[8] = {0};

    ConvertBytesToUint32Array(H, hashBytes);
    double hashXor = (double)(H[0] ^ H[1] ^ H[2] ^ H[3] ^ H[4] ^ H[5] ^ H[6] ^ H[7]);
    double nonceMod = (double)(nonce & 0xFF);
    double divider = 0.0001;
    double multiplier = 1234;
    double sw = 0.0;

    for (int i = 0; i < 32; i++) {
        vector[2 * i] = hashBytes[i] >> 4;
        vector[2 * i + 1] = hashBytes[i] & 0x0F;
    }

    if (reference) {
        for (int i = 0; i < 64; i++) {
            for (int j = 0; j < 64; j++) {
                if (sw <= 0.02) {
                    double input = (mat[i][j] * hashXor * (double)vector[j] + nonceMod);
                    double output_val = SafeComplexTransform(input) * (double)vector[j] * multiplier;
                    product[i] += output_val;
                } else {
                    double output_val = mat[i][j] * divider * (double)vector[j];
                    product[i] += output_val;
                }
                sw = TransformFactor(product[i]);
            }
        }
    } else {
        // Convert 64 nibbles once instead of repeatedly inside the matrix.
        double v[64];
        for (int j = 0; j < 64; ++j) v[j] = (double)vector[j];
        int small = 1;
        for (int i = 0; i < 64; ++i) {
            double acc = 0.0;
            for (int j = 0; j < 64; ++j) {
                if (vector[j] == 0) {
                    // The contribution is exactly zero; after the first
                    // column, the accumulator and branch predicate are unchanged.
                    // At column zero the new row starts at zero, but the prior
                    // row's predicate must still govern nonzero column zero.
                    if (j == 0) small = 1;
                    continue;
                }
                if (small) {
                    const double input = mat[i][j] * hashXor * v[j] + nonceMod;
                    acc += SafeComplexTransform(input) * v[j] * multiplier;
                } else {
                    acc += (linear_cache ? linear_cache[i*64+j] : mat[i][j] * divider) * v[j];
                }
                small = pow_small_fraction(acc);
            }
            product[i] = acc;
        }
    }

    for (int i = 0; i < 64; i += 2) {
        uint64_t pval = (uint64_t)product[i] + (uint64_t)product[i + 1];
        scaledValues[i / 2] = (uint8_t)(pval & 0xFF);
    }

    for (int i = 0; i < 32; i++) {
        result[i] = hashBytes[i] ^ scaledValues[i];
    }

    const uint64_t final_start = sample ? clock_us() : 0;
    blake3_hasher hasher;
    blake3_hasher_init(&hasher);
    blake3_hasher_update(&hasher, result, HOOHASH_HASH_SIZE);
    blake3_hasher_finalize(&hasher, output, HOOHASH_HASH_SIZE);
    if (sample) {
        sample->final_blake3_us = clock_us() - final_start;
        sample->matrix_us = final_start - matrix_start;
    }
}



// ESP32 port: one active job, matrix in static RAM, never on the task stack.
static pow_context default_context;
static void hash_bytes(const uint8_t *data, size_t len, uint8_t out[32]) {
    blake3_hasher h;
    blake3_hasher_init(&h);
    blake3_hasher_update(&h, data, len);
    blake3_hasher_finalize(&h, out, 32);
}
void pow_context_prepare_cached(pow_context *ctx,const uint8_t prefix[76],double *cache) {
    uint8_t seed[32];
    memcpy(ctx->header, prefix, 76);
    memset(ctx->header + 76, 0, 4);
    hash_bytes(ctx->header, 80, seed);
    generateHoohashMatrix(seed, ctx->matrix);
    ctx->linear_cache=cache;
    if(cache)for(int i=0;i<64;++i)for(int j=0;j<64;++j)cache[i*64+j]=ctx->matrix[i][j]*0.0001;
    memset(&ctx->prefix_state,0,sizeof(ctx->prefix_state));
    blake3_hasher_init(&ctx->prefix_state);
    blake3_hasher_update(&ctx->prefix_state,ctx->header,76);
}
void pow_context_prepare(pow_context *ctx,const uint8_t prefix[76]) {
    pow_context_prepare_cached(ctx,prefix,NULL);
}
void pow_prepare_cached(const uint8_t prefix[76],double *cache) {
    pow_context_prepare_cached(&default_context,prefix,cache);
}
void pow_prepare(const uint8_t prefix[76]) {
    pow_context_prepare(&default_context,prefix);
}
static void pow_nonce_impl(pow_context *ctx,uint32_t nonce, uint8_t digest[32],
                           pow_clock_us_fn clock_us, pow_profile_sample *sample, int reference) {
    uint8_t first[32], raw[32];
    for (int i=0; i<4; i++) ctx->header[76+i]=(uint8_t)(nonce >> (8*i));
    const uint64_t first_start = sample ? clock_us() : 0;
    if(reference)hash_bytes(ctx->header,80,first);
    else {
        blake3_hasher state=ctx->prefix_state;
        blake3_hasher_update(&state,ctx->header+76,4);
        blake3_hasher_finalize(&state,first,32);
    }
    const uint64_t matrix_start = sample ? clock_us() : 0;
    if (sample) sample->first_blake3_us = matrix_start - first_start;
    HoohashMatrixMultiplication(ctx->matrix, first, raw, nonce, clock_us, sample, matrix_start, reference,ctx->linear_cache);
    memcpy(digest, raw, 32);
}
void pow_context_nonce(pow_context *ctx,uint32_t nonce,uint8_t digest[32]) {
    pow_nonce_impl(ctx,nonce,digest,NULL,NULL,0);
}
void pow_nonce(uint32_t nonce, uint8_t digest[32]) {
    pow_context_nonce(&default_context,nonce,digest);
}
void pow_context_nonce_reference(pow_context *ctx,uint32_t nonce,uint8_t digest[32]) {
    pow_nonce_impl(ctx,nonce,digest,NULL,NULL,1);
}
void pow_nonce_reference(uint32_t nonce, uint8_t digest[32]) {
    pow_nonce_impl(&default_context,nonce, digest, NULL, NULL, 1);
}
void pow_nonce_profile(uint32_t nonce, uint8_t digest[32],
                       pow_clock_us_fn clock_us, pow_profile_sample *sample) {
    if (!clock_us || !sample) {
        pow_nonce(nonce, digest);
        return;
    }
    pow_nonce_impl(&default_context,nonce, digest, clock_us, sample, 0);
}