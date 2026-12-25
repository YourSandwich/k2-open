/* cfs0 app: floats as stock's code takes them: by their bits where it compares, in hundredths where it prints. */
#include "app_l3up.h"

/* Stock compares these floats by their bits as signed integers (notes/issues/cfs_firmware.md, odometer feeds). */
int32_t float_bits(float f)
{
    union {
        float f;
        int32_t i;
    } u = {.f = f};
    return u.i;
}

/* The two digits behind the point: with the value's sign, and without. */
int hundredths(float v)
{
    return (int)(v * 100.0f) % 100;
}

int hundredths_abs(float v)
{
    int all = (int)(v * 100.0f);

    if (all < 0)
        all = (int)(0u - (uint32_t)all);
    return all % 100;
}

/* a > b as clang asks for it (IHI 0043); stock's library answers in the flags, the carry clear when b < a. In assembly
 * because C can neither return nor read flags; r4 only keeps the stack aligned. */
__attribute__((naked)) int __aeabi_dcmpgt(uint64_t a, uint64_t b)
{
    __asm__("push {r4, lr}\n\t"
            "bl __aeabi_cdrcmple\n\t"
            "ite cc\n\t"
            "movcc r0, #1\n\t"
            "movcs r0, #0\n\t"
            "pop {r4, pc}");
}
