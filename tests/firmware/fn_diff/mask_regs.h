/* The ARMv7-M special-purpose mask registers (DDI 0403E.e B1.4.3) for call_diff: qemu-arm's A-profile CPU refuses
 * MRS and MSR to them, so they run here by the pseudocode of B5.2.2 and B5.2.3, privileged in Thread mode with no
 * exception active. */
#ifndef MASK_REGS_H
#define MASK_REGS_H

#include <stdint.h>

struct mask_regs {
    uint32_t primask, basepri, faultmask;
};

enum mask_sysm { PRIMASK = 16, BASEPRI, BASEPRI_MAX, FAULTMASK };

/* insn is the first halfword << 16 | the second. 1 when it is an exact MRS T1 or MSR T1 of SYSm 16-19 with Rd or Rn
 * neither SP nor PC, done on r (r0-r14) and m; else 0 with nothing changed. */
static inline int mask_regs_step(struct mask_regs *m, uint32_t insn, uint32_t r[15])
{
    const uint32_t hw1 = insn >> 16, sysm = insn & 0xffu;
    uint32_t n, v;

    if (sysm < PRIMASK || sysm > FAULTMASK)
        return 0;
    if (hw1 == 0xf3efu && (insn & 0xf000u) == 0x8000u) {
        n = insn >> 8 & 0xfu;
        if (n == 13 || n == 15)
            return 0;
        r[n] = sysm == PRIMASK ? m->primask : sysm == FAULTMASK ? m->faultmask : m->basepri;
        return 1;
    }
    if ((hw1 & 0xfff0u) != 0xf380u || (insn & 0xff00u) != 0x8800u)
        return 0;
    n = hw1 & 0xfu;
    if (n == 13 || n == 15)
        return 0;
    v = r[n] & 0xffu;
    switch ((enum mask_sysm)sysm) {
    case PRIMASK:
        m->primask = v & 1u;
        break;
    case BASEPRI:
        m->basepri = v;
        break;
    case BASEPRI_MAX:
        if (v != 0 && (v < m->basepri || m->basepri == 0))
            m->basepri = v;
        break;
    case FAULTMASK:
        /* written only at an execution priority above -1, and FAULTMASK = 1 is itself priority -1 (B1.5.4) */
        if (m->faultmask == 0)
            m->faultmask = v & 1u;
        break;
    }
    return 1;
}

#endif
