/* CFS main board reference: armlib's errno accessors as cfs0_153 runs them (0x08026dcc-0x08026de1), apart from
 * errno.c: in one file clang folds __aeabi_errno_addr's constant return into them and drops stock's call. GPLv3. */
#include "clib.h"

int clib_read_errno(void)
{
    return *__aeabi_errno_addr();
}

void clib_set_errno(int value)
{
    *__aeabi_errno_addr() = value;
}
