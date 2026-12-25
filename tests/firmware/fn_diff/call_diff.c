/* Data-driven per-function differential under qemu-arm with the insn_cap plugin: stock's code and ours run on the same
 * arguments, RAM, peripheral windows and callee returns, by each function's spec row (args, result, fills, stubs).
 * usage: call_diff <stock image> <ours image> <spec file> [--first-mismatch] [--map FILE] [--identity]
 * (exit 0 equal, 1 not, 2 setup or fewer rows judged than given, none included); --identity: ours is stock's image at
 * ours' base (identity.h's rules apply). */
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <setjmp.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <ucontext.h>
#include <unistd.h>

#include "call_diff.h"
#include "fn_map.h"
#include "identity.h"
#include "insn_cap.h"
#include "mask_regs.h"
#include "sha256.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define NSTUB 32u
#define STUB_SIZE 12u
#define NARG 8u
#define NCHOICE 8u
#define NSTACK 8u
#define NFILL 24u
#define NRET 8u
#define NCALL 64u
#define MEM 16u
#define STR_CAP 256u
#define FMT_CAP 128u
#define BLOCK 0x100u
#define NBLOCK 16u
#define NWIN 4u
#define NROW 1024u
#define NMAP 4096u
#define LINE 2048u
#define SHOWN 5u
#define HANG_CAP 4u
#define STOCK_BUDGET (1u << 24)
#define OURS_FACTOR 16u
#define OURS_FLOOR 4096u
#define CASE_WALL_S 600
#define STACK_MARGIN 0x100000u
#define RUN_STACK 0x10000u
#define ALT_STACK 0x10000u
#define NSEAL 32u
#define TAG 0xfffffff0u
/* The run region, where no window, no qemu-user map and (layout_scan.py) no image word or fill value within 1 MiB lies,
 * mapped there or refused: the progress page, the seal table (read-only from find_seals on), the run page, a guard page
 * and the recorder's stack. Plain numbers: call_vfp's assembly and layout_scan.py read them too. */
#define REGION 0xc6980000
#define CTL_PAGE 0xc6981000
#define RUN_PAGE 0xc6982000
#define REC_LO 0xc6984000
#define REC_TOP 0xc6994000

_Static_assert(CTL_PAGE == REGION + PAGE && RUN_PAGE == CTL_PAGE + PAGE && REC_LO == RUN_PAGE + 2 * PAGE &&
               REC_TOP == REC_LO + 0x10000, "the run region's layout");
_Static_assert(RUN_STACK == 0x10000u, "call_vfp clears and enters a 64 KiB run stack");
_Static_assert(NSEAL <= 32u, "seal masks are 32 bits");
_Static_assert(OURS_FACTOR * STOCK_BUDGET <= BUDGET_MAX, "every run's budget is one insn_cap takes");
_Static_assert(3u + NWIN <= NGUEST, "both images, every window and the run stack are guest ranges insn_cap takes");

enum status { RETURNED, FAULTED, HUNG, ENDED };
enum where { CORE, VFP, STACK };
enum class { OTHER, WINDOW, IMAGE, ON_STACK };

struct in {
    uint32_t r[4];
    uint32_t s[16];
    uint32_t stack[NSTACK];
    uint32_t callee;
    struct mask_regs masks;
};

struct out {
    uint32_t r[4];
    uint32_t apsr;
    uint32_t s[16];
};

_Static_assert(offsetof(struct in, s) == 16 && offsetof(struct in, stack) == 80 && offsetof(struct in, callee) == 112,
               "call_vfp's struct in offsets");
_Static_assert(offsetof(struct out, s) == 20, "call_vfp's struct out offsets");

struct slot {
    enum where where;
    unsigned at, words;
};

struct choice {
    uint32_t lo, hi;
};

/* An out-write: after the call, len bytes through argument arg's pointer, or with via set through the pointer that lies
 * via - 1 words into what it points to: a value drawn from vals, or bytes. */
struct outw {
    uint8_t arg, len, nvals, via;
    uint8_t bytes[16];
    struct choice vals[NCHOICE];
};

/* A callee recorder: its trapped entries in stock and in ours (0 for none: an indirect target), the letters it logs
 * (plen: each p(N)'s bytes, 0 for MEM), return registers, returns given in turn or drawn per call (random without
 * either), pointer out-writes, and add_at: the RAM word argument 0 is added to after each call (0 for none). */
struct stub {
    uint32_t at[2];
    char args[NARG + 1];
    uint8_t plen[NARG];
    char ret;
    uint64_t rets[NRET];
    unsigned nrets, ndraw, nout, last;
    uint32_t add_at;
    struct choice draw[NCHOICE];
    struct outw out[2];
};

/* A stub's state while its row runs: the bytes its traps replaced, and its calls so far in this run. */
struct stub_live {
    uint8_t saved[2][8];
    unsigned calls;
};

struct fill {
    char op;
    uint32_t at, n, v;
};

struct row {
    char name[64];
    uint32_t key, stock, ours;
    char args[NARG + 1];
    char ret;
    struct choice choices[NARG][NCHOICE];
    unsigned nchoices[NARG];
    struct fill fills[NFILL];
    unsigned nfills, nstubs;
    unsigned argstub[NARG];
    struct stub stubs[NSTUB];
};

struct call {
    uint32_t k, n, unwritten, open;
    uint32_t v[2 * NARG];
    uint8_t mem[NARG][STR_CAP];
};

/* A run's accesses outside the guest's memory as insn_cap folded them: counts, SHA-256 digest (16-bit words), the
 * first NFIRST (address; size | 0x100 for a store); read 1 once insn_cap answered every field. */
struct harness {
    uint32_t loads, stores, nfirst, read;
    uint16_t digest[16];
    struct {
        uint32_t addr, kind;
    } first[NFIRST];
};

struct outcome {
    enum status status;
    int sig;
    uint32_t addr;
    struct fault fault;
    struct out o;
    struct mask_regs masks;
    struct harness h;
    unsigned ncalls, fmt_alone;
    unsigned ntail, str_cut; /* calls past NCALL folded into tail; string arguments cut at STR_CAP */
    struct sha256 tail;
    struct call calls[NCALL];
};

struct win {
    uint8_t *p, *before, *stock;
    uint32_t base, size;
};

/* Shared by the parent and a row's child: the case and the run in progress, and the row's counts so far; fhung: the
 * mismatches where ours alone hung; worst_*: the largest ours/stock instruction count ratio and its case; h*: the cases
 * compared, those with both runs' accesses read, and each side's accesses outside the guest. */
struct progress {
    unsigned k, in_ours, fbad, fhung, faults, hangs, calls, fmt_alone, done, hgiven, hjudged;
    uint32_t worst_n, worst_c, worst_k;
    uint64_t hloads[2], hstores[2];
    unsigned calls_ours, fmt_alone_ours, str_cut[2], tail_cases; /* [0] stock's runs, [1] ours' */
    uint64_t tail_given[2], tail_taken[2];
};
_Static_assert(sizeof(struct progress) <= PAGE, "a row's progress fits the shared page map_region maps");

/* One function's entry or one data object's start in each image, from the map file (--map): a stored address of
 * either is that function or object. A function's entry is kept without its Thumb bit, an object's as it is. */
struct fpair {
    uint32_t stock, ours;
    int data;
};

/* A piece of the harness's own writable memory a run seals, and its protection otherwise. */
struct seal {
    uint32_t lo, hi;
    int prot;
};

/* The harness's state, on pages of its own: read-only from guard() on and no-access while a function runs, so that a
 * wild load or store of stock's or ours' (a random pointer, a stack pointer loaded from random RAM) faults instead. */
struct state {
    struct win wins[NWIN];
    size_t nwins;
    struct outcome *outs;
    uint32_t ours_size, run_top;
    const struct row *cur_row;
    struct progress *prog;
    const struct fpair *by_ours, *by_stock;
    size_t nmap;
    struct images im;
    int identity, show_seals;
    uint8_t *alt;
    sigjmp_buf run_env;
} __attribute__((aligned(PAGE)));

/* The seal table, which harness code reads while a run has made the rest of its memory no-access. */
struct ctl {
    struct seal seals[NSEAL];
    size_t nseals;
    uint32_t all_seals, rec_seals;
};

/* What harness code reads before it lifts a seal, and call_vfp's frame and copy of the case: the same bytes in stock's
 * run and in ours', which a wild load of either can read. */
struct runpage {
    volatile uint32_t flag;
    volatile sig_atomic_t in_run;
    uint32_t sp, top;
    struct in in;
};

_Static_assert(sizeof(struct ctl) <= PAGE && sizeof(struct runpage) <= PAGE, "the seal table and run page fit a page");
_Static_assert(offsetof(struct runpage, sp) == 8 && offsetof(struct runpage, top) == 12 &&
               offsetof(struct runpage, in) == 16, "call_vfp's run page offsets");

/* the region's fixed pages, mapped by map_region() before any use */
#define CTL ((struct ctl *)CTL_PAGE)
#define RUN ((struct runpage *)RUN_PAGE)

static struct state hs;
static uint32_t rng, rng_run;
static struct stub_live live[NSTUB];
static struct outcome run_out;
#define OUTS_SIZE ((2 * sizeof(struct outcome) + PAGE - 1) & ~(size_t)(PAGE - 1))
static volatile sig_atomic_t harness_fault, ended_stub;
static volatile sig_atomic_t fault_sig, fault_code;
static volatile uintptr_t fault_addr, fault_pc;

void call_vfp(uint32_t entry, struct out *out, uint32_t run_top);
void seal_run(void);
void unseal_run(void);
static int seal(int on, uint32_t which);
static void die_sealed(void);
void rec_stubs(void);
extern const char rec_stubs_end[];
void recorder(uint32_t k, uint32_t *s, uint32_t *r, uint32_t *stack);
static uint32_t choice_value(const struct choice *c, unsigned n, uint32_t *s);
static int writable(uint32_t at, uint32_t n);

#define STR_(x) #x
#define STR(x) STR_(x)

/* call_vfp: r0-r3, 8 stack words, s0-s15 in (the run page's copy), r4-r11 and d8-d15 the case value, FPSCR 0, on the
 * run stack zeroed after the seal, the entry in r8, not in memory; r0-r3, APSR, s0-s15 out. A stub keeps r0-r3, r12, lr
 * past recorder(), run on its own stack, but its results: stock keeps r2/r3 over leaves (0x0802395e, bl 0x08023954). */
__asm__(".text\n"
        ".syntax unified\n"
        ".thumb\n"
        ".fpu vfpv3-d16\n"
        ".set run_page, " STR(RUN_PAGE) "\n"
        ".set rec_top, " STR(REC_TOP) "\n"
        ".global call_vfp\n"
        ".type call_vfp, %function\n"
        ".thumb_func\n"
        "call_vfp:\n"
        "    push {r1, r4, r5, r6, r7, r8, r9, r10, r11, lr}\n"
        "    vpush {d8-d15}\n"
        "    movw ip, #:lower16:run_page\n"
        "    movt ip, #:upper16:run_page\n"
        "    str sp, [ip, #8]\n"
        "    str r2, [ip, #12]\n"
        "    mov r8, r0\n"
        "    sub r3, r2, #32\n"
        "    mov sp, r3\n"
        "    bl seal_run\n"
        "    movw ip, #:lower16:run_page\n"
        "    movt ip, #:upper16:run_page\n"
        "    ldr r3, [ip, #12]\n"
        "    sub r7, r3, #65536\n"
        "    movs r0, #0\n"
        "1:  str r0, [r3, #-4]!\n"
        "    cmp r3, r7\n"
        "    bne 1b\n"
        "    add r3, r7, #65536\n"
        "    subs r3, #32\n"
        "    mov sp, r3\n"
        "    add r7, ip, #96\n"
        "    ldm r7!, {r0, r1, r2, r3}\n"
        "    mov r4, sp\n"
        "    stm r4!, {r0, r1, r2, r3}\n"
        "    ldm r7, {r0, r1, r2, r3}\n"
        "    stm r4, {r0, r1, r2, r3}\n"
        "    movs r7, #0\n"
        "    vmsr fpscr, r7\n"
        "    add r7, ip, #32\n"
        "    vldm r7, {s0-s15}\n"
        "    add r7, ip, #16\n"
        "    ldm r7, {r0, r1, r2, r3}\n"
        "    ldr r4, [ip, #128]\n"
        "    mov ip, r8\n"
        "    mov r5, r4\n"
        "    mov r6, r4\n"
        "    mov r7, r4\n"
        "    mov r8, r4\n"
        "    mov r9, r4\n"
        "    mov r10, r4\n"
        "    mov r11, r4\n"
        "    vmov d8, r4, r4\n"
        "    vmov d9, r4, r4\n"
        "    vmov d10, r4, r4\n"
        "    vmov d11, r4, r4\n"
        "    vmov d12, r4, r4\n"
        "    vmov d13, r4, r4\n"
        "    vmov d14, r4, r4\n"
        "    vmov d15, r4, r4\n"
        "    blx ip\n"
        "    mrs r4, apsr\n"
        "    movw r5, #:lower16:run_page\n"
        "    movt r5, #:upper16:run_page\n"
        "    ldr ip, [r5, #12]\n"
        "    mov sp, ip\n"
        "    push {r0, r1, r2, r3}\n"
        "    bl unseal_run\n"
        "    pop {r0, r1, r2, r3}\n"
        "    ldr r5, [r5, #8]\n"
        "    mov sp, r5\n"
        "    ldr r5, [sp, #64]\n"
        "    movs r7, #0\n"
        "    vmsr fpscr, r7\n"
        "    stm r5!, {r0, r1, r2, r3, r4}\n"
        "    vstm r5, {s0-s15}\n"
        "    vpop {d8-d15}\n"
        "    pop {r1, r4, r5, r6, r7, r8, r9, r10, r11, pc}\n"
        ".balign 4\n"
        ".global rec_stubs\n"
        ".type rec_stubs, %function\n"
        ".thumb_func\n"
        "rec_stubs:\n"
        ".irp k, 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31\n"
        "    stmdb sp!, {r0, r1, r2, r3, ip, lr}\n"
        "    movw r0, #\\k\n"
        "    b.w rec_entry\n"
        ".endr\n"
        ".global rec_stubs_end\n"
        "rec_stubs_end:\n"
        ".thumb_func\n"
        "rec_entry:\n"
        "    vpush {s0-s15}\n"
        "    mov r1, sp\n"
        "    add r2, sp, #64\n"
        "    add r3, sp, #88\n"
        "    push {r4, r5}\n"
        "    mov r4, sp\n"
        "    movw ip, #:lower16:rec_top\n"
        "    movt ip, #:upper16:rec_top\n"
        "    mov sp, ip\n"
        "    bl recorder\n"
        "    mov sp, r4\n"
        "    pop {r4, r5}\n"
        "    vpop {s0-s15}\n"
        "    ldmia sp!, {r0, r1, r2, r3, ip, lr}\n"
        "    bx lr\n");

static uint32_t stub_addr(unsigned k)
{
    return (uint32_t)(((uintptr_t)rec_stubs & ~(uintptr_t)1) + STUB_SIZE * k) | 1u;
}

static uint32_t xorshift(uint32_t *s)
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return *s;
}

/* A word as code tests it: small, an edge of a type, a byte, or any value, a quarter each. */
static uint32_t word_value(uint32_t *s)
{
    static const uint32_t edges[] = {0,      1,       2,       3,          0x7f,       0x80,       0xff,      0x100,
                                     0x7fff, 0x8000,  0xffff,  0x10000,    0x7fffffff, 0x80000000, 0xfffffffe, 0xffffffff};
    switch (xorshift(s) % 4u) {
    case 0:
        return xorshift(s) % 16u;
    case 1:
        return edges[xorshift(s) % COUNT(edges)];
    case 2:
        return xorshift(s) % 256u;
    default:
        return xorshift(s);
    }
}

static uint32_t float_value(uint32_t *s)
{
    static const uint32_t edges[] = {0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x3f000000, 0x40000000,
                                     0x42c80000, 0x447a0000, 0x3dcccccd, 0x00000001, 0x00800000, 0x7f7fffff,
                                     0x7f800000, 0xff800000, 0x7fc00000};
    uint32_t sign, exp, u;
    float f;

    switch (xorshift(s) % 3u) {
    case 0:
        return edges[xorshift(s) % COUNT(edges)];
    case 1:
        f = (float)((int32_t)(xorshift(s) % 2001u) - 1000);
        f /= (float)(1u << (xorshift(s) % 8u));
        memcpy(&u, &f, sizeof u);
        return u;
    default:
        sign = (xorshift(s) & 1u) << 31;
        exp = 117u + xorshift(s) % 21u;
        return sign | exp << 23 | (xorshift(s) & 0x7fffffu);
    }
}

static uint64_t double_value(uint32_t *s)
{
    static const uint64_t edges[] = {0, 0x8000000000000000ull, 0x3ff0000000000000ull, 0xbff0000000000000ull,
                                     0x3fe0000000000000ull, 0x4059000000000000ull, 0x7ff0000000000000ull,
                                     0xfff0000000000000ull, 0x7ff8000000000000ull, 1, 0x7fefffffffffffffull};
    uint64_t sign, exp, hi, u;
    double d;

    switch (xorshift(s) % 3u) {
    case 0:
        return edges[xorshift(s) % COUNT(edges)];
    case 1:
        d = (double)((int32_t)(xorshift(s) % 2001u) - 1000);
        d /= (double)(1u << (xorshift(s) % 8u));
        memcpy(&u, &d, sizeof u);
        return u;
    default:
        sign = (uint64_t)(xorshift(s) & 1u) << 63;
        exp = 1013u + xorshift(s) % 21u;
        hi = xorshift(s) & 0xfffffu;
        return sign | exp << 52 | hi << 32 | xorshift(s);
    }
}

/* AAPCS with the VFP variant: core words in r0-r3 then the stack, 64-bit ones in even pairs; singles back-fill s0-s15,
 * doubles take even pairs, and once a VFP argument went to the stack no VFP register is used. -1: not placeable. */
static int place(const char *spec, struct slot *slots, size_t max)
{
    unsigned ncrn = 0, nsaa = 0, sfree = 0xffffu;
    int vfp_stacked = 0;
    size_t n = 0;

    for (const char *c = spec; *c; c++, n++) {
        unsigned w = *c == 'l' || *c == 'd' ? 2u : 1u;
        if (n == max)
            return -1;
        struct slot *s = &slots[n];
        if (*c == 'f' || *c == 'd') {
            unsigned mask = w == 1u ? 1u : 3u, at = 16;
            for (unsigned j = 0; !vfp_stacked && j < 16 && at == 16; j += w)
                if ((sfree >> j & mask) == mask)
                    at = j;
            if (at < 16) {
                sfree &= ~(mask << at);
                *s = (struct slot){VFP, at, w};
                continue;
            }
            vfp_stacked = 1;
        } else {
            ncrn = (ncrn + w - 1u) & ~(w - 1u);
            if (ncrn + w <= 4u) {
                *s = (struct slot){CORE, ncrn, w};
                ncrn += w;
                continue;
            }
            ncrn = 4;
        }
        nsaa = (nsaa + w - 1u) & ~(w - 1u);
        if (nsaa + w > NSTACK)
            return -1;
        *s = (struct slot){STACK, nsaa, w};
        nsaa += w;
    }
    return (int)n;
}

static uint32_t *slot_word(const struct slot *sl, unsigned i, uint32_t *r, uint32_t *s, uint32_t *stack)
{
    return sl->where == CORE ? &r[sl->at + i] : sl->where == VFP ? &s[sl->at + i] : &stack[sl->at + i];
}

static enum class classify(uint32_t v, uint32_t *avail)
{
    for (size_t i = 0; i < hs.nwins; i++)
        if (v - hs.wins[i].base < hs.wins[i].size) {
            *avail = hs.wins[i].base + hs.wins[i].size - v;
            return WINDOW;
        }
    if (v - cboard.stock_base < cboard.stock_size) {
        *avail = cboard.stock_base + cboard.stock_size - v;
        return IMAGE;
    }
    if (v - cboard.ours_base < hs.ours_size) {
        *avail = cboard.ours_base + hs.ours_size - v;
        return IMAGE;
    }
    if (hs.run_top - v - 1u < RUN_STACK) {
        *avail = hs.run_top - v;
        return ON_STACK;
    }
    *avail = 0;
    return OTHER;
}

static int ours_cmp(const void *a, const void *b)
{
    uint32_t x = ((const struct fpair *)a)->ours, y = ((const struct fpair *)b)->ours;

    return (x > y) - (x < y);
}

static int stock_cmp(const void *a, const void *b)
{
    uint32_t x = ((const struct fpair *)a)->stock, y = ((const struct fpair *)b)->stock;

    return (x > y) - (x < y);
}

/* Stock's address when v is a mapped one in either image: a data object's start exactly, a function's entry with v's
 * Thumb bit; else 0. A data object never matches v without its bit 0. */
static uint32_t map_stock(uint32_t v)
{
    const struct fpair exact = {v, v, 0}, entry = {v & ~1u, v & ~1u, 0}, *p;

    if (!hs.nmap)
        return 0;
    if ((p = bsearch(&exact, hs.by_ours, hs.nmap, sizeof exact, ours_cmp)) && p->data)
        return p->stock;
    if ((p = bsearch(&entry, hs.by_ours, hs.nmap, sizeof entry, ours_cmp)) && !p->data)
        return p->stock | (v & 1u);
    if ((p = bsearch(&exact, hs.by_stock, hs.nmap, sizeof exact, stock_cmp)) && p->data)
        return v;
    if ((p = bsearch(&entry, hs.by_stock, hs.nmap, sizeof entry, stock_cmp)) && !p->data)
        return v;
    return 0;
}

/* Argument j of call as both runs can agree on it: into RAM or a peripheral window by value and bytes, into an image
 * or the stack (where ours and stock place things apart) by class and bytes, anything else by value. A p's bytes are
 * its first cap, an s's those up to its NUL within cap, with j's open bit set when no NUL is there. */
static uint32_t canonical(uint32_t v, char letter, struct call *call, unsigned j, size_t cap)
{
    uint32_t avail, function = map_stock(v);
    enum class c = classify(v, &avail);
    size_t n = avail < cap ? avail : cap;

    if (function)
        return function;
    if (c == OTHER)
        return v;
    if (letter == 's') {
        size_t len = strnlen((const char *)(uintptr_t)v, n);
        call->open |= (uint32_t)(len == n) << j;
        n = len;
    }
    memcpy(call->mem[j], (const void *)(uintptr_t)v, n);
    /* in an identity run an image address counts by its offset (rule A): ours' is written as stock's */
    if (c == IMAGE && hs.identity)
        return v - cboard.ours_base < hs.ours_size ? v - cboard.ours_base + cboard.stock_base : v;
    return c == WINDOW ? v : TAG | c;
}

/* The letters of the arguments a printf format at fmt takes, at most max: i a word, l a 64-bit word or a double, s a
 * string, p a pointer. The format is emulated memory: -1 when it is not readable up to its NUL within FMT_CAP bytes or
 * holds a conversion this does not know (%n among them). */
static int format_kinds(uint32_t fmt, char *kinds, size_t max)
{
    uint32_t avail;
    size_t len = classify(fmt, &avail) == OTHER ? 0 : avail < FMT_CAP ? avail : FMT_CAP, n = 0;
    const char *p = (const char *)(uintptr_t)fmt;

    if (len == 0 || !memchr(p, 0, len))
        return -1;
    for (size_t i = 0; p[i] && n < max;) {
        if (p[i++] != '%')
            continue;
        i += strspn(p + i, "-+ #0");
        for (int part = 0; part < 2 && n < max; part++) {
            if (part == 1 && p[i] != '.')
                break;
            i += part;
            if (p[i] == '*') {
                kinds[n++] = 'i';
                i++;
            } else {
                i += strspn(p + i, "0123456789");
            }
        }
        size_t mod = strspn(p + i, "hljztL");
        if (mod > 2 || (mod == 2 && (p[i] != p[i + 1] || (p[i] != 'h' && p[i] != 'l'))))
            return -1;
        int wide = (mod == 2 && p[i] == 'l') || (mod == 1 && p[i] == 'j');
        char conv = p[i + mod];
        if (!conv)
            return -1;
        i += mod + 1;
        if (conv == '%')
            continue;
        if (n == max)
            break;
        if (strchr("diouxXc", conv))
            kinds[n++] = wide ? 'l' : 'i';
        else if (strchr("eEfFgGaA", conv))
            kinds[n++] = 'l';
        else if (conv == 's' || conv == 'p')
            kinds[n++] = conv;
        else
            return -1;
    }
    return (int)n;
}

/* One call's letters and slots: a last 'v' logs its format as 's' and then each argument the format takes, as many
 * as the slots hold; a format format_kinds refuses logs alone and counts in fmt_alone. */
static int call_spec(const char *args, char *spec, struct slot *slots, uint32_t *r, uint32_t *s, uint32_t *stack)
{
    char kinds[NARG];
    int n = place(args, slots, NARG), m, k;

    strcpy(spec, args);
    if (n <= 0 || args[n - 1] != 'v')
        return n;
    spec[n - 1] = 's';
    k = format_kinds(*slot_word(&slots[n - 1], 0, r, s, stack), kinds, NARG - (size_t)n);
    if (k < 0)
        run_out.fmt_alone++;
    for (; k > 0; k--) {
        memcpy(spec + n, kinds, (size_t)k);
        spec[n + k] = 0;
        if ((m = place(spec, slots, NARG)) >= 0)
            return m;
    }
    spec[n] = 0;
    return n;
}

static size_t slot_cap(char letter, const struct stub *st, unsigned j)
{
    return letter == 's' ? STR_CAP : st->plen[j] ? st->plen[j] : MEM;
}

/* One call as compare() reads it, zeroed first wherever it lands (the log, or the scratch call past NCALL) so the bytes
 * no slot fills are 0 in both runs; a string with no NUL in its first STR_CAP readable bytes counts as cut. */
static void log_call(struct call *c, uint32_t k, int n, const char *spec, const struct slot *slots,
                     const struct stub *st, uint32_t *r, uint32_t *s, uint32_t *stack)
{
    memset(c, 0, sizeof *c);
    c->k = k;
    c->n = (uint32_t)n;
    for (int j = 0; j < n; j++) {
        uint32_t *w0 = slot_word(&slots[j], 0, r, s, stack);
        char letter = spec[j];
        if (letter == 'x')
            continue; /* a slot an out-write may address, never logged: a pointer into the caller's frame */
        c->v[2 * j] = letter == 'p' || letter == 's' ?
            canonical(*w0, letter, c, (unsigned)j, slot_cap(letter, st, (unsigned)j)) : *w0;
        if (letter == 's' && (c->open >> j & 1u)) {
            uint32_t avail;
            classify(*w0, &avail);
            run_out.str_cut += avail >= STR_CAP;
        }
        if (slots[j].words == 2)
            c->v[2 * j + 1] = *slot_word(&slots[j], 1, r, s, stack);
    }
}

/* A call past NCALL into the run's tail digest: every byte of struct call that log_call can set, the rest being zero in
 * both runs; hashing all 2,128 bytes would be 66 times the 32 a call with two word arguments folds. */
static void fold_call(const struct call *c, const char *spec, const struct stub *st)
{
    sha256_update(&run_out.tail, c, offsetof(struct call, v) + 2 * c->n * sizeof c->v[0]);
    for (unsigned j = 0; j < c->n; j++)
        if (spec[j] == 'p' || spec[j] == 's')
            sha256_update(&run_out.tail, c->mem[j], slot_cap(spec[j], st, j));
    run_out.ntail++;
}

/* A stub's call, on the recorder's stack: nothing of the harness's memory but the run region is read before the seal
 * is lifted. */
void recorder(uint32_t k, uint32_t *s, uint32_t *r, uint32_t *stack)
{
    struct slot slots[NARG];
    char spec[NARG + 1];
    uint32_t lo, hi;

    RUN->flag = 1;
    if (seal(0, CTL->rec_seals) != 0)
        die_sealed();
    const struct stub *st = &hs.cur_row->stubs[k];
    int n = call_spec(st->args, spec, slots, r, s, stack);
    struct call past;
    struct call *c = run_out.ncalls < NCALL ? &run_out.calls[run_out.ncalls] : &past;

    log_call(c, k, n, spec, slots, st, r, s, stack);
    if (run_out.ncalls == NCALL)
        sha256_init(&run_out.tail);
    run_out.ncalls++;
    /* a callee that never returns, or a loop's stub at its last call, ends the case as a fault does: on_signal's exit */
    if (st->ret == '!' || ++live[k].calls == st->last) {
        if (c == &past)
            fold_call(c, spec, st);
        if (seal(0, CTL->all_seals) != 0)
            die_sealed();
        RUN->in_run = 0;
        ended_stub = (sig_atomic_t)k;
        siglongjmp(hs.run_env, 1);
    }
    for (unsigned i = 0; i < st->nout; i++) {
        const struct outw *o = &st->out[i];
        uint32_t at = *slot_word(&slots[o->arg], 0, r, s, stack), v;
        uint8_t bytes[sizeof o->bytes];
        if (o->via) {
            uint32_t held = at + 4u * (o->via - 1u);
            at = 0;
            if (writable(held, sizeof at))
                memcpy(&at, (const void *)(uintptr_t)held, sizeof at);
        }
        if (o->nvals) {
            v = choice_value(o->vals, o->nvals, &rng_run);
            for (unsigned b = 0; b < o->len; b++)
                bytes[b] = (uint8_t)(v >> 8 * b);
        } else {
            memcpy(bytes, o->bytes, o->len);
        }
        if (writable(at, o->len))
            memcpy((void *)(uintptr_t)at, bytes, o->len);
        else
            c->unwritten |= 1u << i;
    }
    if (st->add_at) { /* parse_callee keeps it an aligned RAM word, which every run may write */
        uint32_t w;
        memcpy(&w, (const void *)(uintptr_t)st->add_at, sizeof w);
        w += *slot_word(&slots[0], 0, r, s, stack);
        memcpy((void *)(uintptr_t)st->add_at, &w, sizeof w);
    }
    if (c == &past)
        fold_call(c, spec, st);
    if (st->ndraw) {
        lo = choice_value(st->draw, st->ndraw, &rng_run);
        hi = 0;
    } else if (st->nrets) {
        uint64_t v = st->rets[(live[k].calls - 1) % st->nrets];
        lo = (uint32_t)v;
        hi = (uint32_t)(v >> 32);
    } else {
        lo = word_value(&rng_run);
        hi = word_value(&rng_run);
    }
    if (st->ret == 'i' || st->ret == 'l')
        r[0] = lo;
    if (st->ret == 'l')
        r[1] = hi;
    if (st->ret == 'f' || st->ret == 'd')
        s[0] = lo;
    if (st->ret == 'd')
        s[1] = hi;
    if (seal(1, CTL->rec_seals) != 0)
        die_sealed();
    RUN->flag = 0;
}

static int code_at(uint32_t pc, uint32_t base, uint32_t size)
{
    return size >= 4u && pc - base <= size - 4u;
}

/* An exact MRS or MSR to a mask register runs on the run's copy (mask_regs.c), and the run goes on past it: only in an
 * image, in Thumb state and outside an IT block, where a condition would decide whether it runs at all. */
static int mask_insn(mcontext_t *mc)
{
    unsigned long *const reg[15] = {&mc->arm_r0, &mc->arm_r1, &mc->arm_r2, &mc->arm_r3, &mc->arm_r4,
                                    &mc->arm_r5, &mc->arm_r6, &mc->arm_r7, &mc->arm_r8, &mc->arm_r9,
                                    &mc->arm_r10, &mc->arm_fp, &mc->arm_ip, &mc->arm_sp, &mc->arm_lr};
    const uint32_t pc = (uint32_t)mc->arm_pc, cpsr = (uint32_t)mc->arm_cpsr;
    uint16_t hw[2];
    uint32_t r[15];

    if (!(cpsr & 0x20u) || (cpsr >> 25 & 3u) || (cpsr >> 10 & 0x3fu) ||
        !(code_at(pc, cboard.stock_base, cboard.stock_size) || code_at(pc, cboard.ours_base, hs.ours_size)))
        return 0;
    memcpy(hw, (const void *)(uintptr_t)pc, sizeof hw);
    for (unsigned i = 0; i < 15; i++)
        r[i] = (uint32_t)*reg[i];
    if (!mask_regs_step(&run_out.masks, (uint32_t)hw[0] << 16 | hw[1], r))
        return 0;
    for (unsigned i = 0; i < 15; i++)
        *reg[i] = r[i];
    mc->arm_pc = pc + 4u;
    return 1;
}

/* mprotect by its system call alone: the seal's calls must not store errno while the TLS that holds it is sealed. */
static long raw_mprotect(uint32_t addr, uint32_t len, int prot)
{
    register long r0 __asm__("r0") = (long)addr;
    register long r1 __asm__("r1") = (long)len;
    register long r2 __asm__("r2") = prot;

    __asm__ volatile("push {r7}\n\tmovs r7, %[nr]\n\tsvc #0\n\tpop {r7}"
                     : "+r"(r0)
                     : "r"(r1), "r"(r2), [nr] "i"(__NR_mprotect)
                     : "memory", "cc");
    return r0;
}

/* The seal pieces in the mask which no-access (on) or as they were: a run can neither read nor write them. */
static int seal(int on, uint32_t which)
{
    int bad = 0;

    for (size_t i = 0; i < CTL->nseals; i++) {
        const struct seal *s = &CTL->seals[i];
        if (which >> i & 1u)
            bad |= raw_mprotect(s->lo, s->hi - s->lo, on ? PROT_NONE : s->prot) != 0;
    }
    return bad;
}

static void die_sealed(void)
{
    static const char msg[] = "call_diff: the harness could not lift its seal\n";

    (void)!write(2, msg, sizeof msg - 1);
    _exit(2);
}

static int in_call_vfp(uint32_t pc)
{
    uint32_t lo = (uint32_t)(uintptr_t)call_vfp & ~1u;

    return pc - lo < ((uint32_t)(uintptr_t)rec_stubs & ~1u) - lo;
}

/* call_vfp's calls on the run stack, just before the guest's first instruction and right after its return; the run
 * page's flag is 1 whenever harness code runs inside a run, so a fault there is the harness's own, not a guest's. */
void seal_run(void)
{
    if (seal(1, CTL->all_seals) != 0) {
        if (seal(0, CTL->all_seals) != 0)
            die_sealed();
        RUN->in_run = 0;
        harness_fault = 1;
        fault_sig = 0;
        fault_pc = 0;
        fault_addr = 0;
        siglongjmp(hs.run_env, 1);
    }
    RUN->flag = 0;
}

void unseal_run(void)
{
    RUN->flag = 1;
    if (seal(0, CTL->all_seals) != 0)
        die_sealed();
}

/* Inside a run, nothing of the harness's memory but the run region is read before the seal is lifted: no libc call
 * either, whose GOT, data and TLS lie in sealed pieces. */
static void on_signal(int sig, siginfo_t *si, void *uc)
{
    mcontext_t *mc = &((ucontext_t *)uc)->uc_mcontext;

    if (!RUN->in_run) {
        char msg[] = "call_diff: signal 00 outside a run, in the harness itself: "
                     "address 00000000 pc 00000000 lr 00000000\n";
        const uint32_t words[3] = {(uint32_t)(uintptr_t)si->si_addr, (uint32_t)mc->arm_pc, (uint32_t)mc->arm_lr};
        char *at = strstr(msg, "address ") + 8;
        if (sig == SIGVTALRM)
            return;
        msg[18] = (char)('0' + sig / 10 % 10);
        msg[19] = (char)('0' + sig % 10);
        for (unsigned w = 0; w < 3; w++, at += 12)
            for (unsigned d = 0; d < 8; d++)
                at[d] = "0123456789abcdef"[words[w] >> (28 - 4 * d) & 0xfu];
        (void)!write(2, msg, sizeof msg - 1);
        if (sig == SIGALRM)
            _exit(2);
        signal(sig, SIG_DFL);
        return;
    }
    int harness = sig != SIGVTALRM && sig != SIGALRM && (RUN->flag || in_call_vfp((uint32_t)mc->arm_pc));
    if (sig == SIGILL && !harness) {
        RUN->flag = 1;
        if (seal(0, CTL->rec_seals) != 0)
            die_sealed();
        int done = mask_insn(mc);
        if (seal(1, CTL->rec_seals) != 0)
            die_sealed();
        RUN->flag = 0;
        if (done)
            return;
    }
    if (seal(0, CTL->all_seals) != 0)
        die_sealed();
    RUN->in_run = 0;
    harness_fault = harness;
    fault_sig = sig;
    fault_code = si->si_code;
    fault_addr = (uintptr_t)si->si_addr;
    fault_pc = mc->arm_pc;
    siglongjmp(hs.run_env, 1);
}

static int catch_faults(void)
{
    static const int sigs[] = {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP, SIGVTALRM, SIGALRM};
    void *p = mmap(NULL, ALT_STACK, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    stack_t alt = {.ss_sp = p, .ss_size = ALT_STACK, .ss_flags = 0};
    struct sigaction sa;

    if (p == MAP_FAILED)
        return -1;
    hs.alt = p;
    memset(&sa, 0, sizeof sa);
    sa.sa_sigaction = on_signal;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    if (sigaltstack(&alt, NULL) != 0)
        return -1;
    for (size_t i = 0; i < COUNT(sigs); i++)
        if (sigaction(sigs[i], &sa, NULL) != 0)
            return -1;
    return 0;
}

/* qemu-arm-static puts the guest stack, below it a guard page, at 0x40000000, where the peripherals sit: a window
 * may cover only those two, and only with the stack pointer far above it; anything else there refuses the run. */
static uint8_t *map_window(uint32_t base, uint32_t size)
{
    char line[512];
    uintmax_t lo, hi, stack_lo = 0;
    int fixed = 0, bad = 0;
    uint32_t here = (uint32_t)(uintptr_t)&here;
    FILE *maps = fopen("/proc/self/maps", "r");

    if (!maps) {
        fprintf(stderr, "/proc/self/maps: %s\n", strerror(errno));
        return NULL;
    }
    while (fgets(line, sizeof line, maps))
        if (sscanf(line, "%jx-%jx", &lo, &hi) == 2 && strstr(line, "[stack]"))
            stack_lo = lo;
    rewind(maps);
    while (fgets(line, sizeof line, maps)) {
        char perms[5] = "";
        if (sscanf(line, "%jx-%jx %4s", &lo, &hi, perms) != 3 || hi <= base || lo >= (uintmax_t)base + size)
            continue;
        if (strstr(line, "[stack]") || (!strcmp(perms, "---p") && hi == stack_lo))
            fixed = 1;
        else
            bad = 1;
    }
    fclose(maps);
    if (bad || (fixed && here < base + size + STACK_MARGIN)) {
        fprintf(stderr, "window %#" PRIx32 "+%#" PRIx32 " holds mappings other than the guest stack, or the stack pointer "
                "%#" PRIx32 " is near it\n", base, size, here);
        return NULL;
    }
    void *p = mmap((void *)(uintptr_t)base, size, PROT_READ | PROT_WRITE,
                   MAP_PRIVATE | MAP_ANONYMOUS | (fixed ? MAP_FIXED : 0), -1, 0);
    if (p != (void *)(uintptr_t)base) {
        fprintf(stderr, "window %#" PRIx32 " mapped at %p\n", base, p);
        return NULL;
    }
    return p;
}

static uint8_t *buffer(size_t size)
{
    void *p = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    return p == MAP_FAILED ? NULL : p;
}

/* Around a function's run (on), the snapshots and the outcomes kept are out of reach and the state page read-only (the
 * seal makes it no-access while the function runs): a wild load or store of either run faults alike in both. */
static int guard(int on)
{
    const int prot = on ? PROT_NONE : PROT_READ | PROT_WRITE;
    int bad = mprotect(hs.outs, OUTS_SIZE, prot);

    for (size_t i = 0; i < hs.nwins; i++)
        bad |= mprotect(hs.wins[i].before, hs.wins[i].size, prot) | mprotect(hs.wins[i].stock, hs.wins[i].size, prot);
    return bad | mprotect(&hs, sizeof hs, on ? PROT_READ : PROT_READ | PROT_WRITE);
}

/* The run region at REGION, refused when any of it is taken, never placed elsewhere: the progress page shared with the
 * row's children, the rest private, the page under the recorder's stack its guard. */
static int map_region(void)
{
    void *prog = mmap((void *)REGION, PAGE, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE,
                      -1, 0);
    void *rest = prog != (void *)REGION ? MAP_FAILED :
        mmap((void *)CTL_PAGE, REC_TOP - CTL_PAGE, PROT_READ | PROT_WRITE,
             MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);

    if (rest != (void *)CTL_PAGE || mprotect((void *)(RUN_PAGE + PAGE), PAGE, PROT_NONE) != 0) {
        fprintf(stderr, "call_diff: the run region %#x-%#x is not free (got %p and %p, errno %d: %s)\n",
                (unsigned)REGION, (unsigned)REC_TOP, prog, rest, errno, strerror(errno));
        return -1;
    }
    hs.prog = prog;
    return 0;
}

/* The stack stock and ours run on, apart from the harness's own: an overrun hits a guard page, not a harness frame. */
static int map_run_stack(void)
{
    uint8_t *p = mmap(NULL, RUN_STACK + 2 * PAGE, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);

    if (p == MAP_FAILED || mprotect(p + PAGE, RUN_STACK, PROT_READ | PROT_WRITE) != 0)
        return -1;
    hs.run_top = (uint32_t)(uintptr_t)(p + PAGE + RUN_STACK);
    return 0;
}

static int add_window(uint32_t base, uint32_t size)
{
    struct win *w = &hs.wins[hs.nwins];

    if (hs.nwins == NWIN || size % PAGE || !(w->p = map_window(base, size)) || !(w->before = buffer(size)) ||
        !(w->stock = buffer(size)))
        return -1;
    w->base = base;
    w->size = size;
    hs.nwins++;
    return 0;
}

struct span {
    uint32_t lo, hi;
    const char *what;
};

static int by_lo(const void *a, const void *b)
{
    uint32_t x = ((const struct span *)a)->lo, y = ((const struct span *)b)->lo;

    return (x > y) - (x < y);
}

static int add_seal(uint32_t lo, uint32_t hi, int prot)
{
    if (CTL->nseals == NSEAL)
        return -1;
    CTL->seals[CTL->nseals++] = (struct seal){lo, hi, prot};
    return 0;
}

static int seal_holds(const struct seal *s, const void *p, size_t n)
{
    uint32_t a = (uint32_t)(uintptr_t)p;

    return a < s->hi && s->lo < a + n;
}

/* The harness's own writable memory a run seals: each writable mapping less what the guest owns (its windows, the run
 * stack), what guard() handles, the signal stack and the run region past its progress page. Read again in each row's
 * child, so what the parent mapped before the fork is in it; show prints the pieces and what stays open. */
static int find_seals(int show)
{
    struct span keep[3 * NWIN + 4];
    size_t nkeep = 0;
    char line[512];
    int bad = 0;
    FILE *maps;

    for (size_t i = 0; i < hs.nwins; i++) {
        const struct win *w = &hs.wins[i];
        uint32_t before = (uint32_t)(uintptr_t)w->before, stock = (uint32_t)(uintptr_t)w->stock;
        keep[nkeep++] = (struct span){w->base, w->base + w->size, "guest window"};
        keep[nkeep++] = (struct span){before, before + w->size, "window snapshot (guard)"};
        keep[nkeep++] = (struct span){stock, stock + w->size, "window snapshot (guard)"};
    }
    keep[nkeep++] = (struct span){(uint32_t)(uintptr_t)hs.outs, (uint32_t)(uintptr_t)hs.outs + OUTS_SIZE,
                                  "outcomes (guard)"};
    keep[nkeep++] = (struct span){hs.run_top - RUN_STACK - PAGE, hs.run_top + PAGE, "run stack and its guard pages"};
    keep[nkeep++] = (struct span){(uint32_t)(uintptr_t)hs.alt, (uint32_t)(uintptr_t)hs.alt + ALT_STACK, "signal stack"};
    keep[nkeep++] = (struct span){CTL_PAGE, REC_TOP, "seal table, run page, guard page, recorder stack"};
    qsort(keep, nkeep, sizeof keep[0], by_lo);
    if (mprotect(CTL, PAGE, PROT_READ | PROT_WRITE) != 0 || !(maps = fopen("/proc/self/maps", "r"))) {
        fprintf(stderr, "the seal table or /proc/self/maps: %s\n", strerror(errno));
        return -1;
    }
    CTL->nseals = 0;
    while (!bad && fgets(line, sizeof line, maps)) {
        uintmax_t lo, hi;
        char perms[5] = "";
        if (sscanf(line, "%jx-%jx %4s", &lo, &hi, perms) != 3 || perms[1] != 'w')
            continue;
        if (hi > UINT32_MAX || lo >= hi) {
            bad = 1;
            break;
        }
        int prot = (perms[0] == 'r' ? PROT_READ : 0) | PROT_WRITE | (perms[2] == 'x' ? PROT_EXEC : 0);
        uint32_t at = (uint32_t)lo, end = (uint32_t)hi;
        for (size_t i = 0; i < nkeep && at < end && !bad; i++) {
            if (keep[i].hi <= at || keep[i].lo >= end)
                continue;
            bad = keep[i].lo > at && add_seal(at, keep[i].lo, prot) != 0;
            at = keep[i].hi > at ? keep[i].hi : at;
        }
        bad = bad || (at < end && add_seal(at, end, prot) != 0);
    }
    fclose(maps);
    if (bad) {
        fprintf(stderr, "the harness's writable memory does not fit %u seal pieces below 4 GiB\n", NSEAL);
        return -1;
    }
    CTL->all_seals = CTL->nseals == NSEAL ? ~0u : (1u << CTL->nseals) - 1u;
    CTL->rec_seals = 0;
    for (size_t i = 0; i < CTL->nseals; i++) {
        const struct seal *s = &CTL->seals[i];
        /* the recorder and the masked-instruction path call libc, whose GOT, data, heap and TLS lie anywhere else */
        if (!seal_holds(s, &nkeep, sizeof nkeep) && !seal_holds(s, hs.prog, PAGE))
            CTL->rec_seals |= 1u << i;
        if (show)
            printf("SEALED %#" PRIx32 "-%#" PRIx32 "\n", s->lo, s->hi);
    }
    for (size_t i = 0; show && i < nkeep; i++)
        printf("OPEN %#" PRIx32 "-%#" PRIx32 " %s\n", keep[i].lo, keep[i].hi, keep[i].what);
    if (mprotect(CTL, PAGE, PROT_READ) != 0) {
        fprintf(stderr, "the seal table: %s\n", strerror(errno));
        return -1;
    }
    return 0;
}

static int num32(const char *p, char **end, uint32_t *v)
{
    unsigned long long x;

    if (*p < '0' || *p > '9')
        return -1;
    errno = 0;
    x = strtoull(p, end, 0);
    if (errno || x > 0xffffffffull)
        return -1;
    *v = (uint32_t)x;
    return 0;
}

static int num64(const char *p, char **end, uint64_t *v)
{
    if (*p < '0' || *p > '9')
        return -1;
    errno = 0;
    *v = strtoull(p, end, 0);
    return errno ? -1 : 0;
}

/* A stub's ARGS: at most NARG of i l f d p s v x (- none), a p optionally with (N), 1-MEM bytes logged at its pointer
 * (a buffer shorter than a p's MEM). dst gets the bare letters, plen each letter's N (0 but for a p(N)). */
static int stub_letters(const char *p, char *dst, uint8_t *plen)
{
    unsigned n = 0;
    uint32_t len;
    char *end;

    memset(plen, 0, NARG * sizeof *plen);
    if (!strcmp(p, "-")) {
        dst[0] = 0;
        return 0;
    }
    for (; *p; n++) {
        if (n == NARG || !strchr("ilfdpsvx", *p))
            return -1;
        dst[n] = *p++;
        if (dst[n] == 'p' && *p == '(') {
            if (num32(p + 1, &end, &len) != 0 || *end != ')' || len == 0 || len > MEM)
                return -1;
            plen[n] = (uint8_t)len;
            p = end + 1;
        }
    }
    dst[n] = 0;
    return n ? 0 : -1;
}

/* "(V,A-B,...)" at *pp, at most NCHOICE items in all; *pp moves past the ")". */
static int parse_choices(char **pp, struct choice *c, unsigned *n)
{
    char *p = *pp, *end;

    if (*p != '(')
        return -1;
    do {
        if (*n == NCHOICE || num32(p + 1, &end, &c[*n].lo) != 0)
            return -1;
        c[*n].hi = c[*n].lo;
        if ((*end == '-' && num32(end + 1, &end, &c[*n].hi) != 0) || c[*n].hi < c[*n].lo)
            return -1;
        (*n)++;
        p = end;
    } while (*p == ',');
    if (*p != ')')
        return -1;
    *pp = p + 1;
    return 0;
}

static int hex_digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* ">N:LEN=(V,...)" (LEN at most 4, V little-endian) or ">N:LEN=hHEX" (LEN bytes): argument N (from 0, a core or stack
 * word) points where the stub writes after the call; ">N@OFF:...": to a structure whose word at OFF points there. */
static int parse_out(char **pp, struct outw *o, const struct slot *slots, int nargs)
{
    char *end;
    uint32_t arg, len, off;
    unsigned nvals = 0;

    if (num32(*pp + 1, &end, &arg) != 0 || arg >= (uint32_t)nargs || slots[arg].where == VFP)
        return -1;
    if (*end == '@') {
        if (num32(end + 1, &end, &off) != 0 || off % 4u || off > 64u)
            return -1;
        o->via = (uint8_t)(off / 4u + 1u);
    }
    if (*end != ':' || num32(end + 1, &end, &len) != 0 || len == 0 || len > sizeof o->bytes || *end != '=')
        return -1;
    o->arg = (uint8_t)arg;
    o->len = (uint8_t)len;
    end++;
    if (*end == '(') {
        if (len > 4 || parse_choices(&end, o->vals, &nvals) != 0)
            return -1;
        o->nvals = (uint8_t)nvals;
    } else if (*end == 'h') {
        for (uint32_t i = 0; i < len; i++) {
            int high = hex_digit(end[1 + 2 * i]), low = high < 0 ? -1 : hex_digit(end[2 + 2 * i]);
            if (low < 0)
                return -1;
            o->bytes[i] = (uint8_t)(high << 4 | low);
        }
        end += 1 + 2 * len;
    } else {
        return -1;
    }
    *pp = end;
    return 0;
}

/* ":ARGS:RET[=V,...|=(V,A-B,...)][>N[@OFF]:LEN=...]...[+T][~N]" after a callee's address: the letters it logs, its return
 * registers (i r0, l r0:r1, f s0, d d0, - none, ! never returns: nothing may follow), its returns in turn or drawn, its
 * out-writes, T, an aligned RAM word that grows by argument 0 (an i) at each call, and N, its call that ends the case. */
static int parse_callee(char *p, struct stub *st)
{
    char *colon, *end;
    struct slot slots[NARG];
    int nargs;

    if (*p != ':' || !(colon = strchr(p + 1, ':')))
        return -1;
    *colon = 0;
    if (stub_letters(p + 1, st->args, st->plen) != 0 || (nargs = place(st->args, slots, NARG)) < 0)
        return -1;
    const char *v = strchr(st->args, 'v');
    if (v && (v[1] || strpbrk(st->args, "fd")))
        return -1;
    p = colon + 1;
    if (!*p || !strchr("-ilfd!", *p))
        return -1;
    st->ret = *p++;
    if (st->ret == '!')
        return *p ? -1 : 0;
    if (p[0] == '=' && p[1] == '(') {
        p++;
        if (parse_choices(&p, st->draw, &st->ndraw) != 0)
            return -1;
    } else if (*p == '=') {
        do {
            if (st->nrets == NRET || num64(p + 1, &end, &st->rets[st->nrets]) != 0)
                return -1;
            st->nrets++;
            p = end;
        } while (*p == ',');
    }
    while (*p == '>') {
        if (st->nout == COUNT(st->out) || parse_out(&p, &st->out[st->nout], slots, nargs) != 0)
            return -1;
        st->nout++;
    }
    if (*p == '+') {
        if (st->args[0] != 'i' || num32(p + 1, &end, &st->add_at) != 0 || st->add_at % 4u ||
            st->add_at - cboard.ram.base > cboard.ram.size - 4u)
            return -1;
        p = end;
    }
    if (*p == '~') {
        uint32_t last;
        if (num32(p + 1, &end, &last) != 0 || last == 0)
            return -1;
        st->last = last;
        p = end;
    }
    return *p ? -1 : 0;
}

/* Letters i l f d p c in order (- none); an i may carry its values, (V,A-B,...): an item a case, a range evenly. */
/* A float argument's list (V,...): each V a finite decimal float or 0x hex bits (NaN and infinity that way only), kept
 * as its bits; no ranges, as a '-' would read as a sign. */
static int parse_floats(char **pp, struct choice *c, unsigned *n)
{
    char *p = *pp, *end;

    if (*p != '(')
        return -1;
    do {
        uint32_t bits;
        p++;
        if (*n == NCHOICE)
            return -1;
        if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) {
            if (num32(p, &end, &bits) != 0)
                return -1;
        } else {
            errno = 0;
            float v = strtof(p, &end);
            if (end == p || errno || !isfinite(v))
                return -1;
            memcpy(&bits, &v, sizeof bits);
        }
        c[*n].lo = c[*n].hi = bits;
        (*n)++;
        p = end;
    } while (*p == ',');
    if (*p != ')')
        return -1;
    *pp = p + 1;
    return 0;
}

static int parse_args(char *p, struct row *f)
{
    size_t n = 0;

    if (!strcmp(p, "-"))
        return 0;
    while (*p) {
        if (n == NARG || !strchr("ilfdpc", *p))
            return -1;
        f->args[n] = *p++;
        if (*p == '(' && (f->args[n] == 'i'   ? parse_choices(&p, f->choices[n], &f->nchoices[n])
                          : f->args[n] == 'f' ? parse_floats(&p, f->choices[n], &f->nchoices[n])
                                              : -1) != 0)
            return -1;
        n++;
    }
    f->args[n] = 0;
    return n ? 0 : -1;
}

static int in_window(uint32_t at, uint32_t n)
{
    for (size_t i = 0; i < hs.nwins; i++)
        if (at - hs.wins[i].base < hs.wins[i].size && n <= hs.wins[i].base + hs.wins[i].size - at)
            return 1;
    return 0;
}

/* Where a stub may write through a pointer: RAM, a peripheral window or the run stack, never the harness. */
static int writable(uint32_t at, uint32_t n)
{
    return in_window(at, n) || (at >= hs.run_top - RUN_STACK && at < hs.run_top && n <= hs.run_top - at);
}

/* rand@A+N, zero@A+N, float@A+N (random floats), word@A=V, ptr@A (a scratch block), code@A:ARGS:RET[=V,...] (an
 * indirect callee). */
static int parse_fill(char *item, struct row *f)
{
    struct fill *fl = &f->fills[f->nfills];
    char *p = strchr(item, '@'), *end;
    static const char *const ops[] = {"rand", "zero", "word", "ptr", "code", "float"};
    size_t op = 0;

    if (f->nfills == NFILL || !p)
        return -1;
    *p++ = 0;
    while (op < COUNT(ops) && strcmp(item, ops[op]))
        op++;
    if (op == COUNT(ops) || num32(p, &end, &fl->at) != 0)
        return -1;
    fl->op = ops[op][0];
    fl->n = 4;
    if ((op < 2 || op == 5) && (*end != '+' || num32(end + 1, &end, &fl->n) != 0 || fl->n == 0))
        return -1;
    if (op == 2 && (*end != '=' || num32(end + 1, &end, &fl->v) != 0))
        return -1;
    if (op == 4) {
        if (f->nstubs == NSTUB || parse_callee(end, &f->stubs[f->nstubs]) != 0)
            return -1;
        fl->v = f->nstubs++;
        end += strlen(end);
    }
    if (*end || !in_window(fl->at, fl->n) || (op >= 2 && fl->at % 4u))
        return -1;
    f->nfills++;
    return 0;
}

/* ADDR[@OURS]:ARGS:RET[=V,...]: the stock entry trapped to a recorder, and ours' entry of the same function. */
static int parse_stub(char *item, struct row *f)
{
    struct stub *st = &f->stubs[f->nstubs];
    char *end;
    const uint32_t stock_end = cboard.stock_base + cboard.stock_size, ours_end = cboard.ours_base + hs.ours_size;

    if (f->nstubs == NSTUB || num32(item, &end, &st->at[0]) != 0)
        return -1;
    if (*end == '@' && num32(end + 1, &end, &st->at[1]) != 0)
        return -1;
    if (parse_callee(end, st) != 0 || st->at[0] < cboard.stock_base || st->at[0] > stock_end - 8u ||
        (st->at[1] && (st->at[1] < cboard.ours_base || st->at[1] > ours_end - 8u)))
        return -1;
    f->nstubs++;
    return 0;
}

static int overlaps(uint32_t a, uint32_t b)
{
    return a && b && (a > b ? a - b : b - a) < 8u;
}

static int check_row(struct row *f)
{
    struct slot slots[NARG];
    unsigned blocks = 0;
    int n = place(f->args, slots, NARG);

    if (n < 0 || f->stock - cboard.stock_base >= cboard.stock_size || f->ours - cboard.ours_base >= hs.ours_size)
        return -1;
    for (int j = 0; j < n; j++) {
        blocks += f->args[j] == 'p';
        if (f->args[j] == 'c') {
            struct stub *st = &f->stubs[f->nstubs];
            if (f->nstubs == NSTUB)
                return -1;
            strcpy(st->args, "pppp");
            st->ret = 'i';
            f->argstub[j] = f->nstubs++;
        }
    }
    for (unsigned i = 0; i < f->nfills; i++)
        blocks += f->fills[i].op == 'p';
    for (unsigned i = 0; i < f->nstubs; i++) {
        if (overlaps(f->stubs[i].at[0], f->stock) || overlaps(f->stubs[i].at[1], f->ours))
            return -1;
        for (unsigned j = 0; j < i; j++)
            if (overlaps(f->stubs[i].at[0], f->stubs[j].at[0]) || overlaps(f->stubs[i].at[1], f->stubs[j].at[1]))
                return -1;
    }
    return blocks <= NBLOCK ? 0 : -1;
}

/* A spec line: name, stock entry, ours entry, args (i l f d p c, - none), result (i l f d n, - none), fills, stubs. */
/* A row's cases are seeded by its name (32-bit FNV-1a), so its verdict does not move with the rows around it. */
static uint32_t name_key(const char *name)
{
    uint32_t h = 0x811c9dc5u;

    for (const unsigned char *p = (const unsigned char *)name; *p; p++)
        h = (h ^ *p) * 0x01000193u;
    return h;
}

static int parse_row(char *line, struct row *f)
{
    char *field[7], *p = line, *save, *item, *end;
    size_t nf = 0;

    memset(f, 0, sizeof *f);
    while (nf < COUNT(field)) {
        field[nf++] = p;
        if (!(p = strchr(p, '\t')))
            break;
        *p++ = 0;
    }
    if (nf != COUNT(field) || p || !*field[0] || strlen(field[0]) >= sizeof f->name)
        return -1;
    strcpy(f->name, field[0]);
    f->key = name_key(f->name);
    if (num32(field[1], &end, &f->stock) != 0 || *end || num32(field[2], &end, &f->ours) != 0 || *end)
        return -1;
    if (parse_args(field[3], f) != 0 || strlen(field[4]) != 1 || !strchr("-ilfdn", field[4][0]))
        return -1;
    f->ret = field[4][0];
    for (int which = 5; which <= 6; which++) {
        if (!strcmp(field[which], "-"))
            continue;
        for (item = strtok_r(field[which], " ", &save); item; item = strtok_r(NULL, " ", &save))
            if ((which == 5 ? parse_fill(item, f) : parse_stub(item, f)) != 0)
                return -1;
    }
    return check_row(f);
}

/* The rows turn read-only once parsed, so that no run can change a spec. */
static const struct row *read_rows(const char *path, size_t *nrows)
{
    char line[LINE];
    unsigned lineno = 0;
    FILE *in = fopen(path, "r");
    const size_t size = (NROW * sizeof(struct row) + PAGE - 1) & ~(size_t)(PAGE - 1);
    struct row *rows = (struct row *)buffer(size);

    *nrows = 0;
    if (!in || !rows) {
        fprintf(stderr, "%s: %s\n", path, in ? "no memory" : strerror(errno));
        return NULL;
    }
    while (fgets(line, sizeof line, in)) {
        size_t len = strlen(line);
        lineno++;
        if (len && line[len - 1] == '\n')
            line[--len] = 0;
        else if (!feof(in))
            len = 0;
        if (!len || *nrows == NROW || parse_row(line, &rows[*nrows]) != 0) {
            fprintf(stderr, "%s:%u: not a spec row (a field, a range or a count is wrong), or more than %u rows\n",
                    path, lineno, NROW);
            fclose(in);
            return NULL;
        }
        (*nrows)++;
    }
    fclose(in);
    if (mprotect(rows, size, PROT_READ) != 0) {
        fprintf(stderr, "%s: rows not made read-only: %s\n", path, strerror(errno));
        return NULL;
    }
    return rows;
}

/* Map lines "<stock entry>\t<ours entry>", sorted both ways into pages the runs only read. */
static int read_map(const char *path)
{
    const size_t size = (NMAP * sizeof(struct fpair) + PAGE - 1) & ~(size_t)(PAGE - 1);
    struct fpair *a = (struct fpair *)buffer(size), *b = (struct fpair *)buffer(size);
    FILE *in = fopen(path, "r");
    char line[64], *end;
    size_t n = 0;
    unsigned lineno = 0;

    if (!in || !a || !b) {
        fprintf(stderr, "%s: %s\n", path, in ? "no memory" : strerror(errno));
        return -1;
    }
    while (fgets(line, sizeof line, in)) {
        lineno++;
        if (n == NMAP || num32(line, &end, &a[n].stock) != 0 || *end != '\t' ||
            num32(end + 1, &end, &a[n].ours) != 0 ||
            (*end && *end != '\n' && strcmp(end, "\td\n") != 0 && strcmp(end, "\td") != 0)) {
            fprintf(stderr, "%s:%u: not a map line, or more than %u lines\n", path, lineno, NMAP);
            fclose(in);
            return -1;
        }
        a[n].data = *end == '\t';
        if (!a[n].data) {
            a[n].stock &= ~1u;
            a[n].ours &= ~1u;
        }
        n++;
    }
    fclose(in);
    memcpy(b, a, n * sizeof *a);
    qsort(a, n, sizeof *a, ours_cmp);
    qsort(b, n, sizeof *b, stock_cmp);
    hs.by_ours = a;
    hs.by_stock = b;
    hs.nmap = n;
    return mprotect(a, size, PROT_READ) | mprotect(b, size, PROT_READ);
}

static void store(uint32_t at, uint32_t v)
{
    memcpy((void *)(uintptr_t)at, &v, sizeof v);
}

static uint32_t choice_value(const struct choice *c, unsigned n, uint32_t *s)
{
    const struct choice *pick = &c[xorshift(s) % n];
    uint32_t span = pick->hi - pick->lo;

    return span == 0xffffffffu ? xorshift(s) : pick->lo + xorshift(s) % (span + 1u);
}

static void set_case(const struct row *f, struct in *in)
{
    struct slot slots[NARG];
    int n = place(f->args, slots, NARG);
    unsigned block = 0;

    for (uint32_t a = 0; a < hs.wins[0].size; a += 4)
        store(hs.wins[0].base + a, word_value(&rng));
    for (size_t i = 1; i < hs.nwins; i++)
        memset(hs.wins[i].p, 0, hs.wins[i].size);
    for (unsigned i = 0; i < f->nfills; i++) {
        const struct fill *fl = &f->fills[i];
        if (fl->op == 'r')
            for (uint32_t a = 0; a + 4 <= fl->n; a += 4)
                store(fl->at + a, word_value(&rng));
        else if (fl->op == 'f')
            for (uint32_t a = 0; a + 4 <= fl->n; a += 4)
                store(fl->at + a, float_value(&rng));
        else if (fl->op == 'z')
            memset((void *)(uintptr_t)fl->at, 0, fl->n);
        else
            store(fl->at, fl->op == 'w' ? fl->v : fl->op == 'p' ? cboard.scratch + BLOCK * block++ : stub_addr(fl->v));
    }
    for (unsigned i = 0; i < 4; i++)
        in->r[i] = word_value(&rng);
    for (unsigned i = 0; i < 16; i++)
        in->s[i] = float_value(&rng);
    for (unsigned i = 0; i < NSTACK; i++)
        in->stack[i] = word_value(&rng);
    /* the masks draw from a stream of their own, so that every other draw of a case stays what it was */
    uint32_t ms = (rng ^ 0x6d61736bu) | 1u;
    in->masks.primask = xorshift(&ms) & 1u;
    in->masks.basepri = word_value(&ms) & 0xffu;
    in->masks.faultmask = xorshift(&ms) & 1u;
    /* one value for every callee-saved register, so the frames of stock and ours hold equal bytes whatever they push */
    uint32_t cs = (rng ^ 0x63616c6cu) | 1u;
    in->callee = word_value(&cs);
    for (int j = 0; j < n; j++) {
        uint32_t *w0 = slot_word(&slots[j], 0, in->r, in->s, in->stack), *w1;
        uint64_t d;
        switch (f->args[j]) {
        case 'f':
            *w0 = f->nchoices[j] ? choice_value(f->choices[j], f->nchoices[j], &rng) : float_value(&rng);
            break;
        case 'd':
            d = double_value(&rng);
            w1 = slot_word(&slots[j], 1, in->r, in->s, in->stack);
            *w0 = (uint32_t)d;
            *w1 = (uint32_t)(d >> 32);
            break;
        case 'l':
            w1 = slot_word(&slots[j], 1, in->r, in->s, in->stack);
            *w0 = word_value(&rng);
            *w1 = word_value(&rng);
            break;
        case 'p':
            *w0 = cboard.scratch + BLOCK * block++;
            break;
        case 'c':
            *w0 = stub_addr(f->argstub[j]);
            break;
        default:
            *w0 = f->nchoices[j] ? choice_value(f->choices[j], f->nchoices[j], &rng) : word_value(&rng);
        }
    }
}

/* A marker to the insn_cap plugin: getpid with the marker word first, answered by the plugin instead of the kernel. */
static long insn_mark(uint32_t mark, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return syscall(SYS_getpid, mark, a, b, c, d);
}

/* The last run's accesses outside the guest from insn_cap: counts, and when there were any the digest and the first
 * NFIRST; -1 when the plugin refused a field. */
static int read_harness(struct harness *h)
{
    long total = insn_mark(MARK_ACCESS, ACC_TOTAL, 0, 0, 0), v, lo, hi;

    if (total < 0)
        return -1;
    if (total > 0) {
        long l = insn_mark(MARK_ACCESS, ACC_LOADS, 0, 0, 0), s = insn_mark(MARK_ACCESS, ACC_STORES, 0, 0, 0);
        if (l < 0 || s < 0)
            return -1;
        h->loads = (uint32_t)l;
        h->stores = (uint32_t)s;
        for (uint32_t i = 0; i < 16; i++) {
            if ((v = insn_mark(MARK_ACCESS, ACC_DIGEST, i, 0, 0)) < 0)
                return -1;
            h->digest[i] = (uint16_t)v;
        }
        h->nfirst = total < (long)NFIRST ? (uint32_t)total : NFIRST;
        for (uint32_t i = 0; i < h->nfirst; i++) {
            if ((lo = insn_mark(MARK_ACCESS, ACC_ADDR_LO, i, 0, 0)) < 0 ||
                (hi = insn_mark(MARK_ACCESS, ACC_ADDR_HI, i, 0, 0)) < 0 ||
                (v = insn_mark(MARK_ACCESS, ACC_KIND, i, 0, 0)) < 0)
                return -1;
            h->first[i].addr = (uint32_t)hi << 16 | (uint32_t)lo;
            h->first[i].kind = (uint32_t)v;
        }
    }
    h->read = 1;
    return 0;
}

/* The guest's own memory, whose accesses insn_cap does not fold: both images as mapped (whole pages), every window and
 * the run stack. */
static int guest_ranges(void)
{
    const uint32_t img[2][2] = {{cboard.stock_base, cboard.stock_size}, {cboard.ours_base, hs.ours_size}};

    for (size_t i = 0; i < 2; i++) {
        uint32_t end = img[i][0] + ((img[i][1] + PAGE - 1) & ~(PAGE - 1));
        if (insn_mark(MARK_GUEST, img[i][0], end, 0, 0) != (long)MARK_ACK)
            return -1;
    }
    for (size_t i = 0; i < hs.nwins; i++)
        if (insn_mark(MARK_GUEST, hs.wins[i].base, hs.wins[i].base + hs.wins[i].size, 0, 0) != (long)MARK_ACK)
            return -1;
    return insn_mark(MARK_GUEST, hs.run_top - RUN_STACK, hs.run_top, 0, 0) == (long)MARK_ACK ? 0 : -1;
}

/* One run of entry into run_out, kept in *o, cut by insn_cap as HUNG at its budget-th instruction in the images, the
 * ones counted in *done; -1 when the guard, insn_cap or the real-time net failed it. */
static int run(const struct row *f, uint32_t entry, const struct in *in, uint32_t seed, uint32_t budget,
               struct outcome *o, uint32_t *done)
{
    /* the header and the calls made only: the recorder clears each call it fills, and no reader looks past ncalls */
    memset(&run_out, 0, offsetof(struct outcome, calls));
    run_out.masks = in->masks;
    for (unsigned i = 0; i < f->nstubs; i++)
        live[i].calls = 0;
    rng_run = seed;
    hs.cur_row = f;
    RUN->flag = 1;
    RUN->in = *in;
    /* both stacks stay open in a run: neither run may read the other's signal or recorder frames */
    memset(hs.alt, 0, ALT_STACK);
    memset((void *)REC_LO, 0, REC_TOP - REC_LO);
    harness_fault = 0;
    ended_stub = -1;
    if (insn_mark(MARK_ARM, budget, 0, 0, 0) != (long)MARK_ACK) {
        fprintf(stderr, "call_diff: insn_cap refused a budget of %" PRIu32 " instructions\n", budget);
        return -1;
    }
    if (sigsetjmp(hs.run_env, 1) == 0) {
        if (guard(1) != 0)
            return -1;
        RUN->in_run = 1;
        call_vfp(entry | 1u, &run_out.o, hs.run_top);
        RUN->in_run = 0;
    } else if (harness_fault) {
        fprintf(stderr, "call_diff: the harness itself faulted in a run (signal %d at pc %#" PRIxPTR ", address %#"
                PRIxPTR "): a seal, recorder or call_vfp bug\n", (int)fault_sig, (uintptr_t)fault_pc,
                (uintptr_t)fault_addr);
        return -1;
    } else if (ended_stub >= 0) {
        run_out.status = ENDED;
        run_out.addr = (uint32_t)ended_stub;
    } else if (fault_sig == SIGALRM) {
        fprintf(stderr, "call_diff: a run passed the %d s real-time net: insn_cap's budget did not end it\n",
                CASE_WALL_S);
        return -1;
    } else if (fault_sig == SIGVTALRM) {
        /* raise()'s siginfo holds a pid where a fault's address goes: a hang keeps address 0 */
        run_out.status = HUNG;
        run_out.sig = SIGVTALRM;
        run_out.fault.sig = SIGVTALRM;
    } else {
        uint32_t avail;
        enum class c = classify((uint32_t)fault_addr, &avail);
        run_out.status = FAULTED;
        run_out.sig = fault_sig;
        run_out.addr = c == IMAGE || c == ON_STACK ? TAG | c : (uint32_t)fault_addr;
        run_out.fault = (struct fault){fault_sig, fault_code, (uint32_t)fault_addr, (uint32_t)fault_pc};
    }
    long n = insn_mark(MARK_DISARM, 0, 0, 0, 0);
    if (n < 0) {
        fprintf(stderr, "call_diff: insn_cap refused to disarm (errno %d)\n", errno);
        return -1;
    }
    if (read_harness(&run_out.h) != 0) {
        fprintf(stderr, "call_diff: insn_cap refused the run's accesses (errno %d)\n", errno);
        return -1;
    }
    *done = (uint32_t)n;
    if (guard(0) != 0)
        return -1;
    size_t made = run_out.ncalls < NCALL ? run_out.ncalls : NCALL;
    memcpy(o, &run_out, offsetof(struct outcome, calls) + sizeof run_out.calls[0] * made);
    return 0;
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

/* Two words differ unless equal, or, in an identity run, addresses at the same offset of each image (rule A). */
static int word_differs(uint32_t s, uint32_t o)
{
    return s != o && !(hs.identity && same_offset(&hs.im, s, o));
}

static int result_differs(char ret, const struct out *s, const struct out *o)
{
    switch (ret) {
    case 'i':
        return word_differs(s->r[0], o->r[0]);
    case 'l':
        return word_differs(s->r[0], o->r[0]) || word_differs(s->r[1], o->r[1]);
    case 'f':
        return s->s[0] != o->s[0];
    case 'd':
        return s->s[0] != o->s[0] || s->s[1] != o->s[1];
    case 'n':
        return (s->apsr ^ o->apsr) >> 28 != 0;
    default:
        return 0;
    }
}

/* The first byte where a window's runs differ, past words that hold one function's entry in each image. */
static size_t window_diff(const struct win *w)
{
    for (size_t b = 0; b + 4 <= w->size; b += 4) {
        uint32_t s, o;
        memcpy(&s, w->stock + b, sizeof s);
        memcpy(&o, w->p + b, sizeof o);
        if (!word_differs(s, o) || (s != 0 && map_stock(o) == s))
            continue;
        while (w->stock[b] == w->p[b])
            b++;
        return b;
    }
    return w->size;
}

static unsigned compare(const struct row *f, unsigned k, const struct in *in, const struct outcome *s,
                        const struct outcome *o, unsigned shown)
{
    static const char *const what_status[] = {"returned", "faulted", "hung", "ended in a stub"};
    char what[256] = "";
    unsigned n = s->ncalls < NCALL ? s->ncalls : NCALL;

    if (s->status != o->status || s->sig != o->sig ||
        (s->addr != o->addr && !(hs.identity && s->status == FAULTED && same_fault(&hs.im, &s->fault, &o->fault))))
        snprintf(what, sizeof what, "stock %s (signal %d at %#" PRIx32 "), ours %s (signal %d at %#" PRIx32 ")",
                 what_status[s->status], s->sig, s->addr, what_status[o->status], o->sig, o->addr);
    else if (s->status == RETURNED && result_differs(f->ret, &s->o, &o->o))
        snprintf(what, sizeof what, "result r0 %08" PRIx32 " r1 %08" PRIx32 " s0 %08" PRIx32 " s1 %08" PRIx32
                 " nzcv %" PRIx32 ", ours r0 %08" PRIx32 " r1 %08" PRIx32 " s0 %08" PRIx32 " s1 %08" PRIx32 " nzcv %"
                 PRIx32, s->o.r[0], s->o.r[1], s->o.s[0], s->o.s[1], s->o.apsr >> 28, o->o.r[0], o->o.r[1],
                 o->o.s[0], o->o.s[1], o->o.apsr >> 28);
    else if (s->status != HUNG && s->ncalls != o->ncalls)
        snprintf(what, sizeof what, "callee calls stock %u ours %u", s->ncalls, o->ncalls);
    else if (s->status != HUNG) {
        for (unsigned i = 0; i < n && !what[0]; i++)
            if (memcmp(&s->calls[i], &o->calls[i], sizeof s->calls[i]) != 0)
                snprintf(what, sizeof what, "callee call %u: stub %" PRIu32 " (stock %#" PRIx32 ") arguments differ: "
                         "first word stock %#" PRIx32 " ours %#" PRIx32, i, s->calls[i].k,
                         f->stubs[s->calls[i].k].at[0], s->calls[i].v[0], o->calls[i].v[0]);
        if (!what[0] && s->ncalls > NCALL) {
            struct sha256 ts = s->tail, to = o->tail;
            uint8_t ds[32], dt[32];
            sha256_final(&ts, ds);
            sha256_final(&to, dt);
            if (memcmp(ds, dt, sizeof ds) != 0)
                snprintf(what, sizeof what, "callee calls %u-%u differ: tail stock %08" PRIx32 "%08" PRIx32 " ours %08"
                         PRIx32 "%08" PRIx32, NCALL + 1, s->ncalls, be32(ds), be32(ds + 4), be32(dt), be32(dt + 4));
        }
    }
    int settled = s->status == RETURNED || s->status == ENDED;
    for (size_t i = 0; settled && i < hs.nwins && !what[0]; i++) {
        const struct win *w = &hs.wins[i];
        size_t b;
        if (memcmp(w->p, w->stock, w->size) == 0 || (b = window_diff(w)) == w->size)
            continue;
        snprintf(what, sizeof what, "memory %#" PRIx32 " stock %#x ours %#x", w->base + (uint32_t)b, w->stock[b],
                 w->p[b]);
    }
    if (settled && !what[0] && memcmp(&s->masks, &o->masks, sizeof s->masks) != 0)
        snprintf(what, sizeof what, "masks primask basepri faultmask stock %" PRIu32 " %#" PRIx32 " %" PRIu32 ", ours %"
                 PRIu32 " %#" PRIx32 " %" PRIu32, s->masks.primask, s->masks.basepri, s->masks.faultmask,
                 o->masks.primask, o->masks.basepri, o->masks.faultmask);
    if (!what[0])
        return 0;
    if (shown < SHOWN)
        printf("MISMATCH %s case %u in r0-r3 %08" PRIx32 " %08" PRIx32 " %08" PRIx32 " %08" PRIx32 ": %s\n", f->name, k,
               in->r[0], in->r[1], in->r[2], in->r[3], what);
    return 1;
}

/* Access i of one run's harness log as a mismatch line names it. */
static void access_text(char *dst, size_t len, const struct harness *h, uint32_t i)
{
    if (i < h->nfirst)
        snprintf(dst, len, "%#" PRIx32 " size %" PRIu32 " %s", h->first[i].addr, h->first[i].kind & 0xffu,
                 h->first[i].kind >> 8 ? "W" : "R");
    else if (i < NFIRST)
        snprintf(dst, len, "none");
    else
        snprintf(dst, len, "past the first %u logged", NFIRST);
}

/* The case's accesses outside the guest: two runs apart in a count or the digest are a mismatch naming the first
 * access their logs differ in (address, size, R or W), or that their first NFIRST agree. */
static unsigned harness_compare(const struct row *f, unsigned k, const struct in *in, const struct outcome *s,
                                const struct outcome *o, unsigned shown)
{
    const struct harness *a = &s->h, *b = &o->h;
    uint32_t i = 0;
    char sa[64], sb[64];

    if (a->loads == b->loads && a->stores == b->stores && memcmp(a->digest, b->digest, sizeof a->digest) == 0)
        return 0;
    while (i < a->nfirst && i < b->nfirst && a->first[i].addr == b->first[i].addr &&
           a->first[i].kind == b->first[i].kind)
        i++;
    access_text(sa, sizeof sa, a, i);
    access_text(sb, sizeof sb, b, i);
    if (shown < SHOWN)
        printf("MISMATCH %s case %u in r0-r3 %08" PRIx32 " %08" PRIx32 " %08" PRIx32 " %08" PRIx32 ": harness accesses "
               "differ: stock %" PRIu32 " loads %" PRIu32 " stores, ours %" PRIu32 " loads %" PRIu32 " stores; access %"
               PRIu32 " stock %s, ours %s\n", f->name, k, in->r[0], in->r[1], in->r[2], in->r[3], a->loads, a->stores,
               b->loads, b->stores, i, sa, sb);
    return 1;
}

static int set_traps(const struct row *f, int on)
{
    for (unsigned i = 0; i < f->nstubs; i++)
        for (unsigned m = 0; m < 2; m++) {
            const struct stub *st = &f->stubs[i];
            if (!st->at[m])
                continue;
            if (on)
                memcpy(live[i].saved[m], (const void *)(uintptr_t)st->at[m], 8);
            if (on ? install_traps(&st->at[m], 1, stub_addr(i)) : write_stock(st->at[m], live[i].saved[m], 8))
                return -1;
        }
    return 0;
}

static void snapshot(int to_stock)
{
    for (size_t i = 0; i < hs.nwins; i++)
        memcpy(to_stock ? hs.wins[i].stock : hs.wins[i].before, hs.wins[i].p, hs.wins[i].size);
}

static void restore(void)
{
    for (size_t i = 0; i < hs.nwins; i++)
        memcpy(hs.wins[i].p, hs.wins[i].before, hs.wins[i].size);
}

/* Ours' budget: stock's own when stock hung, else OURS_FACTOR times stock's count, never under OURS_FLOOR. Stock that
 * did not hang counted under STOCK_BUDGET, so the product cannot wrap. */
static uint32_t ours_budget(const struct outcome *s, uint32_t c)
{
    if (s->status == HUNG)
        return STOCK_BUDGET;
    return c * OURS_FACTOR > OURS_FLOOR ? c * OURS_FACTOR : OURS_FLOOR;
}

/* A row's cases from k on, run in a child: its counts go to the shared progress page, so that a case breaking out of
 * the harness (a wild jump into the harness's own code) costs that case alone. With first, only a mismatch other than
 * ours alone hanging ends the row early. */
static int run_cases(const struct row *f, unsigned k, int first)
{
    static const struct itimerval wall = {{0, 0}, {CASE_WALL_S, 0}}, disarm = {{0, 0}, {0, 0}};
    struct progress *p = hs.prog;

    if (find_seals(0) != 0)
        return 2;
    for (; k < cboard.cases && p->hangs < HANG_CAP && !(first && p->fbad > p->fhung); k++) {
        struct in in;
        uint32_t c, n;
        p->k = k;
        p->in_ours = 0;
        setitimer(ITIMER_REAL, &wall, NULL);
        rng = (0x9e3779b9u ^ f->key ^ k << 1) | 1u;
        set_case(f, &in);
        snapshot(0);
        uint32_t seed = xorshift(&rng);
        if (run(f, f->stock, &in, seed, STOCK_BUDGET, &hs.outs[0], &c) != 0)
            return 2;
        snapshot(1);
        restore();
        p->in_ours = 1;
        if (run(f, f->ours, &in, seed, ours_budget(&hs.outs[0], c), &hs.outs[1], &n) != 0)
            return 2;
        unsigned bad = compare(f, k, &in, &hs.outs[0], &hs.outs[1], p->fbad);
        if (!bad)
            bad = harness_compare(f, k, &in, &hs.outs[0], &hs.outs[1], p->fbad);
        p->hgiven++;
        p->hjudged += hs.outs[0].h.read && hs.outs[1].h.read;
        for (size_t side = 0; side < 2; side++) {
            p->hloads[side] += hs.outs[side].h.loads;
            p->hstores[side] += hs.outs[side].h.stores;
        }
        int stock_hung = hs.outs[0].status == HUNG, ours_hung = hs.outs[1].status == HUNG;
        p->fbad += bad;
        p->fhung += bad && ours_hung && !stock_hung;
        p->faults += hs.outs[0].status == FAULTED;
        p->calls += hs.outs[0].ncalls;
        p->fmt_alone += hs.outs[0].fmt_alone;
        p->calls_ours += hs.outs[1].ncalls;
        p->fmt_alone_ours += hs.outs[1].fmt_alone;
        p->tail_cases += hs.outs[0].ncalls > NCALL;
        for (size_t side = 0; side < 2; side++) {
            const struct outcome *x = &hs.outs[side];
            p->str_cut[side] += x->str_cut;
            p->tail_given[side] += x->ncalls > NCALL ? x->ncalls - NCALL : 0;
            p->tail_taken[side] += x->ntail;
        }
        p->hangs += stock_hung || ours_hung;
        if (!stock_hung && !ours_hung && c != 0 &&
            (p->worst_c == 0 || (uint64_t)n * p->worst_c > (uint64_t)p->worst_n * c)) {
            p->worst_n = n;
            p->worst_c = c;
            p->worst_k = k;
        }
    }
    setitimer(ITIMER_REAL, &disarm, NULL);
    p->k = k;
    p->done = 1;
    return 0;
}

/* The parent never runs stock code: it forks a child per row, and again past each case a child died in. */
static int run_row(const struct row *f, int first, unsigned *wild)
{
    struct progress *p = hs.prog;
    unsigned k0 = 0;
    int status;

    memset(p, 0, sizeof *p);
    while (k0 < cboard.cases && p->hangs < HANG_CAP && !(first && p->fbad > p->fhung)) {
        pid_t pid = fork();
        if (pid < 0)
            return -1;
        if (pid == 0)
            _exit(run_cases(f, k0, first));
        if (waitpid(pid, &status, 0) != pid || (WIFEXITED(status) && WEXITSTATUS(status) == 2))
            return -1;
        if (p->done)
            return 0;
        unsigned k = p->k < k0 ? k0 : p->k;
        printf("%s %s case %u: the %s run broke out of the harness (%s %d)%s\n", p->in_ours ? "MISMATCH" : "WILD",
               f->name, k, p->in_ours ? "ours" : "stock", WIFSIGNALED(status) ? "signal" : "exit",
               WIFSIGNALED(status) ? WTERMSIG(status) : WEXITSTATUS(status), p->in_ours ? ", stock's did not" : "");
        if (p->in_ours)
            p->fbad++;
        else
            (*wild)++;
        k0 = k + 1;
        p->k = k0;
    }
    return 0;
}

int main(int argc, char **argv)
{
    uint32_t stock_size;
    size_t nrows;
    unsigned total = 0, bad = 0, cut = 0, wild_all = 0, capped_all = 0;
    size_t judged = 0;
    const struct row *rows;
    int first = 0, wrong = argc < 4;
    const char *map_path = NULL;

    for (int a = 4; a < argc; a++) {
        if (!strcmp(argv[a], "--first-mismatch"))
            first = 1;
        else if (!strcmp(argv[a], "--map") && a + 1 < argc)
            map_path = argv[++a];
        else if (!strcmp(argv[a], "--identity"))
            hs.identity = 1;
        else if (!strcmp(argv[a], "--seals"))
            hs.show_seals = 1;
        else
            wrong = 1;
    }
    if (wrong) {
        fprintf(stderr, "usage: call_diff <stock image> <ours image> <spec file> [--first-mismatch] [--map FILE] "
                        "[--identity] [--seals]\n");
        return 2;
    }
    if ((uintptr_t)rec_stubs_end - ((uintptr_t)rec_stubs & ~(uintptr_t)1) != STUB_SIZE * NSTUB ||
        cboard.scratch < cboard.ram.base || cboard.scratch - cboard.ram.base > cboard.ram.size - NBLOCK * BLOCK) {
        fprintf(stderr, "recorder stubs are not %u bytes each, or the scratch blocks are not in RAM\n", STUB_SIZE);
        return 2;
    }
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (map_region() != 0 || catch_faults() != 0 ||
        map_file(argv[1], cboard.stock_base, cboard.stock_size, &stock_size) ||
        map_file(argv[2], cboard.ours_base, 0, &hs.ours_size) || !(hs.outs = (struct outcome *)buffer(OUTS_SIZE)) ||
        map_run_stack() || add_window(cboard.ram.base, cboard.ram.size))
        return 2;
    hs.im = (struct images){cboard.stock_base, cboard.stock_size, cboard.ours_base, hs.ours_size};
    if (insn_mark(MARK_IMAGES, cboard.stock_base, cboard.stock_base + cboard.stock_size, cboard.ours_base,
                  cboard.ours_base + hs.ours_size) != (long)MARK_ACK) {
        fprintf(stderr, "call_diff: no insn_cap answer to the images: run it under qemu-arm -plugin insn_cap.so\n");
        return 2;
    }
    for (size_t i = 0; i < cboard.nperiph; i++)
        if (add_window(cboard.periph[i].base, cboard.periph[i].size) != 0)
            return 2;
    if (guest_ranges() != 0) {
        fprintf(stderr, "call_diff: insn_cap refused the guest's ranges (errno %d)\n", errno);
        return 2;
    }
    if ((map_path && read_map(map_path) != 0) || !(rows = read_rows(argv[3], &nrows)) || find_seals(hs.show_seals))
        return 2;
    for (size_t i = 0; i < nrows; i++) {
        const struct row *f = &rows[i];
        const struct progress *p = hs.prog;
        unsigned wild = 0;
        if (set_traps(f, 1) != 0 || run_row(f, first, &wild) != 0 || set_traps(f, 0) != 0)
            return 2;
        if (p->tail_given[0] != p->tail_taken[0] || p->tail_given[1] != p->tail_taken[1]) {
            fprintf(stderr, "call_diff: CALLS %s: past %u given %" PRIu64 "/%" PRIu64 ", compared %" PRIu64 "/%" PRIu64
                    " (stock/ours): a harness fault\n", f->name, NCALL, p->tail_given[0], p->tail_given[1],
                    p->tail_taken[0], p->tail_taken[1]);
            return 2;
        }
        int capped = p->str_cut[0] || p->str_cut[1] || p->fmt_alone || p->fmt_alone_ours;
        printf("function %s stock %#" PRIx32 " ours %#" PRIx32 " cases %u mismatches %u faults %u hangs %u wild %u calls %u%s%s\n",
               f->name, f->stock, f->ours, p->k, p->fbad, p->faults, p->hangs, wild, p->calls,
               p->hangs < HANG_CAP ? "" : " CUT at the hang cap", capped ? " CAPPED" : "");
        if (p->worst_c)
            printf("BUDGET %s: largest ours/stock %" PRIu32 "/%" PRIu32 " at case %" PRIu32 ", mismatches where only "
                   "ours hung %u\n", f->name, p->worst_n, p->worst_c, p->worst_k, p->fhung);
        else
            printf("BUDGET %s: largest ours/stock -, mismatches where only ours hung %u\n", f->name, p->fhung);
        if (p->fmt_alone || p->fmt_alone_ours)
            printf("FORMAT %s: stock %u of %u calls, ours %u of %u calls logged the format alone (unreadable, no NUL in "
                   "%u bytes, or a conversion it does not know)\n", f->name, p->fmt_alone, p->calls, p->fmt_alone_ours,
                   p->calls_ours, FMT_CAP);
        printf("HARNESS %s: cases given %u judged %u, outside the guest: stock %" PRIu64 " loads %" PRIu64
               " stores, ours %" PRIu64 " loads %" PRIu64 " stores\n", f->name, p->hgiven, p->hjudged, p->hloads[0],
               p->hstores[0], p->hloads[1], p->hstores[1]);
        if (p->str_cut[0] || p->str_cut[1])
            printf("CAP %s: strings cut at %u B stock %u ours %u over %u cases\n", f->name, STR_CAP, p->str_cut[0],
                   p->str_cut[1], p->k);
        if (p->tail_cases)
            printf("CALLS %s: past %u given %" PRIu64 ", compared %" PRIu64 " over %u cases\n", f->name, NCALL,
                   p->tail_given[0], p->tail_taken[0], p->tail_cases);
        total += p->k;
        bad += p->fbad;
        cut += p->hangs >= HANG_CAP;
        capped_all += capped;
        wild_all += wild;
        judged += p->k > 0 && p->hjudged == p->hgiven;
    }
    printf("ROWS given %zu judged %zu\n", nrows, judged);
    printf("%s TOTAL %u MISMATCH %u FUNCTIONS %zu CUT %u WILD %u", cboard.name, total, bad, nrows, cut, wild_all);
    if (capped_all)
        printf(" CAPPED %u", capped_all);
    printf("\n");
    if (judged == 0 || judged != nrows) {
        fprintf(stderr, "call_diff: judged %zu of %zu rows: no verdict\n", judged, nrows);
        return 2;
    }
    return bad || cut || capped_all ? 1 : 0;
}
