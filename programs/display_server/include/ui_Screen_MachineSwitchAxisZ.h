/* The two end switches of Z, while someone presses the bed down and lifts it by hand: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineSwitchAxisZ.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINESWITCHAXISZ_H
#define UI_SCREEN_MACHINESWITCHAXISZ_H

#include "lvgl/lvgl.h"

void ui_machine_switch_axis_z_init(lv_obj_t *parent); /* 0xb3988: its log line calls it ui_machine_axiswist_pres_init */

#endif
