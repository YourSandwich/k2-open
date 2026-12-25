/* call_diff's fixture for __aeabi_dcmpge's ordered path: C for stock's character-to-digit helper 0x08027332, its
 * unsigned compare of the digit with the base written as a compare of the two as doubles (built with fplib.c). */
#include "clib.h"

uint32_t selftest_08027332(uint32_t c, uint32_t base)
{
    if (c < '0' + 10)
        c -= '0';
    if ((c & ~0x20u) >= 'A')
        c = (c & ~0x20u) - ('A' - 10);
    /* ui2d called by name, not a cast, keeps this a compare of two doubles, which calls __aeabi_dcmpge. */
    return __aeabi_ui2d(c) >= __aeabi_ui2d(base) ? 0xFFFFFFFFu : c;
}
