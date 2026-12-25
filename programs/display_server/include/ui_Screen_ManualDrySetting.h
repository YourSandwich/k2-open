/* Dry filament: temperature, time, start and stop: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_ManualDrySetting.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MANUALDRYSETTING_H
#define UI_SCREEN_MANUALDRYSETTING_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_ManualDrySetting; /* 0x2079da0 */

void ui_Screen_ManualDrySetting_screen_init(void);                 /* 0xbd5f4 */
void ManualDrySettingShowLanguage(void);                           /* 0xc64b8 */
bool ManualDrySettingOpen(unsigned char box, unsigned char left); /* 0xc6c74: which of its two chambers */
void ManualDrySettingRefresh(void);                                /* 0xc8a1c */

/* nothing in stock's program calls these */
void UpdateTempRange(void);                                     /* 0xcb748 */

#endif
