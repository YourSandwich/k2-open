/* mask_regs.c case by case against DDI 0403E.e B5.2.2 and B5.2.3: each read, each write rule, and the encodings it must
 * leave alone. usage: mask_regs_test   (exit 0 all pass, 1 not) */
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "mask_regs.h"

/* One instruction on the masks in, with register reg set to val before: whether it ran, reg after, the masks after. */
struct tcase {
    const char *what;
    uint32_t insn;
    struct mask_regs in;
    unsigned reg;
    uint32_t val;
    int done;
    uint32_t want;
    struct mask_regs out;
};

static const struct tcase cases[] = {
    {"mrs r3, primask", 0xf3ef8310, {1, 0x40, 1}, 3, 0xdeadbeef, 1, 1, {1, 0x40, 1}},
    {"mrs lr, basepri", 0xf3ef8e11, {0, 0xa0, 0}, 14, 7, 1, 0xa0, {0, 0xa0, 0}},
    {"mrs r0, basepri_max reads basepri", 0xf3ef8012, {0, 0x30, 1}, 0, 7, 1, 0x30, {0, 0x30, 1}},
    {"mrs r12, faultmask", 0xf3ef8c13, {0, 0x30, 1}, 12, 0, 1, 1, {0, 0x30, 1}},
    {"msr primask, r0 takes bit 0", 0xf3808810, {0, 0, 0}, 0, 3, 1, 3, {1, 0, 0}},
    {"msr primask, r5 clears", 0xf3858810, {1, 0x20, 1}, 5, 2, 1, 2, {0, 0x20, 1}},
    {"msr basepri, r1 takes 8 bits", 0xf3818811, {0, 0x40, 0}, 1, 0x1ab, 1, 0x1ab, {0, 0xab, 0}},
    {"msr basepri, r1 zero disables", 0xf3818811, {0, 0x40, 0}, 1, 0x100, 1, 0x100, {0, 0, 0}},
    {"msr basepri_max with masking off", 0xf3828812, {0, 0, 0}, 2, 0x40, 1, 0x40, {0, 0x40, 0}},
    {"msr basepri_max raising", 0xf3828812, {0, 0x40, 0}, 2, 0x20, 1, 0x20, {0, 0x20, 0}},
    {"msr basepri_max lowering is ignored", 0xf3828812, {0, 0x20, 0}, 2, 0x40, 1, 0x40, {0, 0x20, 0}},
    {"msr basepri_max equal", 0xf3828812, {1, 0x20, 0}, 2, 0x20, 1, 0x20, {1, 0x20, 0}},
    {"msr basepri_max zero is ignored", 0xf3828812, {0, 0x20, 0}, 2, 0, 1, 0, {0, 0x20, 0}},
    {"msr basepri_max zero on zero", 0xf3828812, {0, 0, 1}, 2, 0x300, 1, 0x300, {0, 0, 1}},
    {"msr basepri_max compares 8 bits, raising", 0xf3828812, {0, 0x40, 0}, 2, 0x110, 1, 0x110, {0, 0x10, 0}},
    {"msr basepri_max compares 8 bits, lowering", 0xf3828812, {0, 0x40, 0}, 2, 0x150, 1, 0x150, {0, 0x40, 0}},
    {"msr faultmask, r3 sets", 0xf3838813, {0, 0, 0}, 3, 1, 1, 1, {0, 0, 1}},
    {"msr faultmask, r3 takes bit 0", 0xf3838813, {1, 0, 0}, 3, 2, 1, 2, {1, 0, 0}},
    {"msr faultmask at priority -1 is ignored", 0xf3838813, {0, 0, 1}, 3, 0, 1, 0, {0, 0, 1}},
    {"mrs sp, primask", 0xf3ef8d10, {1, 0x40, 1}, 13, 9, 0, 9, {1, 0x40, 1}},
    {"mrs pc, primask", 0xf3ef8f10, {1, 0x40, 1}, 15, 9, 0, 9, {1, 0x40, 1}},
    {"msr primask, sp", 0xf38d8810, {0, 0x40, 0}, 13, 1, 0, 1, {0, 0x40, 0}},
    {"msr basepri, pc", 0xf38f8811, {0, 0x40, 0}, 15, 1, 0, 1, {0, 0x40, 0}},
    {"mrs r0, control", 0xf3ef8014, {1, 0x40, 1}, 0, 9, 0, 9, {1, 0x40, 1}},
    {"mrs r0, apsr", 0xf3ef8000, {1, 0x40, 1}, 0, 9, 0, 9, {1, 0x40, 1}},
    {"mrs r0, msp", 0xf3ef8008, {1, 0x40, 1}, 0, 9, 0, 9, {1, 0x40, 1}},
    {"msr basepri with mask 01", 0xf3808411, {0, 0x40, 0}, 0, 1, 0, 1, {0, 0x40, 0}},
    {"msr basepri with mask 11", 0xf3808c11, {0, 0x40, 0}, 0, 1, 0, 1, {0, 0x40, 0}},
    {"mrs with first-halfword bit 4 set", 0xf3ff8010, {1, 0x40, 1}, 0, 9, 0, 9, {1, 0x40, 1}},
    {"mrs with second-halfword bit 13 set", 0xf3efa010, {1, 0x40, 1}, 0, 9, 0, 9, {1, 0x40, 1}},
    {"msr with first-halfword bit 4 set", 0xf3908810, {0, 0x40, 0}, 0, 1, 0, 1, {0, 0x40, 0}},
    {"msr with second-halfword bit 8 set", 0xf3808910, {0, 0x40, 0}, 0, 1, 0, 1, {0, 0x40, 0}},
    {"cpsid i; bx lr", 0xb6724770, {0, 0x40, 0}, 0, 1, 0, 1, {0, 0x40, 0}},
};

int main(void)
{
    unsigned bad = 0, n = sizeof cases / sizeof cases[0];

    for (unsigned k = 0; k < n; k++) {
        const struct tcase *c = &cases[k];
        struct mask_regs m = c->in;
        uint32_t r[15];
        int others = 0, done;
        for (unsigned i = 0; i < 15; i++)
            r[i] = 0x1000u + i;
        if (c->reg < 15)
            r[c->reg] = c->val;
        done = mask_regs_step(&m, c->insn, r);
        for (unsigned i = 0; i < 15; i++)
            others |= i != c->reg && r[i] != 0x1000u + i;
        if (done != c->done || others || (c->reg < 15 && r[c->reg] != c->want) || memcmp(&m, &c->out, sizeof m)) {
            printf("FAIL %s: done %d, r%u %#" PRIx32 ", masks %" PRIu32 " %#" PRIx32 " %" PRIu32 "\n", c->what, done,
                   c->reg, c->reg < 15 ? r[c->reg] : 0u, m.primask, m.basepri, m.faultmask);
            bad++;
        }
    }
    printf("mask_regs: %u cases, %u fail\n", n, bad);
    return bad != 0;
}
