/* The dark page while the screen sleeps: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_OFF.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_OFF_H
#define UI_SCREEN_OFF_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_OFF;      /* 0x2079de8 */
extern lv_obj_t *ui_Screen_OFFCover; /* 0x2079dec: the black area on LVGL's system layer, above every page */

void ui_Screen_OFF_screen_init(void); /* 0xcdafc */
void ShowScreenOff(void);             /* 0xcddc4 */
void CloseScreenOff(void);            /* 0xcddec: tells master-server that the screen is on, too */
bool IsScreenOff(void);               /* 0xcdef8 */

#endif
