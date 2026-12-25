/* mot_023 0x125e2, Creality's _write in place of WCH's (debug.c): printf's bytes, each through sys.mcu's uart_putc.
 * GPLv3. */
#include "sys.h"

__attribute__((used)) int _write(int fd, char *buf, int size)
{
    int i;

    (void)fd;
    for (i = 0; i < size; i++) {
        sys.mcu->uart_putc(*buf++);
    }
    return size;
}
