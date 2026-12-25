/* cfs0 app: the display's glyph lookups (16-bit codes in flash, the digits then the letters) and its neighbours. */
#include "app.h"

uint32_t low6_shift2(uint32_t x)
{
    return x << 26 >> 24;
}

/* The segments of 0 to 9, then of A to Z. */
const uint16_t lcd_glyphs[36] = {
    0x1323, 0x0300, 0x1132, 0x1330, 0x0311, 0x1231, 0x1233, 0x1300, 0x1333, 0x1331,
    0x1313, 0x0233, 0x1023, 0x0332, 0x1033, 0x1013, 0x1223, 0x0313, 0x1320, 0x0320,
    0x1213, 0x0023, 0x1303, 0x0212, 0x0232, 0x1113, 0x1311, 0x1003, 0x1030, 0x0033,
    0x0323, 0x0222, 0x0333, 0x0211, 0x0331, 0x0132};

/* What lcd_probe writes and wants back. */
const uint32_t lcd_check_word = 0xdeadbeef;

uint16_t lcd_digit_glyph(uint8_t digit)
{
    if (digit >= 10)
        digit %= 10;
    return lcd_glyphs[digit];
}

uint8_t lcd_const_16(void)
{
    return 16;
}

uint16_t lcd_letter_glyph(uint8_t c)
{
    if (c < 'A')
        c = 0;
    else if (c > 'Z')
        c = 25;
    else
        c -= 'A';
    return lcd_glyphs[10 + c];
}
