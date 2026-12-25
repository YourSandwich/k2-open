/* CFS main board reference: armlib's soft floating point and 64-bit helpers as cfs0_153 runs them (ranges in the rows):
 * integer operations only, 64-bit shifts in 32-bit halves, as a double operation or such a shift would call them; the
 * one exception, C's fmodf, runs on the VFP as stock's does. GPLv3. */
#include "clib.h"

#define DBL_SIGN 0x8000000000000000u
#define DBL_FRAC 0x000FFFFFFFFFFFFFu

/* Same signs: ordered by magnitude, the larger's exponent 0x7ff gives it (Inf) or the default NaN, the smaller's
 * exponent 0 counts as zero (stock flushes subnormals), else an aligned add rounded to nearest even. */
double __aeabi_dadd(double a, double b)
{
    uint64_t x, y, t, mx, my, sum, bits;
    uint32_t ex, ey, d, e;
    double r;

    __builtin_memcpy(&x, &a, sizeof x);
    __builtin_memcpy(&y, &b, sizeof y);
    if ((x ^ y) & DBL_SIGN) {
        /* Stock flips b's sign and jumps into dsub's subtract core; dsub's entry then sees equal signs and runs it. */
        y ^= DBL_SIGN;
        __builtin_memcpy(&b, &y, sizeof b);
        return __aeabi_dsub(a, b);
    }
    if (x < y) {
        t = x;
        x = y;
        y = t;
    }
    ex = (uint32_t)(x >> 52) & 0x7FF;
    ey = (uint32_t)(y >> 52) & 0x7FF;
    if (ex == 0x7FF) {
        bits = (x & DBL_FRAC) ? 0x7FF8000000000000u : x;
    } else if (ey == 0) {
        bits = ex == 0 ? x & DBL_SIGN : x;
    } else {
        /* Nine bits below the 53-bit mantissas: the guard bit, then the bits that only stick. */
        mx = ((x & DBL_FRAC) | (DBL_FRAC + 1)) << 9;
        my = ((y & DBL_FRAC) | (DBL_FRAC + 1)) << 9;
        d = ex - ey;
        if (d >= 64) {
            my = 1;
        } else if (d != 0) {
            /* my >> d with the bits shifted out kept as a sticky bit 0, in 32-bit halves: a 64-bit variable shift
             * would make clang -Oz call a shift helper, which stock's add core does not. */
            uint32_t hi = (uint32_t)(my >> 32), lo = (uint32_t)my, lost = 0;

            if (d >= 32) {
                lost = lo;
                lo = hi;
                hi = 0;
                d -= 32;
            }
            if (d != 0) {
                lost |= lo << (32 - d);
                lo = lo >> d | hi << (32 - d);
                hi >>= d;
            }
            my = ((uint64_t)hi << 32 | lo) | (lost != 0);
        }
        sum = mx + my;
        e = ex;
        if (sum >> 62) {
            sum = sum >> 1 | (sum & 1);
            e++;
        }
        bits = sum >> 9;
        if ((sum & 0x1FF) > 0x100 || ((sum & 0x1FF) == 0x100 && (bits & 1)))
            bits++;
        /* The mantissa's leading bit, or its rounding carry, lands in the exponent field. */
        bits += (uint64_t)(e - 1) << 52;
        if (bits >= 0x7FF0000000000000u)
            bits = 0x7FF0000000000000u;
        bits |= x & DBL_SIGN;
    }
    __builtin_memcpy(&r, &bits, sizeof r);
    return r;
}

/* Same signs: |a| < |b| swaps them with both signs flipped, so the larger minus the smaller carries the result's sign;
 * the larger's exponent 0x7ff gives it (Inf) or the default NaN (a NaN, Inf - Inf), the smaller's exponent 0 counts as
 * zero, else an aligned subtract, renormalised and rounded to nearest even; stock flushes results below normal to +-0. */
double __aeabi_dsub(double a, double b)
{
    uint64_t x, y, t, mx, my, diff, bits;
    uint32_t ex, ey, d, n, hi, lo;
    int32_t e;
    double r;

    __builtin_memcpy(&x, &a, sizeof x);
    __builtin_memcpy(&y, &b, sizeof y);
    if ((x ^ y) & DBL_SIGN) {
        /* Stock flips b's sign and jumps into dadd's add core; dadd's entry then sees equal signs and runs it. */
        y ^= DBL_SIGN;
        __builtin_memcpy(&b, &y, sizeof b);
        return __aeabi_dadd(a, b);
    }
    if (x < y) {
        t = x ^ DBL_SIGN;
        x = y ^ DBL_SIGN;
        y = t;
    }
    ex = (uint32_t)(x >> 52) & 0x7FF;
    ey = (uint32_t)(y >> 52) & 0x7FF;
    if (ex == 0x7FF) {
        bits = ((x & DBL_FRAC) || ey == 0x7FF) ? 0x7FF8000000000000u : x;
    } else if (ey == 0) {
        bits = ex == 0 ? 0 : x;
    } else {
        mx = ((x & DBL_FRAC) | (DBL_FRAC + 1)) << 9;
        my = ((y & DBL_FRAC) | (DBL_FRAC + 1)) << 9;
        d = ex - ey;
        if (d >= 64) {
            my = 1;
        } else if (d != 0) {
            uint32_t lost = 0;

            hi = (uint32_t)(my >> 32);
            lo = (uint32_t)my;
            if (d >= 32) {
                lost = lo;
                lo = hi;
                hi = 0;
                d -= 32;
            }
            if (d != 0) {
                lost |= lo << (32 - d);
                lo = lo >> d | hi << (32 - d);
                hi >>= d;
            }
            my = ((uint64_t)hi << 32 | lo) | (lost != 0);
        }
        diff = mx - my;
        if (diff == 0) {
            bits = 0;
        } else {
            /* The leading bit back to bit 61, in 32-bit halves; a shift of more than one bit only follows d <= 1,
             * where no bit was lost. */
            hi = (uint32_t)(diff >> 32);
            lo = (uint32_t)diff;
            n = (hi != 0 ? (uint32_t)__builtin_clz(hi) : 32 + (uint32_t)__builtin_clz(lo)) - 2;
            if (n >= 32) {
                hi = lo << (n - 32);
                lo = 0;
            } else if (n != 0) {
                hi = hi << n | lo >> (32 - n);
                lo <<= n;
            }
            diff = (uint64_t)hi << 32 | lo;
            e = (int32_t)ex - (int32_t)n;
            if (e < 1) {
                bits = x & DBL_SIGN;
            } else {
                bits = diff >> 9;
                if ((diff & 0x1FF) > 0x100 || ((diff & 0x1FF) == 0x100 && (bits & 1)))
                    bits++;
                bits += (uint64_t)(e - 1) << 52;
                bits |= x & DBL_SIGN;
            }
        }
    }
    __builtin_memcpy(&r, &bits, sizeof r);
    return r;
}

/* A normal float rebiased exactly; exponent 0 (zero, subnormal) gives +-0, as stock flushes; Inf stays Inf, a NaN gives
 * the default NaN (stock's float dispatcher drops the payload). */
double __aeabi_f2d(float f)
{
    uint32_t v, sign, e;
    uint64_t bits;
    double r;

    __builtin_memcpy(&v, &f, sizeof v);
    sign = v & 0x80000000u;
    e = (v >> 23) & 0xFF;
    if (e == 0)
        bits = (uint64_t)sign << 32;
    else if (e == 0xFF)
        bits = (v & 0x7FFFFFu) ? 0x7FF8000000000000u : (uint64_t)(sign | 0x7FF00000u) << 32;
    else
        bits = (uint64_t)(sign | ((v << 1 >> 4) + 0x38000000u)) << 32 | (v << 29);
    __builtin_memcpy(&r, &bits, sizeof r);
    return r;
}

int __aeabi_d2iz(double x)
{
    uint64_t bits;
    uint32_t lo, hi, sign;
    int32_t shift;

    __builtin_memcpy(&bits, &x, sizeof bits);
    lo = (uint32_t)bits;
    hi = (uint32_t)(bits >> 32);
    sign = (uint32_t)((int32_t)hi >> 31);
    shift = 1054 - (int32_t)(hi << 1 >> 21);
    if (shift >= 1 && shift <= 31)
        return (int32_t)((((0x80000000u | hi << 11 | lo >> 21) >> shift) ^ sign) - sign);
    if (shift > 0)
        return 0;
    /* Stock sends Inf and NaNs to its exception dispatcher, whose action word gives these results. */
    if (shift == 1054 - 0x7FF && ((hi & 0xFFFFFu) | lo))
        return 0;
    return (int32_t)(0x7FFFFFFFu ^ sign);
}

unsigned int __aeabi_d2uiz(double x)
{
    uint64_t bits;
    uint32_t lo, hi;
    int32_t shift;

    __builtin_memcpy(&bits, &x, sizeof bits);
    lo = (uint32_t)bits;
    hi = (uint32_t)(bits >> 32);
    /* The sign bit stays above the exponent, so every negative gives a negative shift. */
    shift = 1054 - (int32_t)(hi >> 20);
    if (shift >= 0 && shift <= 31)
        return (0x80000000u | hi << 11 | lo >> 21) >> shift;
    if (hi >> 31 || shift > 0)
        return 0;
    /* Stock sends +Inf and NaNs to its exception dispatcher, whose action word gives these two results. */
    if (shift == 1054 - 0x7FF && ((hi & 0xFFFFFu) | lo))
        return 0;
    return 0xFFFFFFFFu;
}

double __aeabi_i2d(int value)
{
    uint32_t sign = (uint32_t)value & 0x80000000u;
    uint32_t mag = sign ? 0u - (uint32_t)value : (uint32_t)value;
    uint32_t n, m;
    uint64_t bits = 0;
    double d;

    if (mag != 0) {
        n = (uint32_t)__builtin_clz(mag);
        m = mag << n;
        /* m's top bit lands on the exponent's lowest bit and adds the 1 that makes 1053 - n the biased exponent. */
        bits = (uint64_t)(sign + ((1053 - n) << 20) + (m >> 11)) << 32 | (m << 21);
    }
    __builtin_memcpy(&d, &bits, sizeof d);
    return d;
}

double __aeabi_ui2d(unsigned int value)
{
    uint32_t n, m;
    uint64_t bits = 0;
    double d;

    if (value != 0) {
        n = (uint32_t)__builtin_clz(value);
        m = value << n;
        bits = (uint64_t)(((1053 - n) << 20) + (m >> 11)) << 32 | (m << 21);
    }
    __builtin_memcpy(&d, &bits, sizeof d);
    return d;
}

/* Rounded to nearest even into the float range; below it +-0 (stock flushes), above it +-Inf; Inf stays Inf and a NaN
 * gives the default float NaN (stock's dispatcher drops the payload). */
float __aeabi_d2f(double x)
{
    uint64_t bits;
    uint32_t lo, hi, sign, e, r;
    float f;

    __builtin_memcpy(&bits, &x, sizeof bits);
    lo = (uint32_t)bits;
    hi = (uint32_t)(bits >> 32);
    sign = hi & 0x80000000u;
    /* The exponent rebiased to the float's, the high mantissa bits below it. */
    e = (hi & 0x7FFFFFFFu) - 0x38000000u;
    if (e - 0x100000u < 0xFE00000u) {
        r = (sign | e << 3) + (lo >> 29);
        if ((lo & 0x10000000u) && ((lo << 4) || (r & 1)))
            r++;
    } else if ((int32_t)e < 0x100000) {
        r = sign;
    } else if ((hi << 1) >= 0xFFE00000u && ((hi & 0xFFFFFu) | lo)) {
        r = 0x7FC00000u;
    } else {
        r = sign | 0x7F800000u;
    }
    __builtin_memcpy(&f, &r, sizeof f);
    return f;
}

/* Counts 0 to 63 as the Run-time ABI defines them, in 32-bit halves: a shift by 32 is undefined in C, where stock's
 * register shifts give 0. */
long long __aeabi_llsl(long long value, int shift)
{
    uint32_t lo = (uint32_t)value, hi = (uint32_t)((unsigned long long)value >> 32);

    if (shift >= 32) {
        hi = lo << (shift - 32);
        lo = 0;
    } else if (shift != 0) {
        hi = hi << shift | lo >> (32 - shift);
        lo <<= shift;
    }
    return (long long)((unsigned long long)hi << 32 | lo);
}

/* The IEEE 754 remainder x - n * y, n the integer nearest x / y and the even one on a tie (DUI0475M 3.2's _frem);
 * operands of exponent 0 count as zero (y = 0 gives the default NaN) and a result below normal gives +-0. */
float _frem(float a, float b)
{
    uint32_t x, y, sign, ex, ey, my, r, s, q = 0, carry;
    int32_t d, e, i;
    float f;

    __builtin_memcpy(&x, &a, sizeof x);
    __builtin_memcpy(&y, &b, sizeof y);
    ex = (x >> 23) & 0xFF;
    ey = (y >> 23) & 0xFF;
    sign = x & 0x80000000u;
    if (ex == 0xFF || ey == 0xFF) {
        r = ((x << 1) >= 0xFF000000u || (y << 1) > 0xFF000000u) ? 0x7FC00000u : ex == 0 ? sign : x;
    } else if (ey == 0) {
        r = 0x7FC00000u;
    } else if (ex == 0) {
        r = sign;
    } else if ((d = (int32_t)ex - (int32_t)ey) < -1) {
        r = x;
    } else {
        /* Mantissas as stock holds them, shifted up by 8 under the implicit bit 31; r's bit 32 rides in the carry. */
        r = x << 8 | 0x80000000u;
        my = y << 8 | 0x80000000u;
        if (d == -1) {
            s = ey - 1;
            if (r > my) {
                r = my - (r - my);
                sign ^= 0x80000000u;
            }
        } else {
            s = ey;
            for (i = 0; i <= d; i++) {
                carry = i != 0 && (r >> 31);
                if (i != 0)
                    r <<= 1;
                q = carry || r >= my;
                if (q)
                    r -= my;
            }
            if ((r >> 31) || (r << 1) > my || ((r << 1) == my && q)) {
                r = my - r;
                sign ^= 0x80000000u;
            }
        }
        if (r == 0) {
            r = x & 0x80000000u;
        } else {
            i = __builtin_clz(r);
            e = (int32_t)s - i;
            r <<= i;
            r = e < 1 ? sign : sign | (uint32_t)e << 23 | (r << 1 >> 9);
        }
    }
    __builtin_memcpy(&f, &r, sizeof f);
    return f;
}

/* 0.0f / 0.0f worked out as the program runs, so that the unit raises its invalid-operation flag as in stock. */
float clib_flt_invalid(void)
{
    volatile float zero = 0.0f;

    return zero / zero;
}

/* C's fmodf on the VFP as stock runs it: Inf for x or 0 for y gives errno EDOM and the invalid-operation NaN, else _frem,
 * with y of the result's sign subtracted when the result's sign differs from x's. */
float fmodf(float x, float y)
{
    uint32_t xb, yb, rb;
    float r, t;

    __builtin_memcpy(&xb, &x, sizeof xb);
    __builtin_memcpy(&yb, &y, sizeof yb);
    if ((xb & 0x7FFFFFFFu) <= 0x7F800000u && (yb & 0x7FFFFFFFu) <= 0x7F800000u &&
        ((xb << 1) == 0xFF000000u || (yb << 1) == 0)) {
        clib_set_errno(CLIB_EDOM);
        return clib_flt_invalid();
    }
    r = _frem(x, y);
    __builtin_memcpy(&rb, &r, sizeof rb);
    if ((~rb >> 23 & 0xFF) == 0 || ((rb ^ xb) & 0x80000000u) == 0)
        return r;
    rb = (rb & 0x80000000u) | (yb & 0x7FFFFFFFu);
    __builtin_memcpy(&t, &rb, sizeof t);
    return r - t;
}

/* Stock has no dcmpge: armcc compiles a >= b to __aeabi_cdcmple and bcs (0x08025e86), so a NaN on either side gives 1
 * (bcs takes cdcmple's unordered C=1, 0x08028f48) and two exponents 0 give equal (cmp r1, r1 at 0x080293ca); else the
 * IEEE order. RTABI's dcmpge gives 0 for a NaN, and IEEE 754 orders subnormals by value. */
int __aeabi_dcmpge(double a, double b)
{
    const uint64_t inf = 0x7FF0000000000000u;
    uint64_t x, y;

    __builtin_memcpy(&x, &a, sizeof x);
    __builtin_memcpy(&y, &b, sizeof y);
    if ((x & ~DBL_SIGN) > inf || (y & ~DBL_SIGN) > inf)
        return 1;
    if ((x & inf) == 0 && (y & inf) == 0)
        return 1;
    if (x & y & DBL_SIGN)
        return x <= y;
    if ((x ^ y) & DBL_SIGN)
        return (y & DBL_SIGN) != 0;
    return x >= y;
}
