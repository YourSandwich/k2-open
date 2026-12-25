/* CFS main board reference: armlib's printf conversion dispatch as cfs0_153 runs it (0x080031e4-0x080031ff). GPLv3. */
#include "clib.h"

int clib_printf_convert(void *state, int conversion, void *args)
{
    switch (conversion) {
    case 'd':
        return clib_printf_int(state, conversion, args);
    case 'x':
        return clib_printf_hex(state, conversion, args);
    case 'c':
        return clib_printf_char(state, conversion, args);
    case 's':
        return clib_printf_str(state, conversion, args);
    default:
        return 0;
    }
}
