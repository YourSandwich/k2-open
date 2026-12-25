/* const_check's rfd0 row forms (cfs0_selftest.sh, const_rfd0): built as a.o and as b.o (-DSECOND), so its static is
 * in two objects, rows a:selftest_static and b:selftest_static; selftest_pinned_ram is named by a pins table only;
 * selftest_weak_strong is strong in a.o, weak in b.o with a constant stock never loads. */
#include <stdint.h>

__attribute__((used)) static int selftest_static(int x)
{
    return x + 1;
}

#ifndef SECOND
extern uint32_t selftest_pinned_ram;

uint32_t *selftest_pinned_user(void)
{
    return &selftest_pinned_ram;
}

int selftest_weak_strong(int x)
{
    return x + 2;
}
#else
__attribute__((weak)) int selftest_weak_strong(int x)
{
    return x ^ 0x12345678;
}
#endif
