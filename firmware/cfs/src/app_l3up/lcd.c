/* cfs0 app: the display's glyph writes, fill patterns and read-back probe, the slot digit, the two-digit numbers
 * (clamped, or wrapped with a minus glyph), the E and minus codes and the error code, the level bar the marks draw
 * from g_aging.hundreds, the 5 1 3 screen, the number and screen resets, the fill blink test, the error blink. */
#include "app_l3up.h"

#define LCD_MARK 0x2000u
#define LCD_FILL_END 20u
#define LCD_FILL_STEP 4u
#define LCD_SLOT_POS 4
#define LCD_SLOT_MAX 4u
#define LCD_NUMBER_MAX 99
#define LCD_NUMBER_MIN (-9)
#define LCD_MINUS_GLYPH 16
#define LCD_513_HOLD_MS 3000
#define LCD_WRAP 100
#define LCD_ERROR_LETTER 'E'
#define LCD_SLOT_NONE 0xfe
#define LCD_BLINK_MS 400
#define LCD_POLL_MS 10

union lcd_word {
    uint32_t word;
    uint16_t half[2];
    uint8_t bytes[4];
};

void lcd_glyph_put(uint8_t pos, uint16_t glyph, int mark)
{
    if (mark == 1)
        glyph |= LCD_MARK;
    lcd_ram_write((uint8_t)low6_shift2(pos), &glyph, 1);
}

int lcd_probe(void)
{
    union lcd_word sent = {.word = lcd_check_word};
    union lcd_word got;

    lcd_ram_write(0, sent.half, 2);
    lcd_ram_read(0, got.bytes, sizeof got.bytes);
    return got.word == sent.word;
}

void lcd_fill(uint16_t pattern)
{
    for (uint8_t addr = 0; addr < LCD_FILL_END; addr += LCD_FILL_STEP)
        lcd_ram_write(addr, &pattern, 1);
}

void lcd_clear(void)
{
    lcd_fill(0);
}

void lcd_fill_3333(void)
{
    lcd_fill(0x3333);
}

void lcd_slot_show(uint32_t n)
{
    if (n > LCD_SLOT_MAX)
        n = 0;
    lcd_glyph_put(LCD_SLOT_POS, lcd_digit_glyph((uint8_t)n), 1);
}

void lcd_left_number_show(uint32_t n)
{
    if (n > LCD_NUMBER_MAX)
        n = LCD_NUMBER_MAX;
    uint16_t tens = lcd_digit_glyph((uint8_t)(n / 10));
    uint16_t ones = lcd_digit_glyph((uint8_t)(n % 10));
    lcd_glyph_put(0, tens, 1);
    lcd_glyph_put(1, ones, 1);
}

void lcd_right_number_show(int32_t n)
{
    uint16_t tens, ones;

    if (n >= 0) {
        if (n > LCD_NUMBER_MAX)
            n = LCD_NUMBER_MAX;
        tens = lcd_digit_glyph((uint8_t)(n / 10));
        ones = lcd_digit_glyph((uint8_t)(n % 10));
    } else {
        if (n < LCD_NUMBER_MIN)
            n = LCD_NUMBER_MIN;
        tens = LCD_MINUS_GLYPH;
        ones = lcd_digit_glyph((uint8_t)(-n % 10));
    }
    lcd_glyph_put(2, tens, 1);
    lcd_glyph_put(3, ones, 1);
}

void lcd_513_show(void)
{
    uint16_t five = lcd_digit_glyph(5);
    uint16_t one = lcd_digit_glyph(1);
    uint16_t three = lcd_digit_glyph(3);

    lcd_glyph_put(0, 0, 0);
    lcd_glyph_put(1, five, 0);
    lcd_glyph_put(2, 0, 0);
    lcd_glyph_put(3, one, 0);
    lcd_glyph_put(4, three, 0);
    rt_thread_mdelay(LCD_513_HOLD_MS);
}

int lcd_blink_test(int32_t ms)
{
    lcd_fill(0x3333);
    rt_thread_mdelay(ms);
    lcd_fill(0);
    output_b0_set(0);
    rt_thread_mdelay(ms);
    lcd_fill(0x3333);
    output_b0_set(1);
    return 0;
}

static void lcd_pair_show(int32_t n, uint8_t tens_pos)
{
    uint16_t tens;
    uint8_t ones;

    if (n >= 0) {
        if (n > LCD_NUMBER_MAX)
            n %= LCD_WRAP;
        tens = lcd_digit_glyph((uint8_t)(n / 10));
        ones = (uint8_t)(n % 10);
    } else {
        if (n < LCD_NUMBER_MIN)
            n = LCD_NUMBER_MIN;
        ones = (uint8_t)(-n % 10);
        tens = lcd_const_16();
    }
    uint16_t ones_glyph = lcd_digit_glyph(ones);
    lcd_glyph_put(tens_pos, tens, 0);
    lcd_glyph_put((uint8_t)(tens_pos + 1), ones_glyph, 0);
}

void lcd_pair_right_show(int32_t n)
{
    lcd_pair_show(n, 2);
}

void lcd_pair_left_show(int32_t n)
{
    lcd_pair_show(n, 0);
}

void lcd_slot_digit_put(uint8_t n, int mark)
{
    lcd_glyph_put(LCD_SLOT_POS, lcd_digit_glyph(n), mark);
}

void lcd_right_level_show(uint8_t n)
{
    int mark = g_aging.hundreds >= 2;
    uint16_t tens = lcd_digit_glyph(n / 10);
    uint16_t ones = lcd_digit_glyph(n % 10);
    lcd_glyph_put(2, tens, 1);
    lcd_glyph_put(3, ones, mark);
}

void lcd_error_show(uint8_t n)
{
    int mark = g_aging.hundreds >= 2;
    uint16_t letter = lcd_letter_glyph(LCD_ERROR_LETTER);
    uint16_t digit = lcd_digit_glyph(n);
    lcd_glyph_put(2, letter, 1);
    lcd_glyph_put(3, digit, mark);
}

void lcd_minus_digit_show(uint8_t n)
{
    uint16_t minus = lcd_const_16();
    uint16_t digit = lcd_digit_glyph(n);
    lcd_glyph_put(2, minus, 1);
    lcd_glyph_put(3, digit, 0);
}

void lcd_left_level_show(uint32_t n)
{
    uint8_t level = g_aging.hundreds;
    int tens_mark = level >= 3;
    int ones_mark = level >= 4;
    uint16_t tens = lcd_digit_glyph((uint8_t)(n / 10));
    uint16_t ones = lcd_digit_glyph((uint8_t)(n % 10));
    lcd_glyph_put(0, tens, tens_mark);
    lcd_glyph_put(1, ones, ones_mark);
}

void lcd_slot_level_show(uint32_t n)
{
    int mark = g_aging.hundreds != 0;
    if (n > LCD_SLOT_MAX)
        n = LCD_SLOT_MAX;
    lcd_glyph_put(LCD_SLOT_POS, lcd_digit_glyph((uint8_t)n), mark);
}

void lcd_error_code_show(void)
{
    uint8_t code = g_aging.step;
    g_aging.failed_step = code;
    lcd_error_show(code);
}

void lcd_numbers_reset(void)
{
    lcd_right_number_show(0);
    lcd_left_number_show(0);
    lcd_slot_show(LCD_SLOT_NONE);
}

void lcd_screen_reset(void)
{
    rfid_reader_start(0);
    rfid_reader_start(1);
    lcd_slot_digit_put(0, 0);
    lcd_pair_right_show(0);
    lcd_pair_left_show(0);
}

void lcd_error_blink_until_limit(void)
{
    g_aging.next_slot = cycle4_next(g_aging.slot);
    do {
        if (g_aging.error != 0) {
            if (g_lcd_blink != 0)
                lcd_minus_digit_show(g_aging.error);
            else
                lcd_error_show(g_aging.failed_step);
            g_lcd_blink = g_lcd_blink == 0;
            rt_thread_mdelay(LCD_BLINK_MS);
        }
        rt_thread_mdelay(LCD_POLL_MS);
    } while (input_read(g_aging.next_slot) == 0);
}
