/* WCH Xwchc's 16-bit loads and stores (QingKe V4F, CH32V307) for an RV32 emulator without Xwchc; that each traps
 * there (qemu-riscv32: D, Zcb and Zcmp off) is a condition a probe must show, not shown here. Encodings: LLVM 23.1.5's
 * (llvm-objdump +xwchc over every compressed halfword); xwchc_test.sh checks this decoder against them, both ways. */
#ifndef XWCHC_H
#define XWCHC_H

#include <stdint.h>

/* An unsigned offset from x[base]; loads zero-extend into x[reg], stores write x[reg]'s low size bytes. */
struct xwchc {
    unsigned store, size, reg, base, off;
};

/* 1 when h is an Xwchc load or store, with x filled; else 0 with x untouched. */
static inline int xwchc_decode(uint16_t h, struct xwchc *x)
{
    unsigned size;

    if ((h & 0x6001u) == 0x2000u) {
        size = h & 2u ? 2u : 1u;
        x->store = h >> 15;
        x->size = size;
        x->reg = 8u + (h >> 2 & 7u);
        x->base = 8u + (h >> 7 & 7u);
        x->off = (h >> 5 & 1u) << 1 | (h >> 6 & 1u) << 2 | (h >> 10 & 3u) << 3 | (h >> 12 & 1u) << (size == 1u ? 0 : 5);
        return 1;
    }
    if ((h & 0xf803u) == 0x8000u) {
        size = h & 0x20u ? 2u : 1u;
        x->store = h >> 6 & 1u;
        x->size = size;
        x->reg = 8u + (h >> 2 & 7u);
        x->base = 2u;
        x->off = (h >> 8 & 7u) << 1 | (h >> 7 & 1u) << (size == 1u ? 0 : 4);
        return 1;
    }
    return 0;
}

#endif
