/* Level the bed by its screws: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_HotBedManualAdjust.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_HOTBEDMANUALADJUST_H
#define UI_SCREEN_HOTBEDMANUALADJUST_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

void ui_hot_bed_manual_adjust_init(lv_obj_t *parent); /* 0x851fc */
void HotBedManualAdjustShowResult(double z);          /* 0x86d18 */
void HotBedManualAdjustDone(bool done);               /* 0x88cec */

#endif
