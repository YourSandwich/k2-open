/* Belt tension by itself: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINEBELTAUTOTENSION_H
#define UI_SCREEN_MACHINEBELTAUTOTENSION_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

void ui_machine_belt_auto_tension_init(lv_obj_t *parent); /* 0x8e84c: its log line calls it ui_camera_flow_test_init */
void MachineBeltAutoTensionShowResult(unsigned char result); /* 0x8fb20 */
void MachineBeltAutoTensionShowRunning(void);                /* 0x8fcac */

#endif
