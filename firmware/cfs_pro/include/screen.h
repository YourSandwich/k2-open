/* CFS Pro main board: the screen (src/screen/). Colours are RGB565. Names are ours where the image has none. GPLv3. */
#ifndef CFS_PRO_SCREEN_H
#define CFS_PRO_SCREEN_H

#include "hal.h"

/* lcd.c */
void lcd_on(uint8_t on);

/* screen_home.c: slot lamps and what the box shows while it works */
void screen_lamp(uint8_t slot, uint16_t colour);
void screen_lamp_breathe(uint8_t slots, uint8_t red);
void screen_breath_init(void);
void screen_breath_test(void);
void screen_home_start(void);
void screen_home_draw(void);
void screen_nothing(void);
int screen_in_use(uint8_t test_mode);

#endif
