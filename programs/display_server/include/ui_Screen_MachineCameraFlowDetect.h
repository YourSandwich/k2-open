/* The cameras at the nozzle and in the chamber, ten pictures each; the flow detection: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineCameraFlowDetect.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINECAMERAFLOWDETECT_H
#define UI_SCREEN_MACHINECAMERAFLOWDETECT_H

#include "lvgl/lvgl.h"

void MachineCameraFlowDetectShowResult(int number, const char *result); /* 0x97550: 0 to 5 */
void ui_camera_flow_test_init(lv_obj_t *parent);                        /* 0x99340 */

#endif
