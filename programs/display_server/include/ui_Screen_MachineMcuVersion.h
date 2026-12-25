/* The versions of all boards: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_MachineMcuVersion.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINEMCUVERSION_H
#define UI_SCREEN_MACHINEMCUVERSION_H

#include "lvgl/lvgl.h"

void MachineMcuVersionShowLaser(const char *version); /* 0xa4074: a log line alone */
void ui_machine_mcu_version_init(lv_obj_t *parent);   /* 0xa5634 */

#endif
