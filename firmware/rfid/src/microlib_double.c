/* Arm MicroLIB's double-precision helpers of the RFID image (the printf half), written from the image (no Arm file).
 * Names from the Run-time ABI for the Arm Architecture (IHI 0043); the helpers the image strips are ours. Not IEEE:
 * no infinities, NaNs or subnormals, as in the image (notes/issues/filament_rack_wrapper.md). */
#include "microlib_printf.h"

union dbl {
    double d;
    unsigned long long u;
    struct {
        unsigned lo, hi;
    } w;
    unsigned short h[4];
};

int count_leading_zeros(unsigned value)
{
    int zeros = 32;

    if (value >> 16) {
        zeros = 16;
        value >>= 16;
    }
    if (value >> 8) {
        value >>= 8;
        zeros -= 8;
    }
    if (value >> 4) {
        value >>= 4;
        zeros -= 4;
    }
    if (value >> 2) {
        value >>= 2;
        zeros -= 2;
    }
    if (value >> 1)
        return zeros - 2;
    return zeros - (int)value;
}

/* Round to nearest, ties to even: rest holds the bits below value's last bit, its top bit the half. */
unsigned long long dbl_round(unsigned long long value, unsigned long long rest)
{
    if ((long long)rest < 0) {
        value++;
        if (rest << 1 == 0)
            value &= ~1ull;
    }
    return value;
}

/* Shifts the 128-bit significand high:low up to its leading one, packs exponent and sign, rounds; an exponent below 0
 * gives +0. The exponent counts from the significand's bit 52 after the shift. */
unsigned long long dbl_normalise(unsigned long long high, unsigned long long low, unsigned long long sign, int exponent)
{
    unsigned top = (unsigned)(high >> 32);
    int shift = top != 0 ? count_leading_zeros(top) : count_leading_zeros((unsigned)high) + 32;
    unsigned long long value = (unsigned long long)__aeabi_llsl((long long)high, shift);
    unsigned long long rest;

    if ((value | low) == 0)
        return value;
    if (low != 0)
        value |= (unsigned long long)__aeabi_llsr((long long)low, 64 - shift) |
                 (__aeabi_llsl((long long)low, shift) != 0);
    exponent = exponent - shift + 10;
    rest = (unsigned long long)((unsigned)value << 21) << 32;
    value >>= 11;
    if (exponent < 0)
        return 0;
    return dbl_round(((unsigned long long)exponent << 52) + value + sign, rest);
}

/* The image returns this comparison in the flags (C clear when a is above b, Z when equal: the reversed compare of
 * IHI 0043 note 1, but r0-r3 are not preserved, so not __aeabi_cdrcmple); C cannot, so ours returns them as an int:
 * 0 equal, negative when a's key is below b's. */
int dbl_compare(double a, double b)
{
    union dbl x = {.d = a}, y = {.d = b};

    if ((int)x.w.hi >= 0)
        x.u = (1ull << 63) - x.u;
    if ((int)y.w.hi >= 0)
        y.u = (1ull << 63) - y.u;
    return x.u < y.u ? -1 : x.u != y.u;
}

unsigned long long __aeabi_d2ulz(double value)
{
    union dbl v = {.d = value};
    int exponent = (int)(v.w.hi << 1 >> 21);

    v.w.hi = v.w.hi << 12 >> 12 | 1u << 20;
    if (exponent < 0x3ff)
        return 0;
    if (exponent <= 0x3ff + 52)
        return (unsigned long long)__aeabi_llsr((long long)v.u, 0x3ff + 52 - exponent);
    return (unsigned long long)__aeabi_llsl((long long)v.u, exponent - (0x3ff + 52));
}

/* Adds on the packed bits: the smaller magnitude's significand, shifted to the larger's exponent, is added to the
 * larger's bits, and a carry or a cancellation is then repaired. */
double __aeabi_dadd(double a, double b)
{
    union dbl big = {.d = a}, small = {.d = b}, swap;
    int signs_differ = (int)((big.w.hi ^ small.w.hi) >> 31);
    int big_se, big_exp, shift;
    unsigned long long mantissa, rest, sum;

    if (((unsigned long long)(big.w.hi << 1 >> 1) << 32 | big.w.lo) <
        ((unsigned long long)(small.w.hi << 1 >> 1) << 32 | small.w.lo)) {
        swap = big;
        big = small;
        small = swap;
    }
    if ((small.w.hi << 1 >> 1 | small.w.lo) == 0)
        return big.d;
    big_se = (int)(big.w.hi >> 20);
    big_exp = big_se & 0x7ff;
    shift = big_exp - (int)(small.w.hi << 1 >> 21);
    if (shift >= 64) {
        rest = (unsigned long long)(1 - 2 * (long long)signs_differ);
        return (union dbl){.u = dbl_round(big.u - (unsigned long long)(long long)signs_differ, rest)}.d;
    }
    mantissa = (unsigned long long)(small.w.hi << 12 >> 12 | 1u << 20) << 32 | small.w.lo;
    if (signs_differ)
        mantissa = 0 - mantissa;
    rest = (unsigned long long)__aeabi_llsl((long long)mantissa, 64 - shift);
    sum = (unsigned long long)__aeabi_lasr((long long)mantissa, shift) + big.u;
    if (sum >> 52 == (unsigned long long)(long long)big_se)
        return (union dbl){.u = dbl_round(sum, rest)}.d;
    if (!signs_differ) {
        rest = rest >> 1 | sum << 63;
        sum = ((sum - ((unsigned long long)big_se << 52) + (1ull << 52)) >> 1) + ((unsigned long long)big_se << 52);
        return (union dbl){.u = dbl_round(sum, rest)}.d;
    }
    if (shift <= 1)
        return (union dbl){.u = dbl_normalise(sum - ((unsigned long long)big_se << 52) + (1ull << 52), rest,
                                              (unsigned long long)(big_se >> 11) << 63, big_exp)}.d;
    sum = (sum - ((unsigned long long)big_se << 52) + (1ull << 52)) << 1;
    sum = ((unsigned long long)(((unsigned)big_se - 2u) << 20) << 32) + sum;
    sum |= rest >> 63;
    rest <<= 1;
    return (union dbl){.u = dbl_round(sum, rest)}.d;
}

/* The image's two other entries flip a sign and run on into __aeabi_dadd's body; C has no second entry, so these
 * flip and call it. */
double __aeabi_dsub(double x, double y)
{
    union dbl b = {.d = y};

    b.w.hi ^= 1u << 31;
    return __aeabi_dadd(x, b.d);
}

double __aeabi_drsub(double x, double y)
{
    union dbl a = {.d = x};

    a.w.hi ^= 1u << 31;
    return __aeabi_dadd(a.d, y);
}

/* Schoolbook product of the two 53-bit significands in 16-bit limbs into eight limbs, then normalised. A zero operand
 * gives +0. */
double __aeabi_dmul(double a, double b)
{
    union dbl x = {.d = a}, y = {.d = b};
    union {
        unsigned short h[8];
        unsigned long long u[2];
    } product;
    unsigned sign = (x.w.hi ^ y.w.hi) >> 31 << 31;
    unsigned long long carry = 0;
    int exponent, i, j, k, top;

    x.w.hi = x.w.hi << 1 >> 1;
    y.w.hi = y.w.hi << 1 >> 1;
    if ((x.w.lo | x.w.hi) == 0 || (y.w.lo | y.w.hi) == 0)
        return (union dbl){.u = 0}.d;
    exponent = (int)(x.w.hi << 1 >> 21) + (int)(y.w.hi << 1 >> 21) - 0x3f3;
    x.w.hi = x.w.hi << 12 >> 12 | 1u << 20;
    y.w.hi = y.w.hi << 12 >> 12 | 1u << 20;
    for (i = 0; i < 8; i++) {
        top = i < 3 ? i : 3;
        for (k = i - top, j = top; k <= top; k++, j--)
            carry += (unsigned)x.h[j] * y.h[k];
        product.h[i] = (unsigned short)carry;
        carry >>= 16;
    }
    return (union dbl){.u = dbl_normalise(product.u[1], product.u[0], (unsigned long long)sign << 32, exponent)}.d;
}

/* Restoring division of the significands, 53 quotient bits, then rounded on what remains: 0, exactly half (the
 * remainder doubled equals the divisor), above half or below. A zero operand, divisor included, gives +0. */
double __aeabi_ddiv(double n, double d)
{
    union dbl x = {.d = n}, y = {.d = d};
    unsigned long long sign = (unsigned long long)((x.w.hi ^ y.w.hi) >> 31 << 31) << 32;
    unsigned long long numerator, divisor, quotient = 0, bit, rest;
    int exponent;

    x.w.hi = x.w.hi << 1 >> 1;
    y.w.hi = y.w.hi << 1 >> 1;
    if ((x.w.lo | x.w.hi) == 0 || (y.w.lo | y.w.hi) == 0)
        return (union dbl){.u = 0}.d;
    exponent = (int)(x.w.hi << 1 >> 21) - (int)(y.w.hi << 1 >> 21) + 0x3fd;
    numerator = (unsigned long long)(x.w.hi << 12 >> 12 | 1u << 20) << 32 | x.w.lo;
    divisor = (unsigned long long)(y.w.hi << 12 >> 12 | 1u << 20) << 32 | y.w.lo;
    if (numerator < divisor)
        numerator <<= 1;
    else
        exponent++;
    if (exponent < 0)
        return (union dbl){.u = 0}.d;
    for (bit = 1ull << 52; bit != 0; bit >>= 1) {
        if (numerator >= divisor) {
            numerator -= divisor;
            quotient |= bit;
        }
        numerator <<= 1;
    }
    if (numerator == 0)
        rest = 0;
    else if (numerator == divisor)
        rest = 1ull << 63;
    else if (numerator >= divisor)
        rest = 0xfffffffffffffffeull;
    else
        rest = 1;
    return (union dbl){.u = dbl_round(((unsigned long long)exponent << 52) + quotient + sign, rest)}.d;
}
