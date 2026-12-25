/* The RISC-V instructions stock's code uses where C leaves the result undefined or no GCC 8 form of the C emits
 * them, each one inline-asm instruction (fcvt, div, fmin.s, fmax.s), and wrapping add, subtract and abs in
 * unsigned C, which reaches stock's instruction without UB. GPLv3. */
#ifndef RVOPS_H
#define RVOPS_H

#include <stdint.h>

/* fcvt.w.s rtz. Tried: the cast (UB out of range); saturating C: same value, no NV flag, out of line moved layout. */
static inline int32_t fcvt_w_s(float x)
{
    int32_t r;

    __asm__("fcvt.w.s %0, %1, rtz" : "=r"(r) : "f"(x));
    return r;
}

/* fcvt.wu.s rtz. Tried: the cast (UB out of range); saturating C: same value, no NV flag, out of line moved layout. */
static inline uint32_t fcvt_wu_s(float x)
{
    uint32_t r;

    __asm__("fcvt.wu.s %0, %1, rtz" : "=r"(r) : "f"(x));
    return r;
}

/* div. Tried: n / d (UB by 0 and for INT32_MIN / -1); C guarding both: same value, more instructions than one div. */
static inline int32_t div_w(int32_t n, int32_t d)
{
    int32_t r;

    __asm__("div %0, %1, %2" : "=r"(r) : "r"(n), "r"(d));
    return r;
}

/* add and sub modulo 2^32; the conversion back to int32_t is GCC's documented modulo rule. */
static inline int32_t add_w(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a + (uint32_t)b);
}

static inline int32_t sub_w(int32_t a, int32_t b)
{
    return (int32_t)((uint32_t)a - (uint32_t)b);
}

/* The srai/xor/sub abs: INT32_MIN stays INT32_MIN. */
static inline int32_t abs_w(int32_t x)
{
    return x < 0 ? (int32_t)(0u - (uint32_t)x) : x;
}

/* fmin.s: fminf calls libm; -ffast-math, -ffinite-math-only turn !(a <= b) into b < a; -fno-signed-zeros: libm. */
static inline float fmin_s(float a, float b)
{
    float r;

    __asm__("fmin.s %0, %1, %2" : "=f"(r) : "f"(a), "f"(b));
    return r;
}

/* fmax.s: fmaxf calls libm, which returns its second argument when both compare equal: fmaxf(+0, -0) is -0. */
static inline float fmax_s(float a, float b)
{
    float r;

    __asm__("fmax.s %0, %1, %2" : "=f"(r) : "f"(a), "f"(b));
    return r;
}

#endif
