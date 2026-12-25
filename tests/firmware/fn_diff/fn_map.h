/* Mapping helpers of the per-function differentials (fn_diff.c, call_diff.c): an image file mapped at its own
 * address, private writes into a mapped image, and the ldr.w pc traps that reroute an entry. */
#ifndef FN_MAP_H
#define FN_MAP_H

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#define PAGE 0x1000u

static inline int map_file(const char *path, uint32_t base, uint32_t want, uint32_t *size)
{
    struct stat st;
    int fd = open(path, O_RDONLY);

    if (fd < 0 || fstat(fd, &st) != 0) {
        fprintf(stderr, "%s: %s\n", path, strerror(errno));
        return -1;
    }
    if (st.st_size <= 0 || st.st_size > 0x1000000 || (want && st.st_size != (off_t)want)) {
        fprintf(stderr, "%s: %lld bytes, want %" PRIu32 "\n", path, (long long)st.st_size, want);
        close(fd);
        return -1;
    }
    size_t len = ((size_t)st.st_size + PAGE - 1) & ~(size_t)(PAGE - 1);
    void *p = mmap((void *)(uintptr_t)base, len, PROT_READ | PROT_EXEC, MAP_PRIVATE, fd, 0);
    close(fd);
    if (p != (void *)(uintptr_t)base) {
        fprintf(stderr, "%s: mapped at %p, not %#" PRIx32 "\n", path, p, base);
        return -1;
    }
    *size = (uint32_t)st.st_size;
    return 0;
}

/* Writes into an image's private mapping: only the pages written turn writable, and back. */
static inline int write_stock(uint32_t at, const void *src, size_t n)
{
    uint8_t *p = (uint8_t *)(uintptr_t)at, *page = (uint8_t *)(uintptr_t)(at & ~(PAGE - 1));
    size_t len = ((size_t)(p + n - page) + PAGE - 1) & ~(size_t)(PAGE - 1);

    if (mprotect(page, len, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) {
        fprintf(stderr, "write %#" PRIx32 ": %s\n", at, strerror(errno));
        return -1;
    }
    memcpy(p, src, n);
    __builtin___clear_cache((char *)p, (char *)p + n);
    return mprotect(page, len, PROT_READ | PROT_EXEC);
}

/* ldr.w pc, [pc, #imm] at each entry, the literal after it holding target. */
static inline int install_traps(const uint32_t *entries, size_t n, uint32_t target)
{
    for (size_t i = 0; i < n; i++) {
        uint16_t insn[2] = {0xf8df, (uint16_t)(0xf000u | (entries[i] % 4u ? 2u : 0u))};
        uint8_t code[8];

        memcpy(code, insn, sizeof insn);
        memcpy(code + 4, &target, sizeof target);
        if (write_stock(entries[i], code, sizeof code) != 0)
            return -1;
    }
    return 0;
}

#endif
