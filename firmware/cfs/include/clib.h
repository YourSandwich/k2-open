/* CFS main board reference: Arm's C library (armlib) as cfs0_153 links it, written from the image (no Arm file).
 * Names from the C standard and the Run-time ABI for the Arm Architecture (IHI 0043); the rest are ours. GPLv3. */
#ifndef CLIB_H
#define CLIB_H

#include <stddef.h>
#include <stdint.h>

/* Word access as armlib's string code does it: aligned words that may read past a string's NUL (never past its
 * word), and unaligned words, which the M4 loads natively. */
typedef uint32_t __attribute__((may_alias)) clib_word;
typedef struct {
    uint32_t v;
} __attribute__((packed, may_alias)) clib_uword;
typedef uint16_t __attribute__((may_alias)) clib_half;

/* Bit 7 of each byte lane that holds a zero; lanes above the first zero may carry false bits. */
#define CLIB_ZERO_LANES(w) (((w) - 0x01010101u) & ~(w) & 0x80808080u)

void __aeabi_memcpy(void *dest, const void *src, size_t n);
void __aeabi_memcpy4(void *dest, const void *src, size_t n);
void __aeabi_memmove(void *dest, const void *src, size_t n);
void __aeabi_memmove4(void *dest, const void *src, size_t n);
void __aeabi_memset(void *dest, size_t n, int c);
void __aeabi_memclr(void *dest, size_t n);
void __aeabi_memclr4(void *dest, size_t n);
void clib_copy_back_aligned(unsigned char *d_end, const unsigned char *s_end, size_t n);
void clib_set_words(void *dest, size_t n, uint32_t pattern);

int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strcpy(char *dst, const char *src);
char *strncpy(char *dst, const char *src, size_t n);
char *strcat(char *dst, const char *src);
char *strchr(const char *s, int c);

/* rand's state: an additive generator over 55 words, j and k its two lagged pointers into them. */
struct clib_rand_state {
    uint32_t table[55];
    uint32_t *j, *k;
};
extern struct clib_rand_state clib_rand_state;

int rand(void);
void srand(unsigned int seed);
void _rand_init(void);

/* errno's cell; __aeabi_errno_addr is the name Arm's C library ABI (CLIBABI) gives its address. */
extern int clib_errno;
int *__aeabi_errno_addr(void);
int clib_read_errno(void);
void clib_set_errno(int value);

/* strtod's core: *out = the value parsed from s; *end, when end is not NULL, the first byte not parsed. */
void clib_strtod_core(double *out, const char *s, char **end);
double atof(const char *s);

/* Run-time ABI helpers take doubles in core registers (the base procedure call standard) on a hard-float build too. */
__attribute__((pcs("aapcs"))) double __aeabi_dadd(double a, double b);
__attribute__((pcs("aapcs"))) double __aeabi_dsub(double a, double b);
__attribute__((pcs("aapcs"))) double __aeabi_f2d(float f);
__attribute__((pcs("aapcs"))) float __aeabi_d2f(double x);
long long __aeabi_llsl(long long value, int shift);
int clib_isdigit(int c);

/* fplib's float remainder (DUI0475M 3.2) and C's fmodf; clib_flt_invalid returns 0.0f / 0.0f, raising the invalid flag.
 * CLIB_EDOM is the errno value stock's fmodf stores (0x08028b36). */
__attribute__((pcs("aapcs"))) float _frem(float x, float y);
float fmodf(float x, float y);
float clib_flt_invalid(void);
#define CLIB_EDOM 1
__attribute__((pcs("aapcs"))) int __aeabi_d2iz(double x);
__attribute__((pcs("aapcs"))) unsigned int __aeabi_d2uiz(double x);
__attribute__((pcs("aapcs"))) double __aeabi_i2d(int value);
__attribute__((pcs("aapcs"))) double __aeabi_ui2d(unsigned int value);
__attribute__((pcs("aapcs"))) int __aeabi_dcmpge(double a, double b);

/* The locale block in the library space: slots in AN241's category order, this build fills ctype and numeric. */
struct clib_locale {
    const void *lc_collate;
    const unsigned char *lc_ctype;
    const void *lc_monetary;
    const void *lc_numeric;
};
extern struct clib_locale clib_locale;
struct clib_locale *clib_locale_addr(void);

/* Start-up and shutdown (AN241, DUI0475M). The region table's functions take (src, dst, len). */
void clib_decompress(const unsigned char *src, unsigned char *dst, size_t len);
void clib_zeroinit(const void *src, uint32_t *dst, size_t len);
void _fp_init(void);
const unsigned char *_get_lc_ctype(const void *ignored, const char *name);
const void *_get_lc_numeric(const void *ignored, const char *name);
void _initio(void);
void clib_stdio_shutdown(void);
uint64_t __rt_lib_init(unsigned int heapbase, unsigned int heaptop);
void __rt_lib_shutdown(void);
void clib_080264b0(void);

/* printf's conversion dispatch and the converters it tail-calls with the same three arguments. */
int clib_printf_convert(void *state, int conversion, void *args);
int clib_printf_int(void *state, int conversion, void *args);
int clib_printf_hex(void *state, int conversion, void *args);
int clib_printf_char(void *state, int conversion, void *args);
int clib_printf_str(void *state, int conversion, void *args);

#endif
