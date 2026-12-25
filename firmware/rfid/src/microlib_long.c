/* Arm MicroLIB's 64-bit shift and integer division helpers of the RFID image, written from the image (no Arm file).
 * Names and interfaces: Run-time ABI for the Arm Architecture (IHI 0043), "Long long functions" and "Division by
 * zero". */
#include "microlib_printf.h"

union dword {
    long long value;
    struct {
        unsigned lo, hi;
    } w;
};

long long __aeabi_llsl(long long value, int shift)
{
    union dword v = {.value = value};

    if (shift >= 32) {
        v.w.hi = lsl_register(v.w.lo, (unsigned)shift - 32u);
        v.w.lo = 0;
    } else {
        v.w.hi = lsl_register(v.w.hi, (unsigned)shift) | lsr_register(v.w.lo, 32u - (unsigned)shift);
        v.w.lo = lsl_register(v.w.lo, (unsigned)shift);
    }
    return v.value;
}

long long __aeabi_llsr(long long value, int shift)
{
    union dword v = {.value = value};

    if (shift >= 32) {
        v.w.lo = lsr_register(v.w.hi, (unsigned)shift - 32u);
        v.w.hi = 0;
    } else {
        unsigned hi = lsr_register(v.w.hi, (unsigned)shift);
        v.w.lo = lsr_register(v.w.lo, (unsigned)shift) | lsl_register(v.w.hi, 32u - (unsigned)shift);
        v.w.hi = hi;
    }
    return v.value;
}

long long __aeabi_lasr(long long value, int shift)
{
    union dword v = {.value = value};

    if (shift >= 32) {
        int sign = (int)v.w.hi >> 31;
        v.w.lo = (unsigned)asr_register((int)v.w.hi, (unsigned)shift - 32u);
        v.w.hi = (unsigned)(sign | (int)v.w.lo >> 31);
    } else {
        int hi = asr_register((int)v.w.hi, (unsigned)shift);
        v.w.lo = lsr_register(v.w.lo, (unsigned)shift) | lsl_register(v.w.hi, 32u - (unsigned)shift);
        v.w.hi = (unsigned)hi;
    }
    return v.value;
}

/* {quotient, remainder} in r0 and r1 (IHI 0043 __value_in_regs uidiv_return). By zero: the quotient __aeabi_idiv0
 * returns, which this image leaves undefined (armlink turned the call into two NOPs), and the numerator. */
unsigned long long __aeabi_uidivmod(unsigned numerator, unsigned denominator)
{
    unsigned quotient, remainder = numerator;
    int bit;

    if (denominator == 0) {
        quotient = (unsigned)__aeabi_idiv0(numerator != 0 ? -1 : 0);
        return (unsigned long long)remainder << 32 | quotient;
    }
    quotient = 0;
    for (bit = 32; bit-- > 0;)
        if (remainder >> bit >= denominator) {
            remainder -= denominator << bit;
            quotient += 1u << bit;
        }
    return (unsigned long long)remainder << 32 | quotient;
}

ulldiv_regs __aeabi_uldivmod(unsigned long long numerator, unsigned long long denominator)
{
    unsigned long long quotient = 0, remainder = numerator;
    int bit = 64;

    while (bit-- > 0)
        if (remainder >> bit >= denominator) {
            remainder -= denominator << bit;
            quotient += 1ull << bit;
        }
    return (ulldiv_regs){(unsigned)quotient, (unsigned)(quotient >> 32), (unsigned)remainder,
                         (unsigned)(remainder >> 32)};
}
