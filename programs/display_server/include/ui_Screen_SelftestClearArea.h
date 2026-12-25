/* First start, page 2: clear the area before anything moves: part of display-server 1.1.8.0, by stock entry; stock
 * does not name the file. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SELFTESTCLEARAREA_H
#define UI_SCREEN_SELFTESTCLEARAREA_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_SelftestClearArea; /* 0x20799f0 */

void ui_Screen_SelftestClearArea_screen_init(void); /* 0x612ec */
void SelftestClearAreaShowLanguage(void);           /* 0x61fdc */

#endif
