/* xwchc.h against LLVM's decode of every compressed halfword, both ways: a halfword llvm-objdump decodes only with
 * +xwchc decodes here to the same text, every other one is refused (xwchc_test.sh makes the reference).
 * usage: xwchc_test --halfwords > hw.bin | xwchc_test < reference.tsv   (exit 0 pass, 1 not, 2 input) */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "xwchc.h"

#define HALFWORDS 49152u /* the 16-bit encodings: low two bits not 11 */
#define XWCHC 8704u      /* of them, LLVM 23.1.5's Xwchc-only decodes */

static const char *const abi[8] = {"s0", "s1", "a0", "a1", "a2", "a3", "a4", "a5"};

static void text(const struct xwchc *x, char *out, size_t n)
{
    static const char *const op[2][2] = {{"lbu", "lhu"}, {"sb", "sh"}};

    snprintf(out, n, "%s %s, 0x%x(%s)", op[x->store][x->size - 1u], abi[x->reg - 8u], x->off,
             x->base == 2u ? "sp" : abi[x->base - 8u]);
}

static int halfwords(void)
{
    for (unsigned h = 0; h < 0x10000u; h++)
        if ((h & 3u) != 3u && (putchar((int)(h & 0xffu)) == EOF || putchar((int)(h >> 8)) == EOF))
            return 2;
    return fflush(stdout) == 0 ? 0 : 2;
}

int main(int argc, char **argv)
{
    char line[256], got[64];
    unsigned lines = 0, accepted = 0, misses = 0;

    if (argc == 2 && strcmp(argv[1], "--halfwords") == 0)
        return halfwords();
    if (argc != 1) {
        fprintf(stderr, "usage: xwchc_test --halfwords | xwchc_test < reference.tsv\n");
        return 2;
    }
    while (fgets(line, sizeof line, stdin)) {
        char *nl = strchr(line, '\n'), *t1 = strchr(line, '\t'), *t2 = t1 ? strchr(t1 + 1, '\t') : NULL, *end;
        unsigned long h;
        struct xwchc x;
        int want, is;

        if (!nl || !t2) {
            fprintf(stderr, "reference line %u: not three tab-separated fields\n", lines + 1u);
            return 2;
        }
        *nl = *t1 = *t2 = 0;
        h = strtoul(line, &end, 16);
        if (*end || end == line || h > 0xffffu || (h & 3u) == 3u) {
            fprintf(stderr, "reference line %u: '%s' is not a 16-bit encoding\n", lines + 1u, line);
            return 2;
        }
        lines++;
        want = strstr(t2 + 1, "unknown") && !strstr(t1 + 1, "unknown");
        is = xwchc_decode((uint16_t)h, &x);
        if (is) {
            text(&x, got, sizeof got);
            accepted++;
        }
        if (is != want || (is && strcmp(got, t1 + 1) != 0)) {
            if (misses++ < 10u)
                printf("MISS %04lx: decoder '%s', llvm +xwchc '%s', plain '%s'\n", h, is ? got : "refused", t1 + 1,
                       t2 + 1);
        }
    }
    printf("%u halfwords, %u accepted, %u misses\n", lines, accepted, misses);
    return lines == HALFWORDS && accepted == XWCHC && misses == 0 ? 0 : 1;
}
