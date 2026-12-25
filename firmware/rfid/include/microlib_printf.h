/* Prototypes of the printf half of the RFID image's Arm MicroLIB (src/microlib_printf.c, microlib_double.c,
 * microlib_long.c), written from the image; names from the Run-time ABI for the Arm Architecture (IHI 0043). */
#ifndef MICROLIB_PRINTF_H
#define MICROLIB_PRINTF_H

#include <stdarg.h>

/* One instruction on the core, so inlined even under the library's -fno-inline (firmware/rfid/build.sh). */
/* The core's LSL by register: count from Rm's bottom byte, 32 or more gives 0 (Armv8-M ARM, LSL (register)). */
static inline __attribute__((always_inline)) unsigned lsl_register(unsigned value, unsigned count)
{
    count &= 0xffu;
    return count < 32 ? value << count : 0;
}

/* The core's LSR by register: count from Rm's bottom byte, 32 or more gives 0 (Armv8-M ARM, LSR (register)). */
static inline __attribute__((always_inline)) unsigned lsr_register(unsigned value, unsigned count)
{
    count &= 0xffu;
    return count < 32 ? value >> count : 0;
}

/* The core's ASR by register: count from Rm's bottom byte, 32 or more gives the sign (Armv8-M ARM, ASR (register)). */
static inline __attribute__((always_inline)) int asr_register(int value, unsigned count)
{
    count &= 0xffu;
    return count < 32 ? value >> count : value >> 31;
}

struct __FILE;

/* The digit generator's answer: its digits (not terminated), the decimal exponent of the first, how many, and the
 * mode it settled on. */
struct fp_digits_result {
    const char *digits;
    int exponent;
    int count;
    int mode;
};

/* __aeabi_uldivmod returns {quotient, remainder} in r0-r3 (IHI 0043, __value_in_regs); a 16-byte vector is the C type
 * the AAPCS returns in r0-r3. */
typedef unsigned ulldiv_regs __attribute__((vector_size(16)));

int __aeabi_idiv0(int return_value) __attribute__((weak));
long long __aeabi_llsl(long long value, int shift);
long long __aeabi_llsr(long long value, int shift);
long long __aeabi_lasr(long long value, int shift);
unsigned long long __aeabi_uidivmod(unsigned numerator, unsigned denominator);
ulldiv_regs __aeabi_uldivmod(unsigned long long numerator, unsigned long long denominator);

double __aeabi_dadd(double a, double b);
double __aeabi_dsub(double x, double y);
double __aeabi_drsub(double x, double y);
double __aeabi_dmul(double a, double b);
double __aeabi_ddiv(double n, double d);
unsigned long long __aeabi_d2ulz(double value);
int dbl_compare(double a, double b);
unsigned long long dbl_round(unsigned long long value, unsigned long long rest);
unsigned long long dbl_normalise(unsigned long long high, unsigned long long low, unsigned long long sign,
                                 int exponent);
int count_leading_zeros(unsigned value);

int fputc(int ch, struct __FILE *f);
int pad_before(int width, unsigned flags, struct __FILE *stream, int (*out)(int, struct __FILE *));
int pad_after(int width, unsigned flags, struct __FILE *stream, int (*out)(int, struct __FILE *));
void fp_digits(struct fp_digits_result *result, char *buffer, double value, int precision, int mode);
int format_core(const char *format, va_list ap, struct __FILE *stream, int (*out)(int, struct __FILE *));

#endif
