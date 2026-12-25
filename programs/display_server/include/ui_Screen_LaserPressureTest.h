/* The laser: the same test again and again, with a count of good and bad: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_LaserPressureTest.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_LASERPRESSURETEST_H
#define UI_SCREEN_LASERPRESSURETEST_H

#include "lvgl/lvgl.h"

void LaserPressureTestShowResult(const char *result); /* 0x88edc: "OK", "NG" or "END" */
void ui_laser_flow_test_init(lv_obj_t *parent);       /* 0x89300 */

#endif
