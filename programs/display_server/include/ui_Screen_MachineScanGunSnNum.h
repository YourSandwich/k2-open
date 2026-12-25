/* Read serial number and server from a bar code scanner: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINESCANGUNSNNUM_H
#define UI_SCREEN_MACHINESCANGUNSNNUM_H

#include "lvgl/lvgl.h"

void ui_machine_scan_gun_init(lv_obj_t *parent); /* 0xb1b4c: the serial number, read by a scanner */

#endif
