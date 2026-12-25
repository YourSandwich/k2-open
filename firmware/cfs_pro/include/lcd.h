/* CFS Pro main board: the 320x240 display (src/screen/lcd.c). Colours are RGB565. Names are ours where the image has
 * none. GPLv3. */
#ifndef CFS_PRO_LCD_H
#define CFS_PRO_LCD_H

#include <stdint.h>

#define LCD_BLACK 0x0000
#define LCD_BLUE 0x001f
#define LCD_GREEN 0x07e0
#define LCD_RED 0xf800
#define LCD_GREY 0xce7b
#define LCD_WHITE 0xffff

enum lcd_lamp { LCD_LAMP_OFF, LCD_LAMP_RED, LCD_LAMP_WHITE };

void lcd_init(void);
void lcd_on(uint8_t on);
void lcd_backlight(uint8_t percent);
void lcd_colour(uint16_t colour);
void lcd_show_empty(void);
void lcd_show_home(void);
void lcd_show_lamp(uint8_t slot, uint16_t colour);
void lcd_show_air(uint8_t ch, uint8_t temperature, uint8_t humidity);
void lcd_show_minutes(uint8_t ch, uint16_t minutes);
void lcd_show_address(uint8_t address);
void lcd_show_hot(uint16_t colour);
void lcd_show_swirl(uint16_t colour);

/* The pages of the factory tests; number is the test's own. */
void lcd_test_values(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint8_t state, uint8_t number);
void lcd_test_counts(const uint32_t *counts, uint8_t size, uint8_t number);
void lcd_test_percents(const uint8_t *percents);
void lcd_test_table(const uint32_t *runs, const uint32_t *a, const uint32_t *b, const uint32_t *c, const uint32_t *d,
                    uint8_t number);
void lcd_test_results(const uint32_t *runs, const uint32_t *a, const uint32_t *b, uint8_t number);
void lcd_test_drying(uint32_t runs, int32_t left, int32_t right, const uint8_t *a, const uint8_t *b, uint8_t number);

#endif
