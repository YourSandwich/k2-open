/* CFS main board reference: armlib's memory and string functions as cfs0_153 runs them (0x08026928-0x08026db1 and
 * 0x08027034-0x080270af), in their own algorithms: word steps on aligned data, unaligned word loads where stock
 * makes them, the same block sizes and tails. GPLv3. */
#include "clib.h"

/* always_inline: stock has no such helper (its word accesses are inline), and the build's -fno-inline would call it */
static inline __attribute__((always_inline)) uint32_t load_word(const unsigned char *p)
{
    return *(const clib_word *)p;
}

static inline __attribute__((always_inline)) void store_word(unsigned char *p, uint32_t w)
{
    *(clib_word *)p = w;
}

static uint32_t load_unaligned(const unsigned char *p)
{
    return ((const clib_uword *)p)->v;
}

static int order_words(uint32_t a, uint32_t b)
{
    return __builtin_bswap32(a) > __builtin_bswap32(b) ? 1 : -1;
}

char *strchr(const char *s, int c)
{
    const unsigned char *p = (const unsigned char *)s;
    unsigned char want = (unsigned char)c;

    for (;; p++) {
        if (*p == want)
            return (char *)p;
        if (*p == 0)
            return 0;
    }
}

int memcmp(const void *a, const void *b, size_t n)
{
    const unsigned char *pa = a;
    const unsigned char *pb = b;

    if ((((uintptr_t)pa | (uintptr_t)pb) & 3) == 0)
        for (; n >= 4; n -= 4, pa += 4, pb += 4)
            if (load_word(pa) != load_word(pb))
                return order_words(load_word(pa), load_word(pb));
    for (; n != 0; n--, pa++, pb++)
        if (*pa != *pb)
            return *pa - *pb;
    return 0;
}

char *strcpy(char *dst, const char *src)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;

    if ((((uintptr_t)d | (uintptr_t)s) & 3) == 0) {
        for (;; s += 4, d += 4) {
            uint32_t w = load_word(s);

            if (CLIB_ZERO_LANES(w) != 0) {
                for (;; w >>= 8) {
                    *d++ = (unsigned char)w;
                    if ((w & 0xff) == 0)
                        return dst;
                }
            }
            store_word(d, w);
        }
    }
    while ((*d++ = *s++) != 0)
        ;
    return dst;
}

size_t strlen(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;

    for (; ((uintptr_t)p & 3) != 0; p++)
        if (*p == 0)
            return (size_t)(p - (const unsigned char *)s);
    for (;; p += 4) {
        uint32_t zero = CLIB_ZERO_LANES(load_word(p));
        size_t at = (size_t)(p - (const unsigned char *)s);

        if (zero & 0x80u)
            return at;
        if (zero & 0x8000u)
            return at + 1;
        if (zero & 0x800000u)
            return at + 2;
        if (zero != 0)
            return at + 3;
    }
}

/* A word holding a NUL returns, lane by lane, the difference of its low 8, 16 or 24 bits or of its top bytes:
 * sign-correct, not a byte difference, as stock returns it. */
int strncmp(const char *a, const char *b, size_t n)
{
    const unsigned char *pa = (const unsigned char *)a;
    const unsigned char *pb = (const unsigned char *)b;

    if ((((uintptr_t)pa | (uintptr_t)pb) & 3) == 0) {
        for (; n >= 4; n -= 4, pa += 4, pb += 4) {
            uint32_t wa = load_word(pa), wb = load_word(pb);
            uint32_t zero = CLIB_ZERO_LANES(wa);
            int diff;

            if (zero == 0) {
                if (wa != wb)
                    return order_words(wa, wb);
                continue;
            }
            diff = (int)((wa & 0xffu) - (wb & 0xffu));
            if (diff != 0 || (zero << 24) != 0)
                return diff;
            diff = (int)((wa & 0xffffu) - (wb & 0xffffu));
            if (diff != 0 || (zero << 16) != 0)
                return diff;
            diff = (int)((wa & 0xffffffu) - (wb & 0xffffffu));
            if (diff != 0 || (zero << 8) != 0)
                return diff;
            return (int)((wa >> 24) - (wb >> 24));
        }
    }
    for (; n != 0; n--, pa++, pb++)
        if (*pa == 0 || *pa != *pb)
            return *pa - *pb;
    return 0;
}

char *strcat(char *dst, const char *src)
{
    char *d = dst;

    while (*d != 0)
        d++;
    while ((*d++ = *src++) != 0)
        ;
    return dst;
}

void __aeabi_memcpy4(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;

    for (; n >= 32; n -= 32, d += 32, s += 32) {
        uint32_t w0 = load_word(s), w1 = load_word(s + 4), w2 = load_word(s + 8), w3 = load_word(s + 12);

        store_word(d, w0);
        store_word(d + 4, w1);
        store_word(d + 8, w2);
        store_word(d + 12, w3);
        w0 = load_word(s + 16);
        w1 = load_word(s + 20);
        w2 = load_word(s + 24);
        w3 = load_word(s + 28);
        store_word(d + 16, w0);
        store_word(d + 20, w1);
        store_word(d + 24, w2);
        store_word(d + 28, w3);
    }
    if (n & 16) {
        uint32_t w0 = load_word(s), w1 = load_word(s + 4), w2 = load_word(s + 8), w3 = load_word(s + 12);

        store_word(d, w0);
        store_word(d + 4, w1);
        store_word(d + 8, w2);
        store_word(d + 12, w3);
        d += 16;
        s += 16;
    }
    if (n & 8) {
        uint32_t w0 = load_word(s), w1 = load_word(s + 4);

        store_word(d, w0);
        store_word(d + 4, w1);
        d += 8;
        s += 8;
    }
    if (n & 4) {
        store_word(d, load_word(s));
        d += 4;
        s += 4;
    }
    if (n & 2) {
        *(clib_half *)d = *(const clib_half *)s;
        d += 2;
        s += 2;
    }
    if (n & 1)
        *d = *s;
}

void __aeabi_memcpy(void *dest, const void *src, size_t n)
{
    unsigned char *d = dest;
    const unsigned char *s = src;

    if (n > 3) {
        for (; ((uintptr_t)d & 3) != 0; n--)
            *d++ = *s++;
        if (((uintptr_t)s & 3) == 0) {
            __aeabi_memcpy4(d, s, n);
            return;
        }
        for (; n >= 8; n -= 8, d += 8, s += 8) {
            uint32_t w0 = load_unaligned(s), w1 = load_unaligned(s + 4);

            store_word(d, w0);
            store_word(d + 4, w1);
        }
        if (n & 4) {
            store_word(d, load_unaligned(s));
            d += 4;
            s += 4;
        }
    }
    if (n & 2) {
        unsigned char b0 = s[0], b1 = s[1];

        d[0] = b0;
        d[1] = b1;
        d += 2;
        s += 2;
    }
    if (n & 1)
        *d = *s;
}

/* Copies n bytes down from two word-aligned ends: 16-byte blocks, then 8, 4, 2, 1. */
void clib_copy_back_aligned(unsigned char *d_end, const unsigned char *s_end, size_t n)
{
    for (; n >= 16; n -= 16) {
        uint32_t w0, w1, w2, w3;

        s_end -= 16;
        w0 = load_word(s_end);
        w1 = load_word(s_end + 4);
        w2 = load_word(s_end + 8);
        w3 = load_word(s_end + 12);
        d_end -= 16;
        store_word(d_end, w0);
        store_word(d_end + 4, w1);
        store_word(d_end + 8, w2);
        store_word(d_end + 12, w3);
    }
    if (n & 8) {
        uint32_t w0, w1;

        s_end -= 8;
        w0 = load_word(s_end);
        w1 = load_word(s_end + 4);
        d_end -= 8;
        store_word(d_end, w0);
        store_word(d_end + 4, w1);
    }
    if (n & 4) {
        s_end -= 4;
        d_end -= 4;
        store_word(d_end, load_word(s_end));
    }
    if (n & 2) {
        s_end -= 2;
        d_end -= 2;
        *(clib_half *)d_end = *(const clib_half *)s_end;
    }
    if (n & 1)
        d_end[-1] = s_end[-1];
}

static int no_overlap_forward(const void *dest, const void *src, size_t n)
{
    return (uintptr_t)dest < (uintptr_t)src || n <= (uintptr_t)dest - (uintptr_t)src;
}

void __aeabi_memmove(void *dest, const void *src, size_t n)
{
    unsigned char *d;
    const unsigned char *s;

    if (no_overlap_forward(dest, src, n)) {
        __aeabi_memcpy(dest, src, n);
        return;
    }
    d = (unsigned char *)dest + n;
    s = (const unsigned char *)src + n;
    if (n > 3) {
        for (; ((uintptr_t)d & 3) != 0; n--)
            *--d = *--s;
        if (((uintptr_t)s & 3) == 0) {
            clib_copy_back_aligned(d, s, n);
            return;
        }
        for (; n >= 8; n -= 8) {
            uint32_t w0, w1;

            s -= 4;
            w0 = load_unaligned(s);
            s -= 4;
            w1 = load_unaligned(s);
            d -= 4;
            store_word(d, w0);
            d -= 4;
            store_word(d, w1);
        }
        if (n & 4) {
            s -= 4;
            d -= 4;
            store_word(d, load_unaligned(s));
        }
    }
    if (n & 2) {
        unsigned char b0 = s[-1], b1 = s[-2];

        d[-1] = b0;
        d[-2] = b1;
        d -= 2;
        s -= 2;
    }
    if (n & 1)
        d[-1] = s[-1];
}

void __aeabi_memmove4(void *dest, const void *src, size_t n)
{
    unsigned char *d;
    const unsigned char *s;

    if (no_overlap_forward(dest, src, n)) {
        __aeabi_memcpy4(dest, src, n);
        return;
    }
    d = (unsigned char *)dest + n;
    s = (const unsigned char *)src + n;
    for (; ((uintptr_t)d & 3) != 0; n--)
        *--d = *--s;
    clib_copy_back_aligned(d, s, n);
}

void clib_set_words(void *dest, size_t n, uint32_t pattern)
{
    unsigned char *d = dest;

    for (; n >= 32; n -= 32, d += 32) {
        store_word(d, pattern);
        store_word(d + 4, pattern);
        store_word(d + 8, pattern);
        store_word(d + 12, pattern);
        store_word(d + 16, pattern);
        store_word(d + 20, pattern);
        store_word(d + 24, pattern);
        store_word(d + 28, pattern);
    }
    if (n & 16) {
        store_word(d, pattern);
        store_word(d + 4, pattern);
        store_word(d + 8, pattern);
        store_word(d + 12, pattern);
        d += 16;
    }
    if (n & 8) {
        store_word(d, pattern);
        store_word(d + 4, pattern);
        d += 8;
    }
    if (n & 4) {
        store_word(d, pattern);
        d += 4;
    }
    if (n & 2) {
        *(clib_half *)d = (uint16_t)pattern;
        d += 2;
    }
    if (n & 1)
        *d = (unsigned char)pattern;
}

/* Stock's 0x08026c4e, the shared tail of __aeabi_memset and __aeabi_memclr: bytes up to an aligned word, then words. */
static void set_bytes(unsigned char *d, size_t n, uint32_t pattern)
{
    size_t lead;

    if (n < 4) {
        if (n & 2) {
            d[0] = (unsigned char)pattern;
            d[1] = (unsigned char)pattern;
            d += 2;
        }
        if (n & 1)
            *d = (unsigned char)pattern;
        return;
    }
    lead = (4 - ((uintptr_t)d & 3)) & 3;
    if (lead == 1 || lead == 3)
        *d++ = (unsigned char)pattern;
    if (lead >= 2) {
        *(clib_half *)d = (uint16_t)pattern;
        d += 2;
    }
    clib_set_words(d, n - lead, pattern);
}

void __aeabi_memset(void *dest, size_t n, int c)
{
    uint32_t byte = (uint32_t)c & 0xffu;

    set_bytes(dest, n, byte | byte << 8 | (byte | byte << 8) << 16);
}

void __aeabi_memclr(void *dest, size_t n)
{
    set_bytes(dest, n, 0);
}

void __aeabi_memclr4(void *dest, size_t n)
{
    clib_set_words(dest, n, 0);
}

/* The count is signed as in stock (subs, blt): one with bit 31 set copies nothing. */
char *strncpy(char *dst, const char *src, size_t n)
{
    unsigned char *d = (unsigned char *)dst;
    const unsigned char *s = (const unsigned char *)src;
    int32_t left = (int32_t)n;

    if ((((uintptr_t)d | (uintptr_t)s) & 3) == 0) {
        for (; left >= 4; left -= 4, d += 4, s += 4) {
            uint32_t w = load_word(s);

            if (CLIB_ZERO_LANES(w) != 0)
                break;
            store_word(d, w);
        }
    }
    while (left >= 1) {
        unsigned char c = *s++;

        left--;
        *d++ = c;
        if (c == 0) {
            __aeabi_memclr(d, (size_t)left);
            break;
        }
    }
    return dst;
}

/* Unaligned word loads with no alignment test, as stock: they can read past the NUL, never past its word. */
int strcmp(const char *a, const char *b)
{
    const unsigned char *pa = (const unsigned char *)a;
    const unsigned char *pb = (const unsigned char *)b;

    for (;; pa += 4, pb += 4) {
        uint32_t wa = load_unaligned(pa), wb = load_unaligned(pb);

        if (wa != wb) {
            unsigned lane = (unsigned)__builtin_clz(__builtin_bswap32(wa - wb)) & 24u;
            uint32_t below = lane == 0 ? 0 : 0x01010101u >> (32 - lane);
            int diff = (int)((wa >> lane) & 0xffu) - (int)((wb >> lane) & 0xffu);

            return ((wa - below) & ~wa & below << 7) != 0 ? 0 : diff;
        }
        if (CLIB_ZERO_LANES(wa) != 0)
            return 0;
    }
}
