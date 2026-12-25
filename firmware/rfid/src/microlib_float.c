/* RFID board reference, MicroLIB part written from the image: the single-precision helpers the delays and the SysTick
 * set-up use (0x08003144-0x0800330c). Arm's own shapes, kept: no infinity or NaN, x / 0 and any underflow give +0,
 * f2uiz drops the sign. Names: the run-time ABI's (IHI 0043); the two inner helpers are ours. GPLv3. */
#include "microlib.h"

/* (2^23 + ma)(2^23 + mb) from 16-bit partial products: the top 25 bits, a sticky bit for the rest, then rounding. */
uint32_t __aeabi_fmul(uint32_t a, uint32_t b)
{
    uint32_t sign = ((a ^ b) >> 31) << 31;
    uint32_t ma = a << 1, mb = b << 1, mid, lo, hi, product, round;
    int32_t exp;

    if (ma == 0U) {
        return 0U;
    }
    if (mb == 0U) {
        return 0U;
    }
    exp = (int32_t)((ma >> 24) + (mb >> 24));
    ma = (ma << 8) >> 9;
    mb = (mb << 8) >> 9;
    mid = (ma + mb) << 7;
    lo = ma * mb + (mid << 16);
    hi = (((ma >> 8) * (mb >> 8) + mid + ~(lo >> 16)) >> 16) + 1U + 0x4000U;
    hi <<= 16;
    exp -= 127;
    if ((lo << 16) != 0U) {
        hi += 1U;
    }
    product = (lo >> 16) | hi;
    if ((int32_t)product >= 0) {
        product <<= 1;
        exp -= 1;
    }
    round = product & 0xFFU;
    product = (((uint32_t)exp << 24) + (product >> 7) + 1U) >> 1;
    if (round == 0x80U) {
        product = (product >> 1) << 1;
    }
    if (exp < 0) {
        product = 0U;
    }
    return product | sign;
}

uint32_t __aeabi_ui2f(uint32_t u)
{
    return float_pack(u, 0U, 0U, 150);
}

/* Truncates |a|: below 1 gives 0; the sign is not looked at. */
uint32_t __aeabi_f2uiz(uint32_t a)
{
    uint32_t exp = (a << 1) >> 24;
    uint32_t mantissa = ((a << 9) >> 9) + (1U << 23);

    if ((int32_t)exp < 127) {
        return 0U;
    }
    if ((int32_t)exp <= 150) {
        return mantissa >> (150U - exp);
    }
    return lsl_register(mantissa, exp - 150U);
}

/* Restoring division of the 24-bit mantissas, one quotient bit per step; the remainder becomes the rounding code
 * float_round reads: 0 exact, 0x80000000 exactly half, 1 below half, 0xFFFFFFFE above half. */
uint32_t __aeabi_fdiv(uint32_t a, uint32_t b)
{
    uint32_t sign = ((a ^ b) >> 31) << 31;
    uint32_t abs_a = (a << 1) >> 1, abs_b = (b << 1) >> 1, ma, mb, bit, quotient, rest;
    int32_t exp;

    if (abs_a == 0U || abs_b == 0U) {
        return 0U;
    }
    exp = (int32_t)(abs_a >> 23) - (int32_t)(abs_b >> 23);
    bit = 1U << 23;
    ma = ((abs_a << 9) >> 9) + bit;
    mb = ((abs_b << 9) >> 9) + bit;
    exp += 125;
    if (ma >= mb) {
        exp += 1;
    } else {
        ma <<= 1;
    }
    if (exp < 0) {
        return 0U;
    }
    quotient = 0U;
    do {
        if (ma >= mb) {
            ma -= mb;
            quotient |= bit;
        }
        bit >>= 1;
        ma <<= 1;
    } while (bit != 0U);
    if (ma == 0U) {
        rest = 0U;
    } else if (ma == mb) {
        rest = 0x80000000U;
    } else if (ma < mb) {
        rest = 1U;
    } else {
        rest = ~1U;
    }
    return float_round(((uint32_t)exp << 23) + quotient + sign, rest);
}

/* Round to nearest, ties to even: rest's top bit says at least half, its other bits say more than half. */
uint32_t float_round(uint32_t value, uint32_t rest)
{
    if ((int32_t)rest < 0) {
        value += 1U;
        if ((rest << 1) == 0U) {
            value = (value >> 1) << 1;
        }
    }
    return value;
}

/* Normalises the 64-bit mantissa high:low (a leading one to bit 31, low's bits folded in, sticky), packs it with
 * sign and exponent, rounds. In this image only __aeabi_ui2f calls it, with low = 0. */
uint32_t float_pack(uint32_t high, uint32_t low, uint32_t sign, int32_t exp)
{
    uint32_t shift = 0U, round, value;

    if ((high >> 16) == 0U) {
        shift = 16U;
        high <<= 16;
        if (high == 0U) {
            if (low == 0U) {
                return 0U;
            }
            shift = 17U;
        }
    }
    if ((high >> 24) == 0U) {
        high <<= 8;
        shift += 8U;
    }
    if ((high >> 28) == 0U) {
        high <<= 4;
        shift += 4U;
    }
    if ((high >> 30) == 0U) {
        high <<= 2;
        shift += 2U;
    }
    if ((int32_t)high >= 0) {
        high <<= 1;
        shift += 1U;
    }
    if (low != 0U) {
        uint32_t carried = lsr_register(low, 32U - shift);

        low = lsl_register(low, shift) != 0U ? 1U : 0U;
        high |= low | carried;
    }
    round = high << 24;
    exp = exp - (int32_t)shift + 7;
    if (exp < 0) {
        return 0U;
    }
    value = ((uint32_t)exp << 23) + (high >> 8) + sign;
    if ((int32_t)round >= 0) {
        return value;
    }
    value += 1U;
    if ((round << 1) != 0U) {
        return value;
    }
    return (value >> 1) << 1;
}
