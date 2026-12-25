/* The motor app's table sine and fast square root. GPLv3. */
#ifndef FASTMATH_H
#define FASTMATH_H

#include <stdint.h>
#include "rvops.h"

/* sin over the first quarter turn, 2048 steps, scaled to 32767. */
extern const int16_t sin_lut[2048];

float sin_fast(float x);
float cos_fast(float x);
float sqrt_fast(float x);
float fal(float e, float alpha, float delta);

/* One turn is 8192 steps: bits 0-10 index the quarter, bit 11 runs it backwards, bit 12 negates. */
static inline float sin_steps(float x)
{
    uint16_t phase = fcvt_w_s(x * 1303.79724f);
    uint16_t idx = phase & 0x7ff;
    uint16_t quad = phase >> 11;
    int16_t v;

    if ((quad & 1) == 0) {
        v = sin_lut[idx];
    } else if (idx == 0) {
        v = 0x7fff;
    } else {
        v = sin_lut[(uint16_t)(0x800 - idx)];
    }
    if (quad & 2) {
        v = -v;
    }
    return v * 3.05185094e-05f;
}

#endif
