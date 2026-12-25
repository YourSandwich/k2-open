/* Per-function differential of a board image: stock's machine code and ours (linked at the board's ours_base) run on
 * the same register inputs and RAM under qemu-arm user mode. usage: fn_diff <stock image> <ours image> <name>=<ours
 * address>...   compares the named functions of the board table; exit 0 all equal, 1 a mismatch, 2 setup.
 * fn_diff --dump <out> <stock image> <name> writes RAM after stock's own run of the row's case 0, alone. */
#include <inttypes.h>
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>

#include "fn_diff.h"
#include "fn_map.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define FLAGS 4u
#define SHOWN 5u
#define OUT_MAX 512u
#define TABLE_MAX 4u

/* RAM offsets of the FORMAT, PRINTF and FPDIGITS cases' data, above the board's own .data and .bss; the memory kinds
 * write below FMT_AT, MEMCPY's destinations from HALF. */
#define HALF 0x500u
#define FMT_AT 0xa00u
#define ARGS_AT 0xb00u
#define STR_AT 0xc00u
#define TARGET_AT 0xd00u
#define RES_AT 0xe00u
#define BUF_AT 0xe40u

struct regs {
    uint32_t r[4];
    uint32_t apsr;
};

struct outcome {
    struct regs r;
    int ended;
    unsigned nout;
    uint32_t out[OUT_MAX][2];
    uint32_t digits_at;
    int32_t ndigits;
    uint8_t digits[32];
};

/* Result registers per kind: bits 0-3 are r0-r3, bit FLAGS the NZCV flags. */
static const unsigned MASK[] = {
    [SHIFT64] = 0x3, [DIVMOD64] = 0xf, [DIVMOD32] = 0x3, [F64_2] = 0x3, [F64_1] = 0x3,
    [F64_CMP] = 1u << FLAGS, [F32_2] = 0x1, [F32_1] = 0x1, [U32_1] = 0x1, [U32_2] = 0x1, [U64_2] = 0x3,
    [NORMALISE] = 0x3, [PACK] = 0x1, [PAD] = 0x1, [FPDIGITS] = 0, [FORMAT] = 0x1, [PRINTF] = 0x1, [MEMCPY] = 0,
    [MEMSET] = 0, [MEMSET_C] = 0x1, [REGION] = 0, [SCATTER] = 0,
};

static const uint64_t ints64[] = {
    0, 1, 2, 3, 7, 10, 16, 1000000007, 0x7fffffff, 0x80000000, 0xffffffff, 0x100000000, 0x100000001,
    0x123456789abcdef0, 0x7fffffffffffffff, 0x8000000000000000, 0xfffffffffffffffe, 0xffffffffffffffff,
};
static const uint64_t doubles[] = {
    0x0000000000000000, 0x8000000000000000, 0x0000000000000001, 0x000fffffffffffff, 0x0010000000000000,
    0x3ff0000000000000, 0xbff0000000000000, 0x3ff0000000000001, 0x3ff8000000000000, 0x3fe0000000000000,
    0x4000000000000000, 0x4024000000000000, 0x3fb999999999999a, 0x3ca0000000000000, 0xbca0000000000000,
    0x3c90000000000000, 0x4340000000000000, 0x43e0000000000000, 0x43efffffffffffff, 0x43f0000000000000,
    0x7fefffffffffffff, 0xffefffffffffffff, 0x7ff0000000000000, 0xfff0000000000000, 0x7ff8000000000000,
    0x7ff0000000000001, 0xfff8000000000000,
};
static const uint32_t floats[] = {
    0x00000000, 0x80000000, 0x00000001, 0x007fffff, 0x00800000, 0x3f800000, 0xbf800000, 0x3f800001, 0x3f000000,
    0x34000000, 0x33800000, 0x4b000000, 0x4b800000, 0x4f7fffff, 0x4f800000, 0x7f7fffff, 0xff7fffff, 0x7f800000,
    0xff800000, 0x7fc00000, 0x7f800001,
};

/* Shift counts with bit 31 set: the helpers' count >= 32 test is signed in stock (blt), negative counts take the
 * other branch. */
static const uint32_t counts[] = {0x80000000, 0x80000020, 0xffffff00, 0xffffffc0, 0xffffffe0, 0xffffffff};

/* float_round's rest codes (fdiv's remainder: 0 exact, the top bit half, more bits above) and their neighbours. */
static const uint32_t rests[] = {0, 1, 0x7fffffff, 0x80000000, 0x80000001, 0xc0000000, 0xfffffffe, 0xffffffff};

static uint8_t *ram, *ram_before, *ram_stock;
static uint32_t rng, ours_size;
static uint32_t out_log[OUT_MAX][2];
static unsigned out_n;
static struct outcome stock_outcome, ours_outcome;
static uint32_t table_stock[TABLE_MAX][4], table_case[TABLE_MAX][4];
static jmp_buf landing;

/* call4 passes in[0-3] in r0-r3 and in[4-7] on the stack, calls entry and stores r0-r3 and APSR: C cannot read a
 * result's r2-r3 beside r0-r1 nor the flags a comparison helper returns, so this one call is assembly. */
void call4(uint32_t entry, const uint32_t *in, struct regs *out);
__asm__(".text\n"
        ".syntax unified\n"
        ".thumb\n"
        ".global call4\n"
        ".type call4, %function\n"
        ".thumb_func\n"
        "call4:\n"
        "    push {r4, r5, r6, lr}\n"
        "    mov r4, r0\n"
        "    mov r5, r2\n"
        "    mov r6, r1\n"
        "    sub sp, #16\n"
        "    ldr r0, [r6, #16]\n"
        "    str r0, [sp, #0]\n"
        "    ldr r0, [r6, #20]\n"
        "    str r0, [sp, #4]\n"
        "    ldr r0, [r6, #24]\n"
        "    str r0, [sp, #8]\n"
        "    ldr r0, [r6, #28]\n"
        "    str r0, [sp, #12]\n"
        "    ldm r6, {r0, r1, r2, r3}\n"
        "    blx r4\n"
        "    add sp, #16\n"
        "    mrs r4, apsr\n"
        "    stm r5, {r0, r1, r2, r3, r4}\n"
        "    pop {r4, r5, r6, pc}\n");

/* The output recorder: a trapped character output routine and the out argument of PAD and FORMAT cases. */
static int rec_out(int c, void *stream)
{
    if (out_n < OUT_MAX) {
        out_log[out_n][0] = (uint32_t)c;
        out_log[out_n][1] = (uint32_t)(uintptr_t)stream;
    }
    out_n++;
    return c;
}

static uint32_t next(void)
{
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}

static uint64_t next64(void)
{
    uint64_t hi = next();
    return hi << 32 | next();
}

/* A double with a random sign and mantissa and an exponent within span of bias (the arithmetic's usual range). */
static uint64_t near_double(uint32_t bias, uint32_t span)
{
    uint64_t exp = bias + next() % (2 * span + 1) - span;
    return (uint64_t)(next() & 1) << 63 | (exp & 0x7ff) << 52 | (next64() & 0xfffffffffffffull);
}

static uint32_t near_float(uint32_t bias, uint32_t span)
{
    uint32_t exp = bias + next() % (2 * span + 1) - span;
    return (next() & 1) << 31 | (exp & 0xff) << 23 | (next() & 0x7fffff);
}

static void split(uint64_t v, uint32_t *lo, uint32_t *hi)
{
    *lo = (uint32_t)v;
    *hi = (uint32_t)(v >> 32);
}

/* Random bytes below FMT_AT, so that every byte a memory kind writes, or fails to write, shows in the RAM compare. */
static void fill_ram(void)
{
    for (uint32_t i = 0; i < FMT_AT; i += 4) {
        uint32_t w = next();
        memcpy(ram + i, &w, sizeof w);
    }
}

/* A region entry's load, run and size: a word-aligned source in the stock image, a run address in RAM below FMT_AT. */
static void region(uint32_t e[3])
{
    e[2] = 4 * (next() % 129);
    e[1] = board.ram_base + 4 * (next() % ((FMT_AT - e[2]) / 4 + 1));
    e[0] = board.stock_base + 4 * (next() % ((board.stock_size - e[2]) / 4 + 1));
}

/* A finite double for the digit generator and the float formats: an edge (any sign) or a random exponent. */
static uint64_t finite_double(unsigned k)
{
    uint64_t v = k % 4 == 0 ? doubles[k / 4 % COUNT(doubles)] : k % 4 == 1 ? near_double(0x3ff, 24)
                                                                           : near_double(0x3ff, 0x3fe);
    return (v >> 52 & 0x7ff) == 0x7ff ? v & 0x800fffffffffffffull : v;
}

/* Arguments of a FORMAT (va_list block) or PRINTF (r1-r3, then the stack) case; 64-bit ones on an even word of the
 * block, or on r2-r3 or an 8-byte stack slot for printf. */
static size_t format_args(enum kind kind, const char *args, size_t slen, uint32_t *words, size_t max)
{
    size_t n = 0;

    for (; *args && n + (*args == 'L' || *args == 'D' ? 3u : 1u) <= max; args++) {
        uint64_t v;
        switch (*args) {
        case 'i':
            words[n++] = next() % 4 == 0 ? (uint32_t)ints64[next() % COUNT(ints64)] : next() >> next() % 32;
            if (next() % 2)
                words[n - 1] = 0u - words[n - 1];
            break;
        case 'w':
            words[n++] = (uint32_t)((int32_t)(next() % 61) - 30);
            break;
        case 'u':
            words[n++] = next() % 4 == 0 ? (uint32_t)ints64[next() % COUNT(ints64)] : next() >> next() % 32;
            break;
        case 'c':
            words[n++] = next();
            break;
        case 's':
            words[n++] = board.ram_base + STR_AT + next() % (uint32_t)(slen + 1);
            break;
        case 'n':
            words[n] = board.ram_base + TARGET_AT + 8 * (uint32_t)(n % 16);
            n++;
            break;
        case 'L':
        case 'D':
            if (n % 2 == (kind == PRINTF ? 0u : 1u))
                words[n++] = 0xdeadbeef;
            v = *args == 'D' ? finite_double(next()) : next() % 4 == 0 ? ints64[next() % COUNT(ints64)]
                                                                       : next64() >> next() % 64;
            split(v, &words[n], &words[n + 1]);
            n += 2;
            break;
        }
    }
    return n;
}

/* The k-th input vector of a kind: edge pairs first (every pair once), then random and near-edge values. SCATTER's
 * input is the region table, written into the stock image for both runs; case 0 is stock's own table. */
static int setup(enum kind kind, unsigned k, uint32_t in[8])
{
    const size_t ni = COUNT(ints64), nd = COUNT(doubles), nf = COUNT(floats);
    uint64_t a, b;
    uint32_t len;

    memset(in, 0, 8 * sizeof in[0]);
    switch (kind) {
    case SHIFT64:
        split(k % 4 == 0 ? ints64[k / 4 / 64 % ni] : next64(), &in[0], &in[1]);
        in[2] = k % 4 < 2 ? k / 4 % 64 : k % 4 == 2 ? 64 + next() % 960
                : k / 4 % 2 ? 0x80000000u | next() : counts[k / 8 % COUNT(counts)];
        break;
    case DIVMOD64:
        a = k < ni * ni ? ints64[k % ni] : next64() >> next() % 64;
        b = k < ni * ni ? ints64[k / ni] : next() % 16 == 0 ? 0 : next64() >> next() % 64;
        split(a, &in[0], &in[1]);
        split(b, &in[2], &in[3]);
        break;
    case DIVMOD32:
        in[0] = k < ni * ni ? (uint32_t)ints64[k % ni] : next() >> next() % 32;
        in[1] = k < ni * ni ? (uint32_t)ints64[k / ni] : next() % 16 == 0 ? 0 : next() >> next() % 32;
        break;
    case F64_2:
    case F64_CMP:
        if (k < nd * nd) {
            a = doubles[k % nd];
            b = doubles[k / nd];
        } else {
            a = k % 3 == 0 ? next64() : near_double(0x3ff, 60);
            b = k % 3 == 0 ? next64() : k % 3 == 1 ? near_double(0x3ff, 60) : (a ^ 1ull << 63) + (int)(next() % 8) - 4;
            b = kind == F64_CMP && k % 7 == 0 ? a : b;
        }
        split(a, &in[0], &in[1]);
        split(b, &in[2], &in[3]);
        break;
    case F64_1:
        split(k < nd ? doubles[k] : k % 3 == 0 ? next64() : k % 3 == 1 ? near_double(0x43d, 12)
                                                                            : near_double(0x3ff, 60), &in[0], &in[1]);
        break;
    case F32_2:
        in[0] = k < nf * nf ? floats[k % nf] : k % 2 ? next() : near_float(0x7f, 30);
        in[1] = k < nf * nf ? floats[k / nf] : k % 2 ? next() : near_float(0x7f, 30);
        break;
    case F32_1:
        in[0] = k < nf ? floats[k] : k % 3 == 0 ? next() : k % 3 == 1 ? near_float(0x8e, 20) : near_float(0x7f, 30);
        break;
    case U32_1:
        in[0] = k < ni ? (uint32_t)ints64[k] : next() >> next() % 32;
        break;
    case U32_2:
        in[0] = k % 3 == 0 ? (uint32_t)ints64[next() % ni] : next();
        in[1] = k % 2 ? rests[next() % COUNT(rests)] : next();
        break;
    case U64_2:
        split(k < ni * ni ? ints64[k % ni] : next64() >> next() % 64, &in[0], &in[1]);
        split(k < ni * ni ? ints64[k / ni] : k % 4 == 0 ? 1ull << 63 : next64(), &in[2], &in[3]);
        break;
    case NORMALISE:
        split(k % 8 == 0 ? 0 : next64() >> next() % 64, &in[0], &in[1]);
        split(k % 3 == 0 ? 0 : next64() >> next() % 64, &in[2], &in[3]);
        in[5] = k % 2 ? 0x80000000u : 0;
        in[6] = k % 16 == 0 ? next() : (uint32_t)(0x3ff + (int32_t)(next() % 0x900) - 0x480);
        break;
    case PACK:
        in[0] = k % 8 == 0 ? 0 : next() >> next() % 32;
        in[1] = k % 3 == 0 ? 0 : next() >> next() % 32;
        in[2] = k % 2 ? 0x80000000u : 0;
        in[3] = (uint32_t)((int32_t)(next() % 400) - 100);
        break;
    case PAD:
        in[0] = (uint32_t)((int32_t)(next() % 46) - 5);
        in[1] = (next() & 0x3ffffu) | (k % 4 == 1 ? 0x2000u : 0) | (k % 4 == 2 ? 0x10000u : 0);
        in[2] = next();
        in[3] = (uint32_t)(uintptr_t)rec_out;
        break;
    case FPDIGITS:
        a = finite_double(k) & ~(1ull << 63);
        split(a, &in[2], &in[3]);
        in[0] = board.ram_base + RES_AT;
        in[1] = board.ram_base + BUF_AT;
        in[5] = k % 2;
        in[4] = in[5] ? next() % 31 : 1 + next() % 17;
        break;
    case FORMAT:
    case PRINTF: {
        const struct format *fm = &formats[k % nformats];
        uint32_t words[24];
        size_t slen = next() % 25, n;

        for (size_t i = 0; i < slen; i++)
            ram[STR_AT + i] = (uint8_t)(32 + next() % 95);
        ram[STR_AT + slen] = 0;
        in[0] = fm->stock;
        if (!fm->stock) {
            memcpy(ram + FMT_AT, fm->text, strlen(fm->text) + 1);
            in[0] = board.ram_base + FMT_AT;
        }
        memset(words, 0, sizeof words);
        n = format_args(kind, fm->args, slen, words, kind == PRINTF ? 7 : COUNT(words));
        if (kind == FORMAT) {
            memcpy(ram + ARGS_AT, words, n * sizeof words[0]);
            in[1] = board.ram_base + ARGS_AT;
            in[2] = board.ram_base;
            in[3] = (uint32_t)(uintptr_t)rec_out;
        } else {
            memcpy(&in[1], words, 7 * sizeof words[0]);
        }
        break;
    }
    case MEMCPY:
        fill_ram();
        len = k % 2 ? next() % 10 : next() % 257;
        in[0] = HALF + next() % (HALF - len);
        in[1] = next() % (HALF - len);
        if (k % 4 == 0) {
            in[0] &= ~3u;
            in[1] &= ~3u;
        }
        in[0] += board.ram_base;
        in[1] += board.ram_base;
        in[2] = len;
        break;
    case MEMSET:
    case MEMSET_C:
        fill_ram();
        len = k % 2 ? next() % 10 : next() % 257;
        in[0] = board.ram_base + next() % (FMT_AT - len);
        in[kind == MEMSET ? 1 : 2] = len;
        in[kind == MEMSET ? 2 : 1] = next();
        break;
    case REGION:
        fill_ram();
        region(in);
        break;
    case SCATTER:
        fill_ram();
        for (unsigned e = 0; e < board.table_entries; e++) {
            if (k == 0) {
                memcpy(table_case[e], table_stock[e], sizeof table_case[e]);
            } else {
                region(table_case[e]);
                table_case[e][3] = table_stock[next() % board.table_entries][3];
            }
        }
        return write_stock(board.table, table_case, 16 * board.table_entries);
    }
    return 0;
}

static int map_ram(void)
{
    void *want = (void *)(uintptr_t)board.ram_base;

    ram = mmap(want, board.ram_size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    ram_before = malloc(board.ram_size);
    ram_stock = malloc(board.ram_size);
    if (ram != want || !ram_before || !ram_stock) {
        fprintf(stderr, "RAM mapped at %p, not %p, or no buffers\n", (void *)ram, want);
        return -1;
    }
    return 0;
}

static void land(void)
{
    longjmp(landing, 1);
}

/* 1 when the call ended at a landing instead of returning: stock's __scatterload never returns and leaves r4-r6
 * changed, so its run unwinds by longjmp. */
static int call_or_land(uint32_t entry, const uint32_t in[8], struct regs *r)
{
    if (setjmp(landing))
        return 1;
    call4(entry, in, r);
    return 0;
}

static int readable(uint32_t at, uint32_t n)
{
    return (at >= board.stock_base && at - board.stock_base + n <= board.stock_size) ||
           (at >= board.ours_base && at - board.ours_base + n <= ours_size) ||
           (at >= board.ram_base && at - board.ram_base + n <= board.ram_size);
}

static void run(const struct fn *f, uint32_t entry, const uint32_t in[8], struct outcome *o)
{
    out_n = 0;
    o->ndigits = 0;
    o->digits_at = 0;
    memset(o->digits, 0, sizeof o->digits);
    memset(&o->r, 0, sizeof o->r);
    o->ended = call_or_land(entry, in, &o->r);
    o->nout = out_n;
    memcpy(o->out, out_log, sizeof out_log);
    if (f->kind == FPDIGITS) {
        uint32_t *res = (uint32_t *)(ram + RES_AT);
        /* The digits pointer of the zero case points at each image's own "0": compared by its text, not its address. */
        o->ndigits = (int32_t)res[2];
        o->digits_at = res[0] - board.ram_base < board.ram_size ? res[0] : 0xffffffffu;
        memset(o->digits, 0, sizeof o->digits);
        if (o->ndigits > 0 && o->ndigits <= (int32_t)sizeof o->digits && readable(res[0], (uint32_t)o->ndigits))
            memcpy(o->digits, (void *)(uintptr_t)res[0], (size_t)o->ndigits);
        res[0] = 0;
    }
}

static unsigned compare(const struct fn *f, unsigned k, const uint32_t in[8], const struct outcome *s,
                        const struct outcome *o, unsigned shown)
{
    unsigned mask = MASK[f->kind], bad = 0, n;
    char what[200] = "";

    for (unsigned i = 0; i < 4; i++)
        bad |= (mask >> i & 1) && s->r.r[i] != o->r.r[i];
    if (mask >> FLAGS & 1)
        bad = (s->r.apsr >> 30 & 1) != (o->r.r[0] == 0) || (s->r.apsr >> 29 & 1) != ((int32_t)o->r.r[0] >= 0);
    if (bad)
        snprintf(what, sizeof what, "stock %08" PRIx32 " %08" PRIx32 " %08" PRIx32 " %08" PRIx32 " nzcv %" PRIx32
                 ", ours %08" PRIx32 " %08" PRIx32 " %08" PRIx32 " %08" PRIx32 " nzcv %" PRIx32,
                 s->r.r[0], s->r.r[1], s->r.r[2], s->r.r[3], s->r.apsr >> 28, o->r.r[0], o->r.r[1], o->r.r[2],
                 o->r.r[3], o->r.apsr >> 28);
    else if (s->ended != o->ended)
        snprintf(what, sizeof what, "ended at a landing: stock %d ours %d", s->ended, o->ended);
    else if (s->nout != o->nout)
        snprintf(what, sizeof what, "output count stock %u ours %u", s->nout, o->nout);
    else if (s->ndigits != o->ndigits || s->digits_at != o->digits_at || memcmp(s->digits, o->digits, 32) != 0)
        snprintf(what, sizeof what, "digits stock %d at %#" PRIx32 " '%.32s', ours %d at %#" PRIx32 " '%.32s'",
                 (int)s->ndigits, s->digits_at, (const char *)s->digits, (int)o->ndigits, o->digits_at,
                 (const char *)o->digits);
    else {
        n = s->nout < OUT_MAX ? s->nout : OUT_MAX;
        for (unsigned i = 0; i < n && !what[0]; i++)
            if (s->out[i][0] != o->out[i][0] || (f->kind != PRINTF && s->out[i][1] != o->out[i][1]))
                snprintf(what, sizeof what, "output %u stock %#" PRIx32 "/%#" PRIx32 " ours %#" PRIx32 "/%#" PRIx32,
                         i, s->out[i][0], s->out[i][1], o->out[i][0], o->out[i][1]);
        if (!what[0] && memcmp(ram, ram_stock, board.ram_size) != 0) {
            size_t i = 0;
            while (ram[i] == ram_stock[i])
                i++;
            snprintf(what, sizeof what, "RAM %#" PRIx32 " stock %#x ours %#x", board.ram_base + (uint32_t)i,
                     ram_stock[i], ram[i]);
        }
    }
    if (!what[0])
        return 0;
    if (shown < SHOWN) {
        printf("MISMATCH %s case %u in %08" PRIx32 " %08" PRIx32 " %08" PRIx32 " %08" PRIx32 ": %s", f->name, k,
               in[0], in[1], in[2], in[3], what);
        if (f->kind == FORMAT || f->kind == PRINTF)
            printf(" (format \"%s\")", formats[k % nformats].text);
        printf("\n");
    }
    return 1;
}

/* --dump: stock's run of the named row's case 0 alone, then all of RAM into out; a SCATTER row must end at a landing,
 * as stock's __scatterload does once it has walked its table. */
static int dump(const char *out, const char *image, const char *name)
{
    uint32_t stock_size, in[8];
    size_t i = 0, n;
    FILE *f;

    while (i < nfns && strcmp(fns[i].name, name) != 0)
        i++;
    if (i == nfns) {
        fprintf(stderr, "no row %s in %s's table\n", name, board.name);
        return 2;
    }
    if (map_file(image, board.stock_base, board.stock_size, &stock_size) || map_ram() ||
        install_traps(board.traps, board.ntraps, (uint32_t)(uintptr_t)rec_out) ||
        install_traps(board.ends, board.nends, (uint32_t)(uintptr_t)land))
        return 2;
    memcpy(table_stock, (const void *)(uintptr_t)board.table, 16 * board.table_entries);
    rng = (0x9e3779b9u ^ (uint32_t)i << 24) | 1u;
    if (setup(fns[i].kind, 0, in) != 0)
        return 2;
    run(&fns[i], fns[i].stock | 1u, in, &stock_outcome);
    if (fns[i].kind == SCATTER && !stock_outcome.ended) {
        fprintf(stderr, "%s returned instead of ending at a landing\n", name);
        return 2;
    }
    f = fopen(out, "wb");
    if (!f) {
        fprintf(stderr, "cannot open %s\n", out);
        return 2;
    }
    n = fwrite(ram, 1, board.ram_size, f);
    if (fclose(f) != 0 || n != board.ram_size) {
        fprintf(stderr, "cannot write %s\n", out);
        return 2;
    }
    printf("dump %s case 0 ended %d: RAM %#" PRIx32 "+%#" PRIx32 " in %s\n", name, stock_outcome.ended, board.ram_base,
           board.ram_size, out);
    return 0;
}

int main(int argc, char **argv)
{
    unsigned total = 0, bad = 0, ran = 0;
    uint32_t stock_size;

    if (board.table_entries > TABLE_MAX || board.table < board.stock_base ||
        board.table - board.stock_base + 16 * board.table_entries > board.stock_size) {
        fprintf(stderr, "region table %#" PRIx32 " of %u entries is not in the stock image\n", board.table,
                board.table_entries);
        return 2;
    }
    if (argc == 5 && strcmp(argv[1], "--dump") == 0)
        return dump(argv[2], argv[3], argv[4]);
    if (argc < 4) {
        fprintf(stderr, "usage: fn_diff <stock image> <ours image> <name>=<ours address>... | fn_diff --dump <out> "
                        "<stock image> <name>\n");
        return 2;
    }
    if (map_file(argv[1], board.stock_base, board.stock_size, &stock_size) ||
        map_file(argv[2], board.ours_base, 0, &ours_size) || map_ram() ||
        install_traps(board.traps, board.ntraps, (uint32_t)(uintptr_t)rec_out) ||
        install_traps(board.ends, board.nends, (uint32_t)(uintptr_t)land))
        return 2;
    memcpy(table_stock, (const void *)(uintptr_t)board.table, 16 * board.table_entries);
    for (int a = 3; a < argc; a++) {
        const char *eq = strchr(argv[a], '=');
        char *end = NULL;
        unsigned long long addr = eq ? strtoull(eq + 1, &end, 0) : 0;
        size_t i = 0;
        while (i < nfns && !(eq && strlen(fns[i].name) == (size_t)(eq - argv[a]) &&
                             !strncmp(fns[i].name, argv[a], (size_t)(eq - argv[a]))))
            i++;
        if (!eq || !end || *end || addr == 0 || addr > 0xffffffffull || i == nfns || fns[i].ours) {
            fprintf(stderr, "bad, unknown or repeated function %s\n", argv[a]);
            return 2;
        }
        fns[i].ours = (uint32_t)addr | 1u;
    }
    for (size_t i = 0; i < nfns; i++) {
        struct fn *f = &fns[i];
        unsigned fbad = 0;
        if (!f->ours)
            continue;
        for (unsigned k = 0; k < board.cases; k++) {
            uint32_t in[8];
            rng = (0x9e3779b9u ^ (uint32_t)i << 24 ^ k << 1) | 1u;
            if (setup(f->kind, k, in) != 0)
                return 2;
            memcpy(ram_before, ram, board.ram_size);
            run(f, f->stock | 1u, in, &stock_outcome);
            memcpy(ram_stock, ram, board.ram_size);
            memcpy(ram, ram_before, board.ram_size);
            run(f, f->ours, in, &ours_outcome);
            fbad += compare(f, k, in, &stock_outcome, &ours_outcome, fbad);
            memcpy(ram, ram_before, board.ram_size);
        }
        if (f->kind == SCATTER && write_stock(board.table, table_stock, 16 * board.table_entries) != 0)
            return 2;
        printf("function %s stock %#" PRIx32 " ours %#" PRIx32 " cases %u mismatches %u\n", f->name, f->stock,
               f->ours & ~1u, board.cases, fbad);
        total += board.cases;
        bad += fbad;
        ran++;
    }
    printf("%s TOTAL %u MISMATCH %u FUNCTIONS %u\n", board.name, total, bad, ran);
    return bad ? 1 : 0;
}
