/* mot_023 0x76e2-0x7796, one file as in stock: the reply buffer's appenders out_puts 0x76e2, out_write 0x771e, out_putc
 * 0x774c, out_write2 0x7768 (out_write again, a byte count), with rs485_out_len defined here: GCC forms the address of
 * a variable of its own file once. A string or block that would pass byte 255 is dropped whole. GPLv3. */
#include <string.h>
#include "out.h"

uint16_t rs485_out_len;

void out_puts(const char *s)
{
    uint16_t n = strlen(s);

    if (rs485_out_len + n <= 0xff) {
        memcpy(rs485_out + rs485_out_len, s, n);
        rs485_out_len += n;
    }
}

void out_write(const void *p, uint16_t n)
{
    if (rs485_out_len + n <= 0xff) {
        memcpy(rs485_out + rs485_out_len, p, n);
        rs485_out_len += n;
    }
}

void out_putc(uint8_t c)
{
    uint16_t n = rs485_out_len;

    if (n <= 0xfe) {
        rs485_out[n] = c;
        rs485_out_len = n + 1;
    }
}

void out_write2(const void *p, uint8_t n)
{
    if (rs485_out_len + n <= 0xff) {
        memcpy(rs485_out + rs485_out_len, p, n);
        rs485_out_len += n;
    }
}
