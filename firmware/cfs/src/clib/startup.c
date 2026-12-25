/* CFS main board reference: armlib's start-up and shutdown pieces as cfs0_153 runs them (0x0800316c-0x080031e3,
 * 0x08003220-0x08003253, 0x080264b0). Names from Arm's AN241 and DUI0475M where they give one; the rest are ours. GPLv3. */
#include "clib.h"

/* The region table's decompressing function: per token, literal bytes, then a zero run or a back-reference. */
void clib_decompress(const unsigned char *src, unsigned char *dst, size_t len)
{
    unsigned char *end = dst + len;

    do {
        unsigned int token = *src++;
        uint32_t lits = token & 7;
        int32_t run;

        if (lits == 0)
            lits = *src++;
        run = (int32_t)(token >> 4);
        if (run == 0)
            run = *src++;
        while (--lits != 0)
            *dst++ = *src++;
        if (token & 8) {
            const unsigned char *from = dst - *src++;

            for (run += 2; --run >= 0;)
                *dst++ = *from++;
        } else {
            while (--run >= 0)
                *dst++ = 0;
        }
    } while (dst < end);
}

/* The region table's zeroing function: words only, so len's low two bits are ignored as stock ignores them. */
void clib_zeroinit(const void *src, uint32_t *dst, size_t len)
{
    (void)src;
    for (; len >= 16; len -= 16) {
        dst[0] = 0;
        dst[1] = 0;
        dst[2] = 0;
        dst[3] = 0;
        dst += 4;
    }
    if (len & 8) {
        dst[0] = 0;
        dst[1] = 0;
        dst += 2;
    }
    if (len & 4)
        dst[0] = 0;
}

/* armcc returns struct __argc_argv in r0:r1 (value_in_regs); this build hands the heap bounds back unchanged. */
uint64_t __rt_lib_init(unsigned int heapbase, unsigned int heaptop)
{
    struct clib_locale *locale;

    _fp_init();
    _rand_init();
    locale = clib_locale_addr();
    locale->lc_ctype = _get_lc_ctype(NULL, NULL) + 1;
    locale->lc_numeric = _get_lc_numeric(NULL, NULL);
    _initio();
    return (uint64_t)heaptop << 32 | heapbase;
}

void __rt_lib_shutdown(void)
{
    clib_stdio_shutdown();
}

void clib_080264b0(void)
{
}
