/* RFID board reference, MicroLIB part written from the image: the memory copy and fill routines (0x080030fc,
 * 0x08003120, 0x0800312e, 0x08003132). Names: the run-time ABI's and C's. GPLv3. */
#include "microlib.h"

/* Words while both pointers are word-aligned and 4 or more bytes are left, then bytes. */
void __aeabi_memcpy(void *dest, const void *src, size_t n)
{
    uint8_t *d = dest;
    const uint8_t *s = src;

    if ((((uintptr_t)d | (uintptr_t)s) & 3U) == 0U) {
        for (; n >= 4U; n -= 4U) {
            *(uint32_t *)(void *)d = *(const uint32_t *)(const void *)s;
            d += 4;
            s += 4;
        }
    }
    while (n-- != 0U) {
        *d++ = *s++;
    }
}

void __aeabi_memset(void *dest, size_t n, int c)
{
    uint8_t *d = dest;

    while (n-- != 0U) {
        *d++ = (uint8_t)c;
    }
}

void __aeabi_memclr(void *dest, size_t n)
{
    __aeabi_memset(dest, n, 0);
}

void *memset(void *s, int c, size_t n)
{
    __aeabi_memset(s, n, c);
    return s;
}
