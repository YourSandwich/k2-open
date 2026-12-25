/* Dry by itself, per box and chamber: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_AutoDrySetting.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_AUTODRYSETTING_H
#define UI_SCREEN_AUTODRYSETTING_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_AutoDrySetting; /* 0x20797dc */

void ui_Screen_AutoDrySetting_screen_init(void); /* 0x5bdfc */
void AutoDrySettingRefresh(void);                /* 0x5d198 */
void AutoDrySettingShowLanguage(void);           /* 0x5d478 */

#endif
