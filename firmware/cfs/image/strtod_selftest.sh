#!/bin/bash
# port/strtod.c against this host's C library, on numbers its header promises exactly and on text that is no number.
# usage: firmware/cfs/image/strtod_selftest.sh; exit 0 all equal. Needs cc. GPLv3.
set -euo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd)
dir=$(mktemp -d -- "${XDG_CACHE_HOME:-$HOME/.cache}/strtod_selftest.XXXXXX")
trap 'rm -rf -- "${dir:?}"' EXIT
cat > "$dir/main.c" <<'C'
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int port_atoi(const char *s);
long port_atol(const char *s);
void clib_strtod_core(double *value, const char *s, char **end);

int main(void)
{
    static const char *const doubles[] = {"0", "-0", "1", "0.1", "-12.75", "3.14159265358979", "+7e2", "1e22", "5e-22",
        "123456789012345e7", "9.99e-10", ".5", "5.", "1.5abc", "2e", "2e+", "  42 ", "", "-", ".", "abc", "1.2.3"};
    static const char *const ints[] = {"0", "42", "-17", "+8", "  9x", "", "x", "-", "2147483647", "-2147483648"};
    int failed = 0;

    for (size_t i = 0; i < sizeof doubles / sizeof *doubles; i++) {
        char *end, *want_end;
        double got, want = strtod(doubles[i], &want_end);

        clib_strtod_core(&got, doubles[i], &end);
        if (memcmp(&got, &want, sizeof got) != 0 || end != want_end) {
            printf("FAIL '%s': %.17g to %td, not %.17g to %td\n", doubles[i], got, end - doubles[i], want,
                   want_end - doubles[i]);
            failed = 1;
        }
    }
    for (size_t i = 0; i < sizeof ints / sizeof *ints; i++) {
        if (port_atoi(ints[i]) != atoi(ints[i]) || port_atol(ints[i]) != atol(ints[i])) {
            printf("FAIL '%s': %d, not %d\n", ints[i], port_atoi(ints[i]), atoi(ints[i]));
            failed = 1;
        }
    }
    if (port_atoi("99999999999") != 2147483647 || port_atoi("-99999999999") != -2147483647 - 1) {
        printf("FAIL past the int range\n");
        failed = 1;
    }
    printf("%s\n", failed ? "failed" : "ok");
    return failed;
}
C
cc -std=gnu11 -Wall -Wextra -Werror -Wno-builtin-declaration-mismatch -fno-builtin -Datoi=port_atoi -Datol=port_atol \
    -c -o "$dir/port.o" "$here/port/strtod.c"
cc -std=gnu11 -Wall -Wextra -Werror -fno-builtin -o "$dir/test" "$dir/main.c" "$dir/port.o"
"$dir/test"
