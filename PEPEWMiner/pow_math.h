#pragma once
#include <stdint.h>
#include <math.h>

// Equivalent to x/1024 - floor(x/1024) <= 0.02.
// 1024 is an exact power of two; for finite nonnegative x below 2^32,
// the integer conversion is defined and the masked integer is exact in
// binary64. Subtraction of the multiple of 1024 is exact (Sterbenz).
// The comparison threshold is scaled by the same exact power of two.
// Keep a reference fallback for values outside the proven domain.
static inline int pow_small_fraction(double x) {
    if (x >= 0.0 && x < 4294967296.0) {
        const uint32_t integer = (uint32_t)x;
        const uint32_t multiple = integer & UINT32_C(0xfffffc00);
        return x - (double)multiple <= 0.02 * 1024.0;
    }
    const double scaled = x / 1024.0;
    return scaled - floor(scaled) <= 0.02;
}
