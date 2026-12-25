/* Arm MicroLIB's printf of the RFID image with its formatter, float digit generator and padding helpers, written from
 * the image (no Arm file); the names the image strips are ours. Its output routine is the app's fputc, which discards
 * every byte (notes/issues/filament_rack_wrapper.md). */
#include <stdarg.h>

#include "app.h"
#include "microlib_printf.h"

#define FLAG_SPACE 0x1u
#define FLAG_WIDTH 0x2u
#define FLAG_PRECISION 0x4u
#define FLAG_ALT 0x8u
#define FLAG_PLUS 0x800u
#define FLAG_LEFT 0x2000u
#define FLAG_ZERO 0x10000u
#define FLAG_CHARS (FLAG_SPACE | FLAG_ALT | FLAG_PLUS | FLAG_LEFT | FLAG_ZERO)
#define SIZE_SHIFT 20
#define NO_EXPONENT ((int)0x80000000u)

struct __FILE {
    int handle;
};

FILE __stdout;

union dbl {
    double d;
    unsigned long long u;
    struct {
        unsigned lo, hi;
    } w;
};

int pad_before(int width, unsigned flags, FILE *stream, int (*out)(int, FILE *))
{
    int written = 0;
    int fill = flags & FLAG_ZERO ? '0' : ' ';

    if (!(flags & FLAG_LEFT))
        while (--width >= 0) {
            out(fill, stream);
            written++;
        }
    return written;
}

int pad_after(int width, unsigned flags, FILE *stream, int (*out)(int, FILE *))
{
    int written = 0;

    if (flags & FLAG_LEFT)
        while (--width >= 0) {
            out(' ', stream);
            written++;
        }
    return written;
}

/* Up to 17 decimal digits of value, scaled by 10^-precision (mode 1, fixed) or to precision significant digits (mode
 * 0): the decimal exponent is estimated from the binary one (0x4d10 is log10(2) in 16.16) and corrected by retrying. */
void fp_digits(struct fp_digits_result *result, char *buffer, double value, int precision, int mode)
{
    union dbl v = {.d = value};
    int exponent = 0, scale, n, i, count;
    double power5, square, power2, scaled;
    unsigned long long integer;

    if ((v.w.lo | v.w.hi) == 0) {
        result->count = 1;
        result->digits = "0";
        result->mode = mode;
        result->exponent = mode == 1 ? ~precision : 0;
        return;
    }
    exponent = ((int)(v.w.hi >> 20) - 0x3ff) * 0x4d10 >> 16;
    for (;;) {
        scale = mode == 1 ? -precision : exponent - precision + 1;
        power5 = 1.0;
        square = 5.0;
        n = scale >= 0 ? scale : -scale;
        power2 = (union dbl){.u = (unsigned long long)(((unsigned)n << 20) + 0x3ff00000u) << 32}.d;
        while (n != 0) {
            if (n & 1)
                power5 = __aeabi_dmul(power5, square);
            square = __aeabi_dmul(square, square);
            n >>= 1;
        }
        if (scale < 0)
            scaled = __aeabi_dmul(__aeabi_dmul(value, power2), power5);
        else
            scaled = __aeabi_ddiv(__aeabi_ddiv(value, power2), power5);
        integer = dbl_compare(scaled, 0x1p64) > 0 ? __aeabi_d2ulz(__aeabi_dadd(scaled, 0.5)) : ~0ull;
        for (i = 16; integer != 0 && i >= 0; i--) {
            ulldiv_regs digit = __aeabi_uldivmod(integer, 10);
            buffer[i] = (char)(digit[2] + '0');
            integer = (unsigned long long)digit[1] << 32 | digit[0];
        }
        count = 17 - (i + 1);
        if (mode == 1) {
            if (integer != 0) {
                precision = 17;
                mode = 0;
                continue;
            }
            exponent = count - precision - 1;
            break;
        }
        if (integer != 0 || count > precision)
            exponent++;
        else if (count < precision)
            exponent--;
        else
            break;
    }
    result->digits = buffer + i + 1;
    result->exponent = exponent;
    result->count = count;
    result->mode = mode;
}

int format_core(const char *format, va_list ap, FILE *stream, int (*out)(int, FILE *))
{
    int count = 0;

    for (; *format != 0; format++) {
        unsigned flags = 0, bit;
        int width = 0, precision = 0, conv, size, prefix_length = 0, i;
        char prefix[2];
        unsigned long long base, magnitude;

        if (*format != '%') {
            out(*format, stream);
            count++;
            continue;
        }
        for (;;) {
            format++;
            bit = lsl_register(1, (unsigned)*format - 32u);
            if (!(bit & FLAG_CHARS))
                break;
            flags |= bit;
        }
        if (*format == '*') {
            width = va_arg(ap, int);
            if (width < 0) {
                flags |= FLAG_LEFT;
                width = (int)-(unsigned)width;
            }
            flags |= FLAG_WIDTH;
            format++;
        } else {
            while ((unsigned)(*format - '0') <= 9) {
                width = width * 10 - '0' + *format;
                flags |= FLAG_WIDTH;
                format++;
            }
        }
        if (*format == '.') {
            flags |= FLAG_PRECISION;
            format++;
            if (*format == '*') {
                format++;
                precision = va_arg(ap, int);
            } else {
                while ((unsigned)(*format - '0') <= 9) {
                    precision = precision * 10 - '0' + *format;
                    format++;
                }
            }
        }
        switch (*format) {
        case 'l':
            flags |= 1u << SIZE_SHIFT;
            if (format[1] == 'l') {
                flags += 1u << SIZE_SHIFT;
                format++;
            }
            format++;
            break;
        case 'h':
            flags |= 3u << SIZE_SHIFT;
            if (format[1] == 'h') {
                flags += 1u << SIZE_SHIFT;
                format++;
            }
            format++;
            break;
        case 'j':
            flags |= 2u << SIZE_SHIFT;
            format++;
            break;
        case 'L':
        case 't':
        case 'z':
            format++;
            break;
        }
        conv = *format;
        size = (int)(flags >> SIZE_SHIFT & 7u);
        switch (conv) {
        case 0:
            return count;
        case 'n':
            if (size == 2)
                *va_arg(ap, long long *) = count;
            else if (size == 3)
                *va_arg(ap, short *) = (short)count;
            else if (size == 4)
                *va_arg(ap, signed char *) = (signed char)count;
            else
                *va_arg(ap, int *) = count;
            continue;
        case 'c':
        case 's': {
            char one[2];
            const char *text;
            int limit, length;

            if (conv == 'c') {
                one[0] = (char)va_arg(ap, int);
                one[1] = 0;
                text = one;
                limit = 1;
            } else {
                text = va_arg(ap, const char *);
                limit = -1;
            }
            if (flags & FLAG_PRECISION)
                for (length = 0; length < precision && (length < limit || text[length] != 0); length++)
                    ;
            else
                for (length = 0; length < limit || text[length] != 0; length++)
                    ;
            width -= length;
            count += pad_before(width, flags, stream, out) + length;
            while (length-- != 0)
                out(*text++, stream);
            count += pad_after(width, flags, stream, out);
            continue;
        }
        case 'e':
        case 'E':
        case 'f':
        case 'F':
        case 'g':
        case 'G': {
            struct fp_digits_result r;
            char digits[17], exponent_text[8], *e;
            const char *sign;
            union dbl v;
            int total, index = 0, point, shown_exponent, explen;

            if (!(flags & FLAG_PRECISION))
                precision = 6;
            v.d = va_arg(ap, double);
            sign = v.w.hi >> 31 << 31 ? "-" : flags & FLAG_PLUS ? "+" : flags & FLAG_SPACE ? " " : "";
            v.w.hi = v.w.hi << 1 >> 1;
            if (conv == 'e' || conv == 'E') {
                fp_digits(&r, digits, v.d, precision < 17 ? precision + 1 : 17, 0);
                total = precision + 1;
                point = 1;
                shown_exponent = r.exponent;
            } else if (conv == 'f' || conv == 'F') {
                shown_exponent = NO_EXPONENT;
                fp_digits(&r, digits, v.d, precision, 1);
                total = r.mode == 0 ? r.exponent + precision + 1 : r.count;
                if (precision - total >= 0) {
                    index = total - precision - 1;
                    total = precision + 1;
                    point = 1;
                } else {
                    point = total - precision;
                }
            } else {
                if (precision < 1)
                    precision = 1;
                fp_digits(&r, digits, v.d, precision > 17 ? 17 : precision, 0);
                total = precision;
                if (!(flags & FLAG_ALT)) {
                    if (r.count < precision)
                        total = r.count;
                    while (total > 1 && r.digits[total - 1] == '0')
                        total--;
                }
                if (r.exponent < precision && r.exponent + 4 >= 0) {
                    if (r.exponent <= 0) {
                        index = r.exponent;
                        total -= r.exponent;
                    } else if (r.exponent + 1 > total) {
                        total = r.exponent + 1;
                    }
                    point = r.exponent - index + 1;
                    shown_exponent = NO_EXPONENT;
                } else {
                    point = 1;
                    shown_exponent = r.exponent;
                }
            }
            if (!(flags & FLAG_ALT) && point >= total)
                point = -1;
            e = exponent_text + 7;
            *e = 0;
            if (shown_exponent != NO_EXPONENT) {
                int least = 2;
                char exponent_sign = '+';

                if (shown_exponent < 0) {
                    shown_exponent = -shown_exponent;
                    exponent_sign = '-';
                }
                while (least-- > 0 || shown_exponent != 0) {
                    unsigned long long digit = __aeabi_uidivmod((unsigned)shown_exponent, 10);
                    *--e = (char)((unsigned)(digit >> 32) + '0');
                    shown_exponent = (int)(unsigned)digit;
                }
                *--e = exponent_sign;
                *--e = (char)('E' + (*format & 0x20));
            }
            explen = (int)(exponent_text + 7 - e);
            prefix_length = *sign != 0 ? 1 : 0;
            width -= prefix_length + total + (point >> 31) + explen + 1;
            if (!(flags & FLAG_ZERO))
                count += pad_before(width, flags, stream, out);
            if (*sign != 0) {
                out(*sign, stream);
                count++;
            }
            if (flags & FLAG_ZERO)
                count += pad_before(width, flags, stream, out);
            while (total-- > 0) {
                out(index >= 0 && index < r.count ? r.digits[index] : '0', stream);
                count++;
                index++;
                if (--point == 0) {
                    out('.', stream);
                    count++;
                }
            }
            while (explen-- > 0) {
                out(*e++, stream);
                count++;
            }
            count += pad_after(width, flags, stream, out);
            continue;
        }
        case 'd':
        case 'i': {
            long long value;

            base = 10;
            if (size == 2) {
                value = va_arg(ap, long long);
            } else {
                value = va_arg(ap, int);
                if (size == 3)
                    value = (short)value;
                if (size == 4)
                    value = (signed char)value;
            }
            if (value < 0) {
                magnitude = 0 - (unsigned long long)value;
                prefix[0] = '-';
                prefix_length = 1;
            } else {
                magnitude = (unsigned long long)value;
                if (flags & FLAG_PLUS) {
                    prefix[0] = '+';
                    prefix_length = 1;
                } else if (flags & FLAG_SPACE) {
                    prefix[0] = ' ';
                    prefix_length = 1;
                }
            }
            break;
        }
        case 'u':
        case 'o':
        case 'x':
        case 'X':
        case 'p':
            base = conv == 'u' ? 10 : conv == 'o' ? 8 : 16;
            if (conv == 'p') {
                flags |= FLAG_PRECISION;
                precision = 8;
            }
            if (size == 2) {
                magnitude = va_arg(ap, unsigned long long);
            } else {
                magnitude = va_arg(ap, unsigned);
                if (size == 3)
                    magnitude = (unsigned short)magnitude;
                if (size == 4)
                    magnitude = (unsigned char)magnitude;
            }
            if (flags & FLAG_ALT) {
                if (conv == 'p') {
                    prefix[0] = '@';
                    prefix_length = 1;
                } else if (base == 16 && magnitude != 0) {
                    prefix[0] = '0';
                    prefix[1] = (char)conv;
                    prefix_length = 2;
                }
                if (base == 8 && (magnitude != 0 || flags & FLAG_PRECISION)) {
                    prefix[0] = '0';
                    prefix_length = 1;
                    precision--;
                }
            }
            break;
        default:
            out(conv, stream);
            count++;
            continue;
        }
        {
            const char *table = conv == 'X' ? "0123456789ABCDEF" : "0123456789abcdef";
            char number[32], *p = number + sizeof number;
            int ndigits, zeros;

            while (magnitude != 0) {
                ulldiv_regs digit = __aeabi_uldivmod(magnitude, base);
                *--p = table[digit[2]];
                magnitude = (unsigned long long)digit[1] << 32 | digit[0];
            }
            ndigits = (int)(number + sizeof number - p);
            if (flags & FLAG_PRECISION)
                flags &= ~FLAG_ZERO;
            else
                precision = 1;
            zeros = precision > ndigits ? precision - ndigits : 0;
            width -= zeros + ndigits + prefix_length;
            if (!(flags & FLAG_ZERO))
                count += pad_before(width, flags, stream, out);
            for (i = 0; i < prefix_length; i++) {
                out(prefix[i], stream);
                count++;
            }
            if (flags & FLAG_ZERO)
                count += pad_before(width, flags, stream, out);
            while (zeros-- > 0) {
                out('0', stream);
                count++;
            }
            while (ndigits-- > 0) {
                out(*p++, stream);
                count++;
            }
            count += pad_after(width, flags, stream, out);
        }
    }
    return count;
}

int printf(const char *format, ...)
{
    va_list ap;
    int written;

    va_start(ap, format);
    written = format_core(format, ap, &__stdout, fputc);
    va_end(ap);
    return written;
}
