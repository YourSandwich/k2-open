/* CFS main board reference: SEGGER RTT's own small printf as cfs0_153 runs it (0x08025884-0x08025c17): %c %d %u %x %X
 * %s %p %%, flags - 0 + #, width and precision, l and h skipped; output gathered in 64 bytes, then written. Follows
 * SEGGER's RTT, Copyright (c) SEGGER Microcontroller GmbH (BSD, firmware/LICENSE.segger). GPLv3. */
#include "segger_rtt.h"

#define RTT_PRINTF_BUFFER_SIZE 64

__attribute__((nonstring)) const char rtt_hex_digits[16] = "0123456789ABCDEF";

void rtt_store_char(rtt_printf_desc *desc, char c)
{
    unsigned count = desc->count;

    if (count + 1 <= desc->size) {
        desc->buffer[count] = c;
        desc->count = count + 1;
        desc->status = (int)((unsigned)desc->status + 1);
    }
    if (desc->count == desc->size) {
        if (SEGGER_RTT_Write(desc->index, desc->buffer, desc->count) != desc->count)
            desc->status = -1;
        else
            desc->count = 0;
    }
}

static void rtt_pad(rtt_printf_desc *desc, char c, unsigned width, unsigned *field_width)
{
    while (*field_width != 0 && width < *field_width) {
        (*field_width)--;
        rtt_store_char(desc, c);
        if (desc->status < 0)
            break;
    }
}

void rtt_print_unsigned(rtt_printf_desc *desc, unsigned value, unsigned base, unsigned digits, unsigned field_width,
                        unsigned flags)
{
    unsigned number = value;
    unsigned width = 1;
    unsigned digit = 1;

    while (number >= base) {
        number = rtt_udiv(number, base);
        width++;
    }
    if (digits > width)
        width = digits;
    if (!(flags & RTT_PRINTF_LEFT) && field_width != 0)
        rtt_pad(desc, (flags & RTT_PRINTF_ZERO) && digits == 0 ? '0' : ' ', width, &field_width);
    if (desc->status < 0)
        return;
    for (;;) {
        if (digits > 1)
            digits--;
        else if (rtt_udiv(value, digit) < base)
            break;
        digit *= base;
    }
    do {
        unsigned div = rtt_udiv(value, digit);

        value -= div * digit;
        rtt_store_char(desc, rtt_hex_digits[div]);
        if (desc->status < 0)
            break;
        digit = rtt_udiv(digit, base);
    } while (digit != 0);
    if ((flags & RTT_PRINTF_LEFT) && field_width != 0)
        rtt_pad(desc, ' ', width, &field_width);
}

void rtt_print_int(rtt_printf_desc *desc, int value, unsigned base, unsigned digits, unsigned field_width,
                   unsigned flags)
{
    int number = value < 0 ? (int)(0u - (unsigned)value) : value;
    unsigned width = 1;

    while (number >= (int)base) {
        number = rtt_sdiv(number, (int)base);
        width++;
    }
    if (digits > width)
        width = digits;
    if (field_width != 0 && (value < 0 || (flags & RTT_PRINTF_SIGN)))
        field_width--;
    if ((!(flags & RTT_PRINTF_ZERO) || digits != 0) && !(flags & RTT_PRINTF_LEFT))
        rtt_pad(desc, ' ', width, &field_width);
    if (desc->status < 0)
        return;
    if (value < 0) {
        value = (int)(0u - (unsigned)value);
        rtt_store_char(desc, '-');
    } else if (flags & RTT_PRINTF_SIGN) {
        rtt_store_char(desc, '+');
    }
    if (desc->status < 0)
        return;
    if ((flags & (RTT_PRINTF_ZERO | RTT_PRINTF_LEFT)) == RTT_PRINTF_ZERO && digits == 0) {
        rtt_pad(desc, '0', width, &field_width);
        if (desc->status < 0)
            return;
    }
    rtt_print_unsigned(desc, (unsigned)value, base, digits, field_width, flags);
}

int SEGGER_RTT_vprintf(unsigned index, const char *format, va_list *args)
{
    char buffer[RTT_PRINTF_BUFFER_SIZE];
    rtt_printf_desc desc;
    char c;

    desc.buffer = buffer;
    desc.size = sizeof(buffer);
    desc.count = 0;
    desc.status = 0;
    desc.index = index;
    do {
        unsigned flags = 0, field_width = 0, digits = 0;

        c = *format++;
        if (c == '\0')
            break;
        if (c != '%') {
            rtt_store_char(&desc, c);
            continue;
        }
        for (;; format++) {
            c = *format;
            if (c == '-')
                flags |= RTT_PRINTF_LEFT;
            else if (c == '0')
                flags |= RTT_PRINTF_ZERO;
            else if (c == '+')
                flags |= RTT_PRINTF_SIGN;
            else if (c == '#')
                flags |= RTT_PRINTF_HASH;
            else
                break;
        }
        for (; (c = *format) >= '0' && c <= '9'; format++)
            field_width = field_width * 10 + (unsigned)(c - '0');
        if (c == '.')
            while ((c = *++format) >= '0' && c <= '9')
                digits = digits * 10 + (unsigned)(c - '0');
        while (c == 'l' || c == 'h')
            c = *++format;
        switch (c) {
        case 'c':
            rtt_store_char(&desc, (char)va_arg(*args, int));
            break;
        case 'd':
            rtt_print_int(&desc, va_arg(*args, int), 10, digits, field_width, flags);
            break;
        case 'u':
            rtt_print_unsigned(&desc, va_arg(*args, unsigned), 10, digits, field_width, flags);
            break;
        case 'x':
        case 'X':
            rtt_print_unsigned(&desc, va_arg(*args, unsigned), 16, digits, field_width, flags);
            break;
        case 's': {
            const char *s = va_arg(*args, const char *);

            if (s == 0)
                s = "(NULL)";
            while ((c = *s++) != '\0') {
                rtt_store_char(&desc, c);
                if (desc.status < 0)
                    break;
            }
            break;
        }
        case 'p':
            rtt_print_unsigned(&desc, va_arg(*args, unsigned), 16, 8, 8, 0);
            break;
        case '%':
            rtt_store_char(&desc, '%');
            break;
        default:
            break;
        }
        format++;
    } while (desc.status >= 0);
    if (desc.status > 0) {
        if (desc.count != 0)
            SEGGER_RTT_Write(index, buffer, desc.count);
        desc.status = (int)((unsigned)desc.status + desc.count);
    }
    return desc.status;
}

int SEGGER_RTT_printf(unsigned index, const char *format, ...)
{
    va_list args;
    int status;

    va_start(args, format);
    status = SEGGER_RTT_vprintf(index, format, &args);
    va_end(args);
    return status;
}
