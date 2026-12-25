/* The way to the expert pages: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_ExpertMode.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_EXPERTMODE_H
#define UI_SCREEN_EXPERTMODE_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_ExpertModeParts; /* 0x2079d2c: holds the parts of the page */
extern lv_obj_t *ui_Screen_ExpertMode;      /* 0x2079d3c */

void ui_Screen_ExpertMode_screen_init(void); /* 0x79fec */
void ExpertModeShowLanguage(void);           /* 0x7af14 */
void ExpertModeCloseParts(void);             /* 0x7b054 */

#endif
