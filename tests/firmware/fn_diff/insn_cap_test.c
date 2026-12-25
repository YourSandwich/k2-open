/* insn_cap.c's cases from inside the guest, under qemu-arm -plugin insn_cap.so: bad markers refused with -EINVAL, a
 * plain getpid answered by the kernel, counts linear in the work, the cut exact, and every load and store form below
 * seen outside the guest ranges (direction, address) and unseen inside them, with digests equal and apart as they must.
 * usage: qemu-arm -plugin insn_cap.so insn_cap_test   (exit 0 pass, 1 fail) */
#include <errno.h>
#include <inttypes.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

#include "insn_cap.h"

#define BLOCK_MAX 512
#define PAGE 4096u

extern const char __start_insn_work[], __stop_insn_work[], __start_probe_code[], __stop_probe_code[];

/* Each probe takes its target in r0 and touches it with one form; run from a copy outside this binary's text, which the
 * plugin never instruments. Only caller-saved registers are written; pop and push borrow sp for the one access. */
#define PROBE(name, body)                                                                                              \
    __attribute__((naked, noinline, aligned(4), section("probe_code"))) static void name(void)                        \
    {                                                                                                                  \
        __asm__(".fpu neon\n" body "\n    bx lr\n    .align 2\n");                                                     \
    }
PROBE(p_ldr, "ldr r1, [r0]")
PROBE(p_ldr_reg, "movs r2, #0\n ldr r1, [r0, r2]")
PROBE(p_ldrb, "ldrb r1, [r0]")
PROBE(p_ldrh, "ldrh r1, [r0]")
PROBE(p_ldrsb, "ldrsb r1, [r0, #0]")
PROBE(p_ldrsh, "ldrsh r1, [r0, #0]")
PROBE(p_ldrd, "ldrd r2, r3, [r0]")
PROBE(p_ldm, "ldm r0, {r2, r3}")
PROBE(p_pop, "mov ip, sp\n mov sp, r0\n pop {r2, r3}\n mov sp, ip")
PROBE(p_literal, "ldr r1, 1f\n bx lr\n .align 2\n1: .word 0")
PROBE(p_tbb, "movs r1, #0\n tbb [r0, r1]")
PROBE(p_tbh, "movs r1, #0\n tbh [r0, r1, lsl #1]")
PROBE(p_ldrex, "ldrex r1, [r0]\n clrex")
PROBE(p_ldrexd, "ldrexd r2, r3, [r0]\n clrex")
PROBE(p_ldrt, "ldrt r1, [r0]")
PROBE(p_vldr, "vldr s0, [r0]")
PROBE(p_vldm, "vldm r0, {d0-d1}")
PROBE(p_vld1, "vld1.32 {d0}, [r0]")
PROBE(p_str, "str r1, [r0]")
PROBE(p_strb, "strb r1, [r0]")
PROBE(p_strh, "strh r1, [r0]")
PROBE(p_strd, "strd r2, r3, [r0]")
PROBE(p_stm, "stm r0, {r2, r3}")
PROBE(p_push, "mov ip, sp\n add r0, r0, #8\n mov sp, r0\n push {r2, r3}\n mov sp, ip")
PROBE(p_strex, "ldrex r1, [r0]\n strex r2, r1, [r0]")
PROBE(p_strexd, "ldrexd r2, r3, [r0]\n strexd r1, r2, r3, [r0]")
PROBE(p_strt, "strt r1, [r0]")
PROBE(p_vstr, "vstr s0, [r0]")
PROBE(p_vstm, "vstm r0, {d0-d1}")
PROBE(p_vst1, "vst1.32 {d0}, [r0]")
PROBE(p_ldr_neg, "add r0, r0, #4\n ldr r1, [r0, #-4]")
PROBE(p_ldr_post, "ldr r1, [r0], #4")
PROBE(p_ldr_pre, "ldr r1, [r0, #4]!")
PROBE(p_ldr_shift, "movs r2, #0\n ldr r1, [r0, r2, lsl #2]")
PROBE(p_ldrb_neg, "add r0, r0, #4\n ldrb r1, [r0, #-4]")
PROBE(p_ldrb_post, "ldrb r1, [r0], #1")
PROBE(p_ldrb_pre, "ldrb r1, [r0, #1]!")
PROBE(p_ldrb_reg, "movs r2, #0\n ldrb r1, [r0, r2]")
PROBE(p_ldrd_neg, "add r0, r0, #8\n ldrd r2, r3, [r0, #-8]")
PROBE(p_ldrd_post, "ldrd r2, r3, [r0], #8")
PROBE(p_ldrh_neg, "add r0, r0, #4\n ldrh r1, [r0, #-4]")
PROBE(p_ldrh_post, "ldrh r1, [r0], #2")
PROBE(p_ldrh_pre, "ldrh r1, [r0, #2]!")
PROBE(p_ldrh_reg, "movs r2, #0\n ldrh r1, [r0, r2]")
PROBE(p_ldrh_shift, "movs r2, #0\n ldrh r1, [r0, r2, lsl #1]")
PROBE(p_ldrsb_reg, "movs r2, #0\n ldrsb r1, [r0, r2]")
PROBE(p_ldrsh_reg, "movs r2, #0\n ldrsh r1, [r0, r2]")
PROBE(p_ldm_wb, "ldmia r0!, {r2, r3}")
PROBE(p_ldmdb_wb, "add r0, r0, #8\n ldmdb r0!, {r2, r3}")
PROBE(p_ldm_pc, "mov ip, sp\n mov sp, r0\n ldmia.w sp!, {r2, pc}")
PROBE(p_pop_pc, "mov ip, sp\n mov sp, r0\n pop {r2, pc}")
PROBE(p_vldr_literal, "vldr s0, 1f\n bx lr\n .align 2\n1: .word 0")
PROBE(p_vpop, "mov ip, sp\n mov sp, r0\n vpop {d0}\n mov sp, ip")
PROBE(p_str_neg, "add r0, r0, #4\n str r1, [r0, #-4]")
PROBE(p_str_post, "str r1, [r0], #4")
PROBE(p_str_pre, "str r1, [r0, #4]!")
PROBE(p_str_reg, "movs r2, #0\n str r1, [r0, r2]")
PROBE(p_str_shift, "movs r2, #0\n str r1, [r0, r2, lsl #2]")
PROBE(p_strb_neg, "add r0, r0, #4\n strb r1, [r0, #-4]")
PROBE(p_strb_post, "strb r1, [r0], #1")
PROBE(p_strb_pre, "strb r1, [r0, #1]!")
PROBE(p_strb_reg, "movs r2, #0\n strb r1, [r0, r2]")
PROBE(p_strb_shift, "movs r2, #0\n strb r1, [r0, r2, lsl #1]")
PROBE(p_strd_neg, "add r0, r0, #8\n strd r2, r3, [r0, #-8]")
PROBE(p_strd_post, "strd r2, r3, [r0], #8")
PROBE(p_strd_pre, "strd r2, r3, [r0, #8]!")
PROBE(p_strh_post, "strh r1, [r0], #2")
PROBE(p_strh_pre, "strh r1, [r0, #2]!")
PROBE(p_strh_reg, "movs r2, #0\n strh r1, [r0, r2]")
PROBE(p_stm_wb, "stmia r0!, {r2, r3}")
PROBE(p_stmdb_wb, "add r0, r0, #8\n stmdb r0!, {r2, r3}")
PROBE(p_vpush, "mov ip, sp\n add r0, r0, #8\n mov sp, r0\n vpush {d0}\n mov sp, ip")
/* Where a form that loads pc lands: the probe restores sp, then returns to probe()'s caller through its lr. */
PROBE(p_back, "mov sp, ip")

/* A form, 1 when it stores (strex and strexd load first, so a store form is judged by its store count), 1 when it
 * reads its own literal pool instead of the target. */
static const struct form {
    const char *name;
    void (*fn)(void);
    int store, literal;
} forms[] = {
    {"ldr", p_ldr, 0, 0},       {"ldr reg", p_ldr_reg, 0, 0}, {"ldrb", p_ldrb, 0, 0},     {"ldrh", p_ldrh, 0, 0},
    {"ldrsb", p_ldrsb, 0, 0},   {"ldrsh", p_ldrsh, 0, 0},     {"ldrd", p_ldrd, 0, 0},     {"ldm", p_ldm, 0, 0},
    {"pop", p_pop, 0, 0},       {"ldr literal", p_literal, 0, 1}, {"tbb", p_tbb, 0, 0},   {"tbh", p_tbh, 0, 0},
    {"ldrex", p_ldrex, 0, 0},   {"ldrexd", p_ldrexd, 0, 0},   {"ldrt", p_ldrt, 0, 0},     {"vldr", p_vldr, 0, 0},
    {"vldm", p_vldm, 0, 0},     {"vld1", p_vld1, 0, 0},       {"str", p_str, 1, 0},       {"strb", p_strb, 1, 0},
    {"strh", p_strh, 1, 0},     {"strd", p_strd, 1, 0},       {"stm", p_stm, 1, 0},       {"push", p_push, 1, 0},
    {"strex", p_strex, 1, 0},   {"strexd", p_strexd, 1, 0},   {"strt", p_strt, 1, 0},     {"vstr", p_vstr, 1, 0},
    {"vstm", p_vstm, 1, 0},     {"vst1", p_vst1, 1, 0},
    {"ldr imm-neg", p_ldr_neg, 0, 0},       {"ldr post-imm", p_ldr_post, 0, 0},     {"ldr pre-wb", p_ldr_pre, 0, 0},
    {"ldr reg-shift", p_ldr_shift, 0, 0},   {"ldrb imm-neg", p_ldrb_neg, 0, 0},     {"ldrb post-imm", p_ldrb_post, 0, 0},
    {"ldrb pre-wb", p_ldrb_pre, 0, 0},      {"ldrb reg", p_ldrb_reg, 0, 0},         {"ldrd imm-neg", p_ldrd_neg, 0, 0},
    {"ldrd post-imm", p_ldrd_post, 0, 0},   {"ldrh imm-neg", p_ldrh_neg, 0, 0},     {"ldrh post-imm", p_ldrh_post, 0, 0},
    {"ldrh pre-wb", p_ldrh_pre, 0, 0},      {"ldrh reg", p_ldrh_reg, 0, 0},         {"ldrh reg-shift", p_ldrh_shift, 0, 0},
    {"ldrsb reg", p_ldrsb_reg, 0, 0},       {"ldrsh reg", p_ldrsh_reg, 0, 0},       {"ldmia wb", p_ldm_wb, 0, 0},
    {"ldmdb wb", p_ldmdb_wb, 0, 0},         {"ldmia wb {pc}", p_ldm_pc, 0, 0},      {"pop {pc}", p_pop_pc, 0, 0},
    {"vldr literal", p_vldr_literal, 0, 1}, {"vpop", p_vpop, 0, 0},                 {"str imm-neg", p_str_neg, 1, 0},
    {"str post-imm", p_str_post, 1, 0},     {"str pre-wb", p_str_pre, 1, 0},        {"str reg", p_str_reg, 1, 0},
    {"str reg-shift", p_str_shift, 1, 0},   {"strb imm-neg", p_strb_neg, 1, 0},     {"strb post-imm", p_strb_post, 1, 0},
    {"strb pre-wb", p_strb_pre, 1, 0},      {"strb reg", p_strb_reg, 1, 0},         {"strb reg-shift", p_strb_shift, 1, 0},
    {"strd imm-neg", p_strd_neg, 1, 0},     {"strd post-imm", p_strd_post, 1, 0},   {"strd pre-wb", p_strd_pre, 1, 0},
    {"strh post-imm", p_strh_post, 1, 0},   {"strh pre-wb", p_strh_pre, 1, 0},      {"strh reg", p_strh_reg, 1, 0},
    {"stmia wb", p_stm_wb, 1, 0},           {"stmdb wb", p_stmdb_wb, 1, 0},         {"vpush", p_vpush, 1, 0},
};

/* What the plugin answered for one probed run; ok 0 when a marker failed. */
struct seen {
    int ok;
    long total, loads, stores, kind;
    uint32_t addr;
    uint16_t digest[16];
};

static uint8_t *code;

static unsigned cases, failed;
static sigjmp_buf cut_env;
static volatile uint32_t sink;

__attribute__((noinline, section("insn_work"))) static void work(uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        sink += i;
}

static long mark(uint32_t m, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    errno = 0;
    return syscall(SYS_getpid, m, a, b, c, d);
}

static void check(int ok, const char *what, long got)
{
    cases++;
    if (!ok) {
        failed++;
        printf("FAIL %s: got %ld\n", what, got);
    }
}

static void refused(long r, const char *what)
{
    check(r == -1 && errno == EINVAL, what, r);
}

static void equal(long got, long want, const char *what)
{
    check(got == want, what, got);
}

static void on_cut(int sig)
{
    (void)sig;
    siglongjmp(cut_env, 1);
}

static long access_field(uint32_t what, uint32_t i)
{
    return mark(MARK_ACCESS, what, i, 0, 0);
}

/* One armed run of form f's copy on target, and the plugin's answers about its accesses outside the guest. */
static struct seen probe(const struct form *f, volatile void *target)
{
    uintptr_t off = ((uintptr_t)f->fn & ~(uintptr_t)1) - (uintptr_t)__start_probe_code;
    uintptr_t back = ((uintptr_t)p_back & ~(uintptr_t)1) - (uintptr_t)__start_probe_code;
    void (*fn)(volatile void *) = (void (*)(volatile void *))((uintptr_t)code + off + 1u);
    struct seen s = {0};
    /* A form that loads pc takes it from the target's second word: stored before arming, so never counted. */
    ((volatile uint32_t *)target)[1] = (uint32_t)((uintptr_t)code + back + 1u);
    if (mark(MARK_ARM, BUDGET_MAX, 0, 0, 0) != (long)MARK_ACK)
        return s;
    fn(target);
    if (mark(MARK_DISARM, 0, 0, 0, 0) < 0)
        return s;
    s.total = access_field(ACC_TOTAL, 0);
    s.loads = access_field(ACC_LOADS, 0);
    s.stores = access_field(ACC_STORES, 0);
    long lo = s.total > 0 ? access_field(ACC_ADDR_LO, 0) : 0, hi = s.total > 0 ? access_field(ACC_ADDR_HI, 0) : 0;
    s.kind = s.total > 0 ? access_field(ACC_KIND, 0) : 0;
    s.addr = (uint32_t)hi << 16 | (uint32_t)lo;
    s.ok = s.total >= 0 && s.loads >= 0 && s.stores >= 0 && lo >= 0 && hi >= 0 && s.kind >= 0;
    for (uint32_t i = 0; i < 16 && s.ok; i++) {
        long w = access_field(ACC_DIGEST, i);
        s.ok = w >= 0;
        s.digest[i] = (uint16_t)w;
    }
    return s;
}

/* The forms, each outside the guest ranges (seen, in its direction, first access in its target) and inside them
 * (unseen); then digests: one run twice equal, the same run 4 bytes over apart. */
static void forms_cases(uint8_t *outside, uint8_t *inside)
{
    const size_t nforms = sizeof forms / sizeof forms[0];
    for (size_t i = 0; i < nforms; i++) {
        const struct form *f = &forms[i];
        struct seen s = probe(f, outside);
        uint32_t lo = f->literal ? (uint32_t)(uintptr_t)code : (uint32_t)(uintptr_t)outside;
        uint32_t span = f->literal ? (uint32_t)(__stop_probe_code - __start_probe_code) : 16u;
        int dir = f->store ? s.stores >= 1 : s.loads >= 1 && s.stores == 0;
        long size = s.kind & 0xff;
        printf("form %s: loads %ld stores %ld, first at +%" PRId32 " size %ld %s\n", f->name, s.loads, s.stores,
               (int32_t)(s.addr - lo), size, s.kind >> 8 ? "store" : "load");
        check(s.ok && dir && s.addr - lo < span && (size == 1 || size == 2 || size == 4 || size == 8 || size == 16),
              f->name, s.total);
        if (f->literal)
            continue;
        s = probe(f, inside);
        check(s.ok && s.total == 0, "a form inside a guest range is not folded", s.total);
    }
    struct seen a = probe(&forms[0], outside), b = probe(&forms[0], outside), c = probe(&forms[0], outside + 4);
    check(a.ok && b.ok && memcmp(a.digest, b.digest, sizeof a.digest) == 0, "one run twice: equal digests", a.total);
    check(a.ok && c.ok && memcmp(a.digest, c.digest, sizeof a.digest) != 0, "4 bytes over: digests apart", c.total);
}

/* The work's count under a budget, or -1 when the plugin cut it. */
static long counted(uint32_t budget, uint32_t n)
{
    long r = mark(MARK_ARM, budget, 0, 0, 0);
    if (r != (long)MARK_ACK)
        return -2;
    if (sigsetjmp(cut_env, 1) != 0) {
        mark(MARK_DISARM, 0, 0, 0, 0);
        return -1;
    }
    work(n);
    return mark(MARK_DISARM, 0, 0, 0, 0);
}

int main(void)
{
    const uint32_t lo = (uint32_t)(uintptr_t)__start_insn_work, hi = (uint32_t)(uintptr_t)__stop_insn_work;
    long pid = syscall(SYS_getpid), r;

    if (signal(SIGVTALRM, on_cut) == SIG_ERR)
        return 1;
    check(pid > 0 && mark(0, 0, 0, 0, 0) == pid, "a plain getpid reaches the kernel", pid);
    check(mark(MARK_FAMILY ^ 0x10000u, 0, 0, 0, 0) == pid, "a word outside the family is no marker", pid);
    refused(mark(MARK_ARM, 100, 0, 0, 0), "ARM before IMAGES");
    refused(mark(MARK_DISARM, 0, 0, 0, 0), "DISARM before ARM");
    refused(mark(MARK_FAMILY | 7u, 0, 0, 0, 0), "an unknown marker");
    refused(mark(MARK_ACK, 0, 0, 0, 0), "the answer word as a marker");
    refused(mark(MARK_IMAGES, hi, lo, lo, hi), "IMAGES with an empty first range");
    refused(mark(MARK_IMAGES, lo, hi, hi, hi), "IMAGES with an empty second range");
    equal(mark(MARK_IMAGES, lo, hi, lo, hi), (long)MARK_ACK, "IMAGES acknowledged");
    refused(mark(MARK_IMAGES, lo, hi, lo, hi), "IMAGES twice");
    refused(mark(MARK_ARM, 0, 0, 0, 0), "ARM 0");
    refused(mark(MARK_ARM, BUDGET_MAX + 1u, 0, 0, 0), "ARM past BUDGET_MAX");
    equal(mark(MARK_ARM, BUDGET_MAX, 0, 0, 0), (long)MARK_ACK, "ARM at BUDGET_MAX acknowledged");
    refused(mark(MARK_ARM, 100, 0, 0, 0), "ARM while armed");
    equal(mark(MARK_DISARM, 0, 0, 0, 0), 0, "DISARM with no counted code run answers 0");

    long c1 = counted(BUDGET_MAX, 1), c100 = counted(BUDGET_MAX, 100), c200 = counted(BUDGET_MAX, 200);
    check(c1 > 0 && c100 > c1, "work(1) and work(100) counted", c100);
    equal(counted(BUDGET_MAX, 100), c100, "the same work counts the same");
    equal(counted(BUDGET_MAX, 300) - c200, c200 - c100, "the count is linear in the work");
    equal(counted((uint32_t)c100 + 1u, 100), c100, "a budget one past the work does not cut it");
    equal(counted((uint32_t)c100, 100), -1, "a budget equal to the work cuts it");
    uint32_t mid = (uint32_t)(c1 + c100) / 2u;
    check(counted(mid, 100) == -1, "a budget mid-loop cuts it", mid);
    if (mark(MARK_ARM, mid, 0, 0, 0) == (long)MARK_ACK && sigsetjmp(cut_env, 1) == 0) {
        work(100);
        check(0, "the mid-loop cut came", mid);
        mark(MARK_DISARM, 0, 0, 0, 0);
    } else {
        r = mark(MARK_DISARM, 0, 0, 0, 0);
        check(r >= (long)mid && r < (long)mid + BLOCK_MAX, "the cut lands within a block of the budget", r);
    }

    const size_t ncode = (size_t)(__stop_probe_code - __start_probe_code);
    uint8_t *outside = mmap(NULL, PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    uint8_t *inside = mmap(NULL, PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    code = mmap(NULL, PAGE, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    if (outside == MAP_FAILED || inside == MAP_FAILED || code == MAP_FAILED || ncode > PAGE) {
        printf("insn_cap_test: no pages for the forms (code %zu bytes)\n", ncode);
        return 1;
    }
    memcpy(code, __start_probe_code, ncode);
    if (mprotect(code, PAGE, PROT_READ | PROT_EXEC) != 0)
        return 1;
    const uint32_t in_lo = (uint32_t)(uintptr_t)inside;
    refused(mark(MARK_GUEST, in_lo, in_lo, 0, 0), "GUEST with an empty range");
    if (mark(MARK_ARM, BUDGET_MAX, 0, 0, 0) == (long)MARK_ACK) {
        refused(mark(MARK_GUEST, in_lo, in_lo + PAGE, 0, 0), "GUEST while armed");
        refused(access_field(ACC_TOTAL, 0), "ACCESS while armed");
        mark(MARK_DISARM, 0, 0, 0, 0);
    }
    equal(mark(MARK_GUEST, in_lo, in_lo + PAGE, 0, 0), (long)MARK_ACK, "GUEST acknowledged");
    long more = 0;
    for (uint32_t i = 1; i < NGUEST; i++)
        more |= mark(MARK_GUEST, 2 * i, 2 * i + 1, 0, 0) != (long)MARK_ACK;
    equal(more, 0, "GUEST up to NGUEST acknowledged");
    refused(mark(MARK_GUEST, 2 * NGUEST, 2 * NGUEST + 1, 0, 0), "GUEST past NGUEST");
    refused(access_field(99, 0), "ACCESS of an unknown field");
    refused(access_field(ACC_DIGEST, 16), "ACCESS past the digest");
    refused(access_field(ACC_ADDR_LO, 0), "ACCESS of a first access the last run did not make");
    forms_cases(outside, inside);
    printf("insn_cap_test: %u cases, %u fail\n", cases, failed);
    return failed != 0;
}
