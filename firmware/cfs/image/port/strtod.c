/* The C library's number readers behind atoi and atof, which only the app's shell commands use; stock links armlib's
 * scanner. Decimal text only, right to the last bit up to 15 digits and powers of ten up to 22. GPLv3. */
#include <limits.h>
#include <stdint.h>

#define EXACT_DIGITS 1000000000000000ULL
#define EXPONENT_CAP 400
#define EXACT_POWER 22

static const char *skip_blanks(const char *s)
{
    while (*s == ' ' || (*s >= '\t' && *s <= '\r'))
        s++;
    return s;
}

static const char *read_sign(const char *s, int *negative)
{
    *negative = *s == '-';
    return *s == '-' || *s == '+' ? s + 1 : s;
}

/* strtol's value, base 10, held at the int range as strtol holds it. */
int atoi(const char *s)
{
    int64_t value = 0;
    int negative;

    for (s = read_sign(skip_blanks(s), &negative); *s >= '0' && *s <= '9'; s++) {
        value = value * 10 + (*s - '0');
        if (value > INT_MAX)
            value = (int64_t)INT_MAX + negative;
    }
    return (int)(negative ? -value : value);
}

long atol(const char *s)
{
    return atoi(s);
}

static double scaled(double value, int exponent)
{
    int left = exponent < 0 ? -exponent : exponent;

    while (left > 0) {
        double power = 1.0;

        for (int i = 0; i < EXACT_POWER && left > 0; i++, left--)
            power *= 10.0;
        value = exponent < 0 ? value / power : value * power;
    }
    return value;
}

/* Reads a decimal number at s into *value; end, when given, gets the first character not read. */
void clib_strtod_core(double *value, const char *s, char **end)
{
    uint64_t digits = 0;
    int exponent = 0, negative, seen = 0, point = 0;
    const char *at = read_sign(skip_blanks(s), &negative);

    for (; (*at >= '0' && *at <= '9') || (*at == '.' && !point); at++) {
        if (*at == '.') {
            point = 1;
            continue;
        }
        seen = 1;
        if (digits < EXACT_DIGITS) {
            digits = digits * 10 + (uint64_t)(*at - '0');
            exponent -= point;
        } else if (exponent < EXPONENT_CAP) {
            exponent += !point;
        }
    }
    if (seen && (*at == 'e' || *at == 'E')) {
        int down, power = 0;
        const char *p = read_sign(at + 1, &down);

        if (*p >= '0' && *p <= '9') {
            for (; *p >= '0' && *p <= '9'; p++)
                power = power < EXPONENT_CAP ? power * 10 + (*p - '0') : power;
            exponent += down ? -power : power;
            at = p;
        }
    }
    *value = digits == 0 ? 0.0 : scaled((double)digits, exponent);
    if (negative && seen)
        *value = -*value;
    if (end != 0)
        *end = (char *)(seen ? at : s);
}
