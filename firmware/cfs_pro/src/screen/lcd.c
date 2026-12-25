/* CFS Pro main board: the 320x240 display on SPI2, its digits and pictures. A panel that names itself 0x49 gets the
 * start sequence of GalaxyCore's GC9307, any other one that of an ST7789. 0x08011f50-0x0801390f of cfs6_236. GPLv3. */
#include "gd32f30x.h"
#include "hal.h"
#include "lcd.h"
#include "pictures.h"

#define PIN_CLOCK 42
#define PIN_IS_DATA 43
#define PIN_OUT 44
#define PIN_RESET 45
#define PIN_IN 56
#define PIN_SELECT 57
#define BACKLIGHT_TIMER 2
#define BACKLIGHT_CHANNEL 1
#define BACKLIGHT_PERIOD 1000000

#define WIDTH 320
#define HEIGHT 240
#define HEAD_LINE 0x5aec

#define LARGE_BITS(x, y, bits, colour) lcd_bits(x, y, 24, 41, bits, colour, LCD_BLACK)
#define LARGE_DIGIT(x, y, digit, colour) LARGE_BITS(x, y, digits_large[(uint8_t)(digit)], colour)
#define SMALL_DIGIT(x, y, digit, colour) lcd_bits(x, y, 24, 30, digits_small[digit], colour, LCD_BLACK)

static struct rt_mutex lcd_lock;
static uint8_t lcd_lock_ready;

const uint8_t *digits_large[10] = {
    bits_large_digits[0], bits_large_digits[1], bits_large_digits[2], bits_large_digits[3], bits_large_digits[4],
    bits_large_digits[5], bits_large_digits[6], bits_large_digits[7], bits_large_digits[8], bits_large_digits[9],
};
const uint8_t *digits_small[10] = {
    bits_small_digits[0], bits_small_digits[1], bits_small_digits[2], bits_small_digits[3], bits_small_digits[4],
    bits_small_digits[5], bits_small_digits[6], bits_small_digits[7], bits_small_digits[8], bits_small_digits[9],
};

void lcd_send(uint8_t byte)
{
    int left = 10000;
    spi_i2s_data_transmit(SPI2, byte);
    while (spi_i2s_flag_get(SPI2, SPI_FLAG_TRANS) == SET) {
        if (--left == 0) {
            break;
        }
    }
}

void lcd_write_data(uint8_t byte)
{
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 1);
    lcd_send(byte);
    rt_pin_write(PIN_SELECT, 1);
}

void lcd_write_command(uint8_t byte)
{
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 0);
    lcd_send(byte);
    rt_pin_write(PIN_SELECT, 1);
}

void lcd_write_data16(uint16_t value)
{
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 1);
    lcd_send(value >> 8);
    lcd_send(value);
    rt_pin_write(PIN_SELECT, 1);
}

uint8_t lcd_is_gc9307(void)
{
    uint8_t command = 0x04;

    rt_pin_mode(PIN_CLOCK, PIN_OUTPUT);
    rt_pin_mode(PIN_OUT, PIN_OUTPUT);
    rt_pin_write(PIN_CLOCK, 0);
    rt_pin_write(PIN_OUT, 0);
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 0);
    for (uint8_t i = 0; i < 8; i++) {
        rt_pin_write(PIN_CLOCK, 0);
        if (command & 0x80) {
            rt_pin_write(PIN_OUT, 1);
        } else {
            rt_pin_write(PIN_OUT, 0);
        }
        rt_pin_write(PIN_CLOCK, 1);
        command <<= 1;
    }
    rt_pin_write(PIN_SELECT, 1);
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 1);
    rt_pin_mode(PIN_IN, PIN_PULL_UP);
    uint8_t id[4] = {0};
    for (uint8_t i = 0; i < 4; i++) {
        uint8_t byte = 0;
        for (uint8_t j = 0; j < 8; j++) {
            rt_pin_write(PIN_CLOCK, 0);
            rt_pin_write(PIN_CLOCK, 1);
            byte <<= 1;
            if (rt_pin_read(PIN_IN)) {
                byte |= 1;
            }
        }
        id[i] = byte;
    }
    rt_pin_write(PIN_SELECT, 1);
    LOG_I("LCD", "LCD ID %02x %02x %02x %02x", id[0], id[1], id[2], id[3]);
    return id[1] == 0x49;
}

void lcd_reset(void)
{
    rt_pin_write(PIN_RESET, 0);
    rt_thread_mdelay(100);
    rt_pin_write(PIN_RESET, 1);
    rt_thread_mdelay(100);
}

void lcd_take(void)
{
    rt_mutex_take(&lcd_lock, RT_WAITING_FOREVER);
}

void lcd_give(void)
{
    rt_mutex_release(&lcd_lock);
}

void lcd_window(uint16_t x, uint16_t y, uint16_t width, uint16_t height)
{
    uint16_t x_start, x_end, y_start, y_end;
    x_start = x;
    y_start = y;
    if (width == 0 || height == 0) {
        return;
    }
    lcd_write_command(0x2b);
    lcd_write_data16(x_start);
    x_end = x_start + width;
    if (x_end >= WIDTH) {
        x_end = WIDTH;
    }
    lcd_write_data16(x_end - 1);
    lcd_write_command(0x2a);
    lcd_write_data16(y_start);
    y_end = y_start + height;
    if (y_end >= HEIGHT) {
        y_end = HEIGHT;
    }
    lcd_write_data16(y_end - 1);
}

void lcd_fill(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t colour)
{
    x %= WIDTH;
    y %= HEIGHT;
    if (x + width > WIDTH) {
        width = WIDTH - x;
    }
    if (y + height > HEIGHT) {
        height = HEIGHT - y;
    }
    lcd_window(x, y, width, height);
    lcd_write_command(0x2c);
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 1);
    uint32_t size = width * height;
    for (uint32_t i = 0; i < size; i++) {
        lcd_send(colour >> 8);
        lcd_send(colour);
    }
    rt_pin_write(PIN_SELECT, 1);
}

void lcd_clear(void)
{
    lcd_fill(0, 0, WIDTH, HEIGHT, LCD_BLACK);
}

void lcd_head_line(void)
{
    lcd_fill(0, 36, WIDTH, 1, HEAD_LINE);
}

void lcd_stripes(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t colour)
{
    x %= WIDTH;
    y %= HEIGHT;
    if (x + width > WIDTH) {
        width = WIDTH - x;
    }
    if (y + height > HEIGHT) {
        height = HEIGHT - y;
    }
    lcd_window(x, y, width, height);
    lcd_write_command(0x2c);
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 1);
    uint32_t size = width * height;
    for (uint32_t i = 0; i < size; i++) {
        if (i % 4 < 2) {
            lcd_send(0xff);
            lcd_send(0xff);
        } else {
            lcd_send(0);
            lcd_send(0);
        }
    }
    rt_pin_write(PIN_SELECT, 1);
}

/* one bit a pixel; the window is turned, so a column is sent after the other */
void lcd_bits(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *bits, uint16_t fore,
              uint16_t back)
{
    x %= WIDTH;
    y %= HEIGHT;
    if (x + width > WIDTH) {
        width = WIDTH - x;
    }
    if (y + height > HEIGHT) {
        height = HEIGHT - y;
    }
    lcd_window(x, y, width, height);
    lcd_write_command(0x2c);
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 1);
    for (uint16_t i = 0; i < width; i++) {
        for (uint16_t j = 0; j < height; j++) {
            uint16_t at = j * width + i;
            if (bits[at / 8] & (0x80 >> (at % 8))) {
                lcd_send(fore >> 8);
                lcd_send(fore);
            } else {
                lcd_send(back >> 8);
                lcd_send(back);
            }
        }
    }
    rt_pin_write(PIN_SELECT, 1);
}



void lcd_picture(uint16_t x, uint16_t y, uint16_t width, uint16_t height, const uint8_t *pixels)
{
    x %= WIDTH;
    y %= HEIGHT;
    if (x + width > WIDTH) {
        width = WIDTH - x;
    }
    if (y + height > HEIGHT) {
        height = HEIGHT - y;
    }
    lcd_window(x, y, width, height);
    lcd_write_command(0x2c);
    rt_pin_write(PIN_SELECT, 0);
    rt_pin_write(PIN_IS_DATA, 1);
    for (uint16_t i = 0; i < width; i++) {
        for (uint16_t j = 0; j < height; j++) {
            uint16_t at = (j * width + i) * 2;
            lcd_send(pixels[at]);
            lcd_send(pixels[at + 1]);
        }
    }
    rt_pin_write(PIN_SELECT, 1);
}

void lcd_large_digit(uint16_t x, uint16_t y, uint8_t digit)
{
    lcd_bits(x, y, 24, 41, digits_large[digit % 10], LCD_WHITE, LCD_BLACK);
}

void lcd_small_digit(uint16_t x, uint16_t y, uint8_t digit, uint8_t grey)
{
    if (grey) {
        lcd_bits(x, y, 24, 30, digits_small[digit % 10], LCD_GREY, LCD_BLACK);
    } else {
        lcd_bits(x, y, 24, 30, digits_small[digit % 10], LCD_WHITE, LCD_BLACK);
    }
}

void lcd_colon(uint16_t x, uint16_t y, uint8_t grey)
{
    if (grey) {
        lcd_bits(x, y, 8, 14, bits_colon, LCD_GREY, LCD_BLACK);
    } else {
        lcd_bits(x, y, 8, 14, bits_colon, LCD_WHITE, LCD_BLACK);
    }
}

void lcd_thermometer(uint16_t x, uint16_t y)
{
    lcd_picture(x, y, 17, 32, picture_thermometer);
}

void lcd_drop(uint16_t x, uint16_t y, uint8_t humidity)
{
    if (humidity < 40) {
        lcd_picture(x, y, 18, 23, picture_dry);
    } else if (humidity < 60) {
        lcd_picture(x, y, 18, 23, picture_medium);
    } else {
        lcd_picture(x, y, 18, 23, picture_wet);
    }
}

void lcd_lamp(uint16_t x, uint16_t y, uint8_t lamp)
{
    if (lamp == LCD_LAMP_WHITE) {
        lcd_bits(x, y, 16, 14, bits_lamp, LCD_WHITE, LCD_BLACK);
    } else if (lamp == LCD_LAMP_RED) {
        lcd_bits(x, y, 16, 14, bits_lamp, LCD_RED, LCD_BLACK);
    } else {
        lcd_fill(x, y, 16, 14, LCD_BLACK);
    }
}

void lcd_celsius(uint16_t x, uint16_t y)
{
    lcd_picture(x, y, 22, 31, picture_celsius);
}

void lcd_percent(uint16_t x, uint16_t y)
{
    lcd_picture(x, y, 22, 53, picture_percent);
}

void lcd_hot(uint16_t x, uint16_t y, uint16_t colour)
{
    if (colour == LCD_BLACK) {
        lcd_fill(x, y, 56, 50, LCD_BLACK);
    } else {
        lcd_bits(x, y, 56, 50, bits_hot, colour, LCD_BLACK);
    }
}

void lcd_swirl(uint16_t x, uint16_t y, uint16_t colour)
{
    if (colour == LCD_BLACK) {
        lcd_fill(x, y, 40, 36, LCD_BLACK);
    } else {
        lcd_bits(x, y, 40, 36, bits_swirl, colour, LCD_BLACK);
    }
}

void lcd_show_lamp(uint8_t slot, uint16_t colour)
{
    static const uint16_t places[4] = {30, 112, 194, 276};

    slot %= 4;
    lcd_take();
    lcd_bits(places[slot], 11, 16, 14, bits_lamp, colour, LCD_BLACK);
    lcd_give();
}

void lcd_show_home(void)
{
    lcd_take();
    lcd_clear();
    lcd_head_line();
    lcd_lamp(30, 11, LCD_LAMP_RED);
    lcd_lamp(112, 11, LCD_LAMP_RED);
    lcd_lamp(194, 11, LCD_LAMP_RED);
    lcd_lamp(276, 11, LCD_LAMP_WHITE);
    lcd_thermometer(15, 70);
    lcd_thermometer(201, 70);
    lcd_large_digit(42, 65, 0);
    lcd_large_digit(71, 65, 0);
    lcd_celsius(102, 81);
    lcd_large_digit(228, 65, 0);
    lcd_large_digit(257, 65, 0);
    lcd_celsius(288, 81);
    lcd_drop(15, 149, 0);
    lcd_drop(201, 149, 0);
    lcd_large_digit(42, 138, 0);
    lcd_large_digit(71, 138, 0);
    lcd_percent(102, 134);
    lcd_large_digit(228, 138, 0);
    lcd_large_digit(257, 138, 0);
    lcd_percent(288, 134);
    lcd_small_digit(28, 200, 0, 0);
    lcd_small_digit(50, 200, 0, 0);
    lcd_colon(74, 208, 0);
    lcd_small_digit(84, 200, 0, 0);
    lcd_small_digit(106, 200, 0, 0);
    lcd_small_digit(199, 200, 0, 1);
    lcd_small_digit(221, 200, 0, 1);
    lcd_colon(245, 208, 1);
    lcd_small_digit(255, 200, 0, 1);
    lcd_small_digit(277, 200, 0, 1);
    lcd_large_digit(150, 186, 0);
    lcd_give();
}

void lcd_show_air(uint8_t ch, uint8_t temperature, uint8_t humidity)
{
    lcd_take();
    if (temperature > 99) {
        temperature = 99;
    }
    if (humidity > 99) {
        humidity = 99;
    }
    if (ch == 0) {
        lcd_thermometer(15, 70);
        lcd_large_digit(42, 65, temperature / 10);
        lcd_large_digit(71, 65, temperature % 10);
        lcd_celsius(102, 81);
        lcd_drop(15, 149, humidity);
        lcd_large_digit(42, 138, humidity / 10);
        lcd_large_digit(71, 138, humidity % 10);
        lcd_percent(102, 134);
    } else {
        lcd_thermometer(201, 70);
        lcd_large_digit(228, 65, temperature / 10);
        lcd_large_digit(257, 65, temperature % 10);
        lcd_celsius(288, 81);
        lcd_drop(201, 149, humidity);
        lcd_large_digit(228, 138, humidity / 10);
        lcd_large_digit(257, 138, humidity % 10);
        lcd_percent(288, 134);
    }
    lcd_give();
}

void lcd_show_minutes(uint8_t ch, uint16_t minutes)
{
    lcd_take();
    uint8_t hour = minutes / 60;
    uint8_t minute = minutes % 60;
    uint8_t grey = minutes == 0;
    if (ch == 0) {
        lcd_small_digit(28, 200, hour / 10, grey);
        lcd_small_digit(50, 200, hour % 10, grey);
        lcd_colon(74, 208, grey);
        lcd_small_digit(84, 200, minute / 10, grey);
        lcd_small_digit(106, 200, minute % 10, grey);
    } else {
        lcd_small_digit(199, 200, hour / 10, grey);
        lcd_small_digit(221, 200, hour % 10, grey);
        lcd_colon(245, 208, grey);
        lcd_small_digit(255, 200, minute / 10, grey);
        lcd_small_digit(277, 200, minute % 10, grey);
    }
    lcd_give();
}

void lcd_show_address(uint8_t address)
{
    lcd_take();
    if (address <= 9) {
        lcd_large_digit(150, 186, address);
    }
    lcd_give();
}

void lcd_show_hot(uint16_t colour)
{
    lcd_take();
    lcd_hot(135, 104, colour);
    lcd_give();
}

void lcd_show_swirl(uint16_t colour)
{
    lcd_take();
    lcd_swirl(142, 62, colour);
    lcd_give();
}

void lcd_backlight(uint8_t percent)
{
    pwm_set(BACKLIGHT_TIMER, BACKLIGHT_CHANNEL, BACKLIGHT_PERIOD, percent * (BACKLIGHT_PERIOD / 100));
    pwm_enable(BACKLIGHT_TIMER, BACKLIGHT_CHANNEL, 0, 1);
}

/* The pages of the factory tests. The place of a number is the test's own; red is a count of errors. */
void lcd_test_values(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint8_t state, uint8_t number)
{
    lcd_take();
    uint32_t values[4] = {a, b, c, d};
    uint8_t i = 0;
    for (uint16_t y = 50; y != 238; y += 47) {
        if (number == 16 && i == 3) {
            break;
        }
        uint8_t is_negative = values[i] >> 31;
        uint32_t value = values[i] & 0x7fffffff;
        if (value == 0) {
            is_negative = 0;
        } else if (value > 100000) {
            value = 99999;
        }
        uint16_t x = 16;
        uint32_t unit = 10000;
        for (uint8_t j = 0; j < 5; j++) {
            uint8_t digit = value / unit;
            value %= unit;
            unit /= 10;
            if (!is_negative) {
                LARGE_DIGIT(x, y, digit % 10, LCD_WHITE);
            } else {
                LARGE_DIGIT(x, y, digit % 10, LCD_RED);
            }
            x += 26;
        }
        i++;
    }
    LARGE_DIGIT(270, 112, state >= 9 ? 9 : state, LCD_WHITE);
    uint8_t tens = number / 10;
    uint8_t ones = number % 10;
    if (tens) {
        LARGE_DIGIT(244, 50, tens, LCD_WHITE);
    }
    LARGE_DIGIT(270, 50, ones, LCD_WHITE);
    lcd_give();
}

void lcd_test_counts(const uint32_t *counts, uint8_t size, uint8_t number)
{
    lcd_take();
    if (size > 4) {
        size = 4;
    }
    uint16_t y = 50;
    for (uint8_t i = 0; i < size; i++) {
        uint32_t value = counts[i];
        uint32_t unit = 100000;
        if (value > 1000000) {
            value = 999999;
        }
        for (uint8_t j = 0; j < 6; j++) {
            uint8_t digit = value / unit;
            value %= unit;
            unit /= 10;
            LARGE_DIGIT(16 + j * 26, y, digit % 10, LCD_WHITE);
        }
        y += 47;
    }
    uint8_t tens = number / 10;
    uint8_t ones = number % 10;
    if (tens) {
        LARGE_DIGIT(244, 50, tens, LCD_WHITE);
    }
    LARGE_DIGIT(270, 50, ones, LCD_WHITE);
    lcd_give();
}

void lcd_test_percents(const uint8_t *percents)
{
    lcd_take();
    for (uint8_t i = 0; i < 4; i++) {
        uint8_t percent = percents[i];
        if (percent > 99) {
            percent = 99;
        }
        LARGE_DIGIT(16 + i * 78, 200, percent / 10, LCD_GREEN);
        LARGE_DIGIT(42 + i * 78, 200, percent % 10, LCD_GREEN);
    }
    lcd_give();
}

void lcd_show_empty(void)
{
    lcd_take();
    lcd_clear();
    lcd_head_line();
    lcd_give();
}

void lcd_colour(uint16_t colour)
{
    lcd_take();
    lcd_fill(0, 0, WIDTH, HEIGHT, colour);
    lcd_give();
}

void lcd_test_table(const uint32_t *runs, const uint32_t *a, const uint32_t *b, const uint32_t *c, const uint32_t *d,
                    uint8_t number)
{
    uint32_t value;
    uint16_t colour;

    lcd_take();
    for (uint8_t i = 0; i < 4; i++) {
        value = runs[i];
        SMALL_DIGIT(16 + i * 78, 50, value / 10 % 10, LCD_WHITE);
        SMALL_DIGIT(42 + i * 78, 50, value % 10, LCD_WHITE);
        value = a[i];
        colour = value ? LCD_RED : LCD_WHITE;
        SMALL_DIGIT(16 + i * 78, 86, value / 10 % 10, colour);
        SMALL_DIGIT(42 + i * 78, 86, value % 10, colour);
        value = b[i];
        colour = value ? LCD_RED : LCD_WHITE;
        SMALL_DIGIT(16 + i * 78, 122, value / 10 % 10, colour);
        SMALL_DIGIT(42 + i * 78, 122, value % 10, colour);
        value = c[i];
        colour = value ? LCD_RED : LCD_WHITE;
        SMALL_DIGIT(16 + i * 78, 158, value / 10 % 10, colour);
        SMALL_DIGIT(42 + i * 78, 158, value % 10, colour);
        value = d[i];
        colour = value ? LCD_RED : LCD_WHITE;
        SMALL_DIGIT(16 + i * 78, 194, value / 10 % 10, colour);
        SMALL_DIGIT(42 + i * 78, 194, value % 10, colour);
    }
    lcd_give();
}

void lcd_test_results(const uint32_t *runs, const uint32_t *a, const uint32_t *b, uint8_t number)
{
    uint32_t value;
    uint16_t colour;

    lcd_take();
    for (uint8_t i = 0; i < 4; i++) {
        value = runs[i];
        LARGE_DIGIT(16 + i * 78, 50, value / 10 % 10, LCD_WHITE);
        LARGE_DIGIT(42 + i * 78, 50, value % 10, LCD_WHITE);
        value = a[i];
        colour = value == 0 ? LCD_WHITE : LCD_RED;
        LARGE_DIGIT(16 + i * 78, 97, value / 10 % 10, colour);
        LARGE_DIGIT(42 + i * 78, 97, value % 10, colour);
        value = b[i];
        colour = value == 0 ? LCD_WHITE : LCD_RED;
        LARGE_DIGIT(16 + i * 78, 144, value / 10 % 10, colour);
        LARGE_DIGIT(42 + i * 78, 144, value % 10, colour);
    }
    uint8_t tens = number / 10;
    uint8_t ones = number % 10;
    if (tens) {
        LARGE_DIGIT(140, 190, tens, LCD_WHITE);
    }
    LARGE_DIGIT(166, 190, ones, LCD_WHITE);
    lcd_give();
}

void lcd_test_drying(uint32_t runs, int32_t left, int32_t right, const uint8_t *a, const uint8_t *b, uint8_t number)
{
    uint16_t colour;

    lcd_take();
    if (runs > 100000) {
        runs = 99999;
    }
    uint16_t place = 16;
    uint32_t unit = 10000;
    for (uint8_t j = 0; j < 5; j++) {
        uint8_t digit = runs / unit;
        runs %= unit;
        unit /= 10;
        LARGE_DIGIT(place, 50, digit % 10, LCD_WHITE);
        place += 26;
    }
    if (left < 0) {
        colour = LCD_RED;
        left &= 0xff;
    } else {
        colour = LCD_WHITE;
    }
    LARGE_DIGIT(16, 97, (uint32_t)left / 10 % 10, colour);
    LARGE_DIGIT(42, 97, (uint32_t)left % 10, colour);
    if (right < 0) {
        colour = LCD_RED;
        right &= 0xff;
    } else {
        colour = LCD_WHITE;
    }
    LARGE_DIGIT(16, 144, (uint32_t)right / 10 % 10, colour);
    LARGE_DIGIT(42, 144, (uint32_t)right % 10, colour);
    uint8_t value;
    for (uint8_t i = 0; i < 3; i++) {
        uint16_t x = 94 + i * 78;
        if (i == 0 && (int8_t)a[0] < 0) {
            value = a[0];
            LARGE_BITS(x, 97, bits_large_e, LCD_RED);
            LARGE_DIGIT(x + 26, 97, value & 7, LCD_RED);
        } else {
            value = a[i];
            if (value) {
            LARGE_DIGIT(x, 97, value / 10 % 10, LCD_BLUE);
            LARGE_DIGIT(x + 26, 97, value % 10, LCD_BLUE);
            }
        }
        if (i == 0 && (int8_t)b[0] < 0) {
            value = b[0];
            LARGE_BITS(x, 144, bits_large_e, LCD_RED);
            LARGE_DIGIT(x + 26, 144, value & 7, LCD_RED);
        } else {
            value = b[i];
            if (value) {
            LARGE_DIGIT(x, 144, value / 10 % 10, LCD_BLUE);
            LARGE_DIGIT(x + 26, 144, value % 10, LCD_BLUE);
            }
        }
    }
    uint8_t tens = number / 10;
    uint8_t ones = number % 10;
    if (tens) {
        LARGE_DIGIT(244, 50, tens, LCD_WHITE);
    }
    LARGE_DIGIT(270, 50, ones, LCD_WHITE);
    lcd_give();
}

void lcd_on(uint8_t on)
{
    lcd_take();
    if (on) {
        lcd_write_command(0x29);
        lcd_backlight(100);
    } else {
        lcd_write_command(0x28);
        lcd_backlight(0);
    }
    lcd_give();
}

void lcd_start_gc9307(void)
{
    lcd_write_command(0xfe);
    lcd_write_command(0xef);
    lcd_write_command(0x36);
    lcd_write_data(0x08);
    lcd_write_command(0x3a);
    lcd_write_data(0x05);
    lcd_write_command(0x86);
    lcd_write_data(0x98);
    lcd_write_command(0x89);
    lcd_write_data(0x13);
    lcd_write_command(0x8b);
    lcd_write_data(0x80);
    lcd_write_command(0x8d);
    lcd_write_data(0x33);
    lcd_write_command(0x8e);
    lcd_write_data(0x0f);
    lcd_write_command(0xe8);
    lcd_write_data(0x13);
    lcd_write_data(0x6f);
    lcd_write_command(0xa7);
    lcd_write_data(0x58);
    lcd_write_command(0xec);
    lcd_write_data(0x33);
    lcd_write_data(0x01);
    lcd_write_data(0x40);
    lcd_write_command(0xff);
    lcd_write_data(0x62);
    lcd_write_command(0x99);
    lcd_write_data(0x3c);
    lcd_write_command(0x9d);
    lcd_write_data(0x4b);
    lcd_write_command(0x98);
    lcd_write_data(0x3c);
    lcd_write_command(0x9c);
    lcd_write_data(0x4b);
    lcd_write_command(0xc3);
    lcd_write_data(0x0d);
    lcd_write_command(0xc4);
    lcd_write_data(0x1d);
    lcd_write_command(0xc9);
    lcd_write_data(0x08);
    lcd_write_command(0xf0);
    lcd_write_data(0x16);
    lcd_write_data(0x17);
    lcd_write_data(0x09);
    lcd_write_data(0x06);
    lcd_write_data(0xf3);
    lcd_write_data(0x33);
    lcd_write_command(0xf1);
    lcd_write_data(0x49);
    lcd_write_data(0x9b);
    lcd_write_data(0x9a);
    lcd_write_data(0x21);
    lcd_write_data(0x23);
    lcd_write_data(0xdf);
    lcd_write_command(0xf2);
    lcd_write_data(0x16);
    lcd_write_data(0x17);
    lcd_write_data(0x09);
    lcd_write_data(0x06);
    lcd_write_data(0xf3);
    lcd_write_data(0x33);
    lcd_write_command(0xf3);
    lcd_write_data(0x49);
    lcd_write_data(0x9b);
    lcd_write_data(0x9a);
    lcd_write_data(0x21);
    lcd_write_data(0x23);
    lcd_write_data(0xdf);
    lcd_write_command(0x35);
    lcd_write_data(0x00);
    lcd_write_command(0x44);
    lcd_write_data(0x00);
    lcd_write_data(0x0a);
    lcd_write_command(0x11);
    rt_thread_mdelay(120);
    lcd_write_command(0x29);
}

void lcd_init(void)
{
    spi_parameter_struct spi;
    uint8_t is_gc9307;

    rt_pin_mode(PIN_SELECT, PIN_OUTPUT);
    rt_pin_mode(PIN_IS_DATA, PIN_OUTPUT);
    rt_pin_mode(PIN_RESET, PIN_OUTPUT);
    rt_pin_write(PIN_SELECT, 1);
    rt_pin_write(PIN_IS_DATA, 1);
    lcd_reset();
    is_gc9307 = lcd_is_gc9307();
    rcu_periph_clock_enable(RCU_GPIOC);
    rcu_periph_clock_enable(RCU_AF);
    rcu_periph_clock_enable(RCU_SPI2);
    gpio_pin_remap_config(GPIO_SPI2_REMAP, ENABLE);
    gpio_init(GPIOC, GPIO_MODE_AF_PP, GPIO_OSPEED_10MHZ, GPIO_PIN_10 | GPIO_PIN_12);
    spi.trans_mode = SPI_TRANSMODE_BDTRANSMIT;
    spi.device_mode = SPI_MASTER;
    spi.frame_size = SPI_FRAMESIZE_8BIT;
    spi.clock_polarity_phase = SPI_CK_PL_HIGH_PH_2EDGE;
    spi.nss = SPI_NSS_SOFT;
    spi.prescale = SPI_PSC_4;
    spi.endian = SPI_ENDIAN_MSB;
    spi_init(SPI2, &spi);
    spi_enable(SPI2);
    pwm_init(BACKLIGHT_TIMER, BACKLIGHT_CHANNEL, BACKLIGHT_PERIOD);
    pwm_set(BACKLIGHT_TIMER, BACKLIGHT_CHANNEL, BACKLIGHT_PERIOD, BACKLIGHT_PERIOD);
    pwm_enable(BACKLIGHT_TIMER, BACKLIGHT_CHANNEL, 0, 1);
    if (!lcd_lock_ready) {
        lcd_lock_ready = 1;
        rt_mutex_init(&lcd_lock, "lcd", RT_IPC_FLAG_PRIO);
    }
    if (is_gc9307 == 1) {
        lcd_start_gc9307();
    } else {
        lcd_write_command(0x11);
        rt_thread_mdelay(120);
        lcd_write_command(0x3a);
        lcd_write_data(0x05);
        lcd_write_command(0x36);
        lcd_write_data(0x40);
        lcd_write_command(0x21);
        lcd_write_command(0x13);
        rt_thread_mdelay(10);
        lcd_write_command(0x29);
    }
    lcd_take();
    lcd_clear();
    lcd_head_line();
    lcd_give();
}

int lcd(int argc, char **argv)
{
    int a;
    int b;
    int c;

    if (argc > 1) {
        if (strcmp(argv[1], "init") == 0) {
            lcd_init();
            lcd_show_home();
            log_printf(0, "lcd init\n");
        } else if (strcmp(argv[1], "rdid") == 0) {
            lcd_take();
            lcd_is_gc9307();
            lcd_give();
            log_printf(0, "rdid \n");
        } else if (strcmp(argv[1], "clear") == 0) {
            lcd_take();
            lcd_fill(0, 0, WIDTH, HEIGHT, LCD_BLACK);
            lcd_give();
            log_printf(0, "clear \n");
        } else if (strcmp(argv[1], "demo") == 0) {
            rt_tick_t start = rt_tick_get();
            lcd_show_home();
            log_printf(0, "demo use=%dms\n", rt_tick_get() - start);
        } else if (strcmp(argv[1], "on") == 0) {
            lcd_take();
            lcd_write_command(0x29);
            lcd_backlight(100);
            lcd_give();
            log_printf(0, "dispon \n");
        } else if (strcmp(argv[1], "off") == 0) {
            lcd_take();
            lcd_write_command(0x28);
            lcd_backlight(0);
            lcd_give();
            log_printf(0, "dispoff \n");
        } else if (strcmp(argv[1], "white") == 0) {
            lcd_take();
            lcd_fill(0, 0, WIDTH, HEIGHT, LCD_WHITE);
            lcd_give();
            log_printf(0, "clear \n");
        } else if (strcmp(argv[1], "line") == 0) {
            a = atoi(argv[2]);
            b = atoi(argv[3]);
            c = atoi(argv[4]);
            lcd_stripes(a, b, c, 2, LCD_WHITE);
            log_printf(0, "\n");
        } else if (strcmp(argv[1], "hum") == 0) {
            a = atoi(argv[2]);
            b = atoi(argv[3]);
            c = atoi(argv[4]);
            lcd_drop(a, b, c);
            log_printf(0, " disp pic hum\n");
        } else if (strcmp(argv[1], "lamp") == 0) {
            a = atoi(argv[2]);
            b = atoi(argv[3]);
            c = atoi(argv[4]);
            lcd_lamp(a, b, c);
            log_printf(0, " disp pic lamp\n");
        } else if (strcmp(argv[1], "dry") == 0) {
            a = atoi(argv[2]);
            b = atoi(argv[3]);
            c = atoi(argv[4]);
            lcd_show_air(a, b, c);
            log_printf(0, " disp dry temp=%d,hum=%d\n", b, c);
        } else if (strcmp(argv[1], "time") == 0) {
            a = atoi(argv[2]);
            b = atoi(argv[3]);
            lcd_show_minutes(a, b);
            log_printf(0, " disp dry time=%d\n", b);
        }
    } else {
        log_printf(0, "Usage: \n");
        log_printf(0, "lcd <init>  --init\n");
        log_printf(0, "lcd <clear> \n");
        log_printf(0, "lcd <demo> \n");
        log_printf(0, "lcd <on> \n");
        log_printf(0, "lcd <off> \n");
        log_printf(0, "lcd <hum> <x> <y> <hum_val> ---xy=15,149;201,149 \n");
        log_printf(0, "lcd <line> <x> <y> <w> \n");
    }
    return 0;
}

CONSOLE_COMMAND(lcd, "lcd [init/clear/line]");
