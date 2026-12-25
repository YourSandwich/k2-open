/* The filaments read from tags: colour, type, time: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineRFID_Test.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINERFID_TEST_H
#define UI_SCREEN_MACHINERFID_TEST_H

#include "lvgl/lvgl.h"

#include "ui_screen_multi_color_common.h"

void MachineRFID_TestReset(void);                         /* 0xae220 */
void MachineRFID_TestShowBox(CfsBox *box, CfsSlot *rack); /* 0xae248 */
void ui_rfid_test_init(lv_obj_t *parent);                 /* 0xae734 */

#endif
