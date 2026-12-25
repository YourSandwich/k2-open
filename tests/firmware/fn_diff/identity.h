/* Identity runs, stock's image against its own copy at ours' base: when a stock value and an ours value that differ
 * stand for the same thing. Rule A: an address in each image at the same offset. Rule B: a fault outside both images
 * at ours = stock + the bases' distance, from the same instruction offset, with the same signal and si_code. */
#ifndef IDENTITY_H
#define IDENTITY_H

#include <stdint.h>

struct images {
    uint32_t stock_base, stock_size, ours_base, ours_size;
};

/* How a run faulted: the signal and its si_code, the faulting address and the faulting instruction's address. */
struct fault {
    int sig, code;
    uint32_t addr, pc;
};

static inline int in_images(const struct images *im, uint32_t v)
{
    return v - im->stock_base < im->stock_size || v - im->ours_base < im->ours_size;
}

static inline int same_offset(const struct images *im, uint32_t s, uint32_t o)
{
    return s - im->stock_base < im->stock_size && o - im->ours_base < im->ours_size &&
           s - im->stock_base == o - im->ours_base;
}

static inline int same_fault(const struct images *im, const struct fault *s, const struct fault *o)
{
    return s->sig == o->sig && s->code == o->code && same_offset(im, s->pc, o->pc) && !in_images(im, s->addr) &&
           !in_images(im, o->addr) && o->addr - s->addr == im->ours_base - im->stock_base;
}

#endif
