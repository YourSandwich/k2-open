/* CFS main board reference: armlib's library-space cell addresses as cfs0_153 runs them, errno's (0x08026dc4-0x08026dcb)
 * and the locale block's (0x08026dbc-0x08026dc3). GPLv3. */
#include "clib.h"

struct clib_locale *clib_locale_addr(void)
{
    return &clib_locale;
}

int *__aeabi_errno_addr(void)
{
    return &clib_errno;
}
