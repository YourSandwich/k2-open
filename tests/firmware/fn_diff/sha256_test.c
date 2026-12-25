/* sha256.c against FIPS 180-4's example messages (empty, "abc", the 448- and 896-bit ones, a million 'a'), and the
 * 896-bit one fed in two parts at every split point, in the guest call_diff runs in.
 * usage: qemu-arm sha256_test   (exit 0 pass, 1 fail; prints 'sha256_test: N cases, F fail') */
#include <stdio.h>
#include <string.h>

#include "sha256.h"

#define NSPLIT 113u

static const char M448[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
static const char M896[] = "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmn"
                           "hijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu";

static unsigned cases, fails;

static void check(const char *name, struct sha256 *c, const char *want)
{
    uint8_t d[32];
    char hex[65];

    sha256_final(c, d);
    for (unsigned i = 0; i < 32; i++)
        snprintf(hex + 2 * i, 3, "%02x", d[i]);
    cases++;
    if (strcmp(hex, want) != 0) {
        fails++;
        printf("FAIL %s: %s, want %s\n", name, hex, want);
    }
}

static void one(const char *name, const void *msg, size_t n, const char *want)
{
    struct sha256 c;

    sha256_init(&c);
    sha256_update(&c, msg, n);
    check(name, &c, want);
}

int main(void)
{
    static const char want896[] = "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1";
    char a[1000];
    struct sha256 c;

    one("empty", "", 0, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    one("abc", "abc", 3, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    one("448", M448, sizeof M448 - 1, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    one("896", M896, sizeof M896 - 1, want896);
    memset(a, 'a', sizeof a);
    sha256_init(&c);
    for (unsigned i = 0; i < 1000; i++)
        sha256_update(&c, a, sizeof a);
    check("million", &c, "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    for (size_t s = 0; s < NSPLIT; s++) {
        char name[24];
        snprintf(name, sizeof name, "split %zu", s);
        sha256_init(&c);
        sha256_update(&c, M896, s);
        sha256_update(&c, M896 + s, sizeof M896 - 1 - s);
        check(name, &c, want896);
    }
    printf("sha256_test: %u cases, %u fail\n", cases, fails);
    return cases != 5 + NSPLIT || fails ? 1 : 0;
}
