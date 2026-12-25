/* The laser: calibration in two steps: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_LaserTest.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_LASERTEST_H
#define UI_SCREEN_LASERTEST_H

#include "lvgl/lvgl.h"

void LaserTestShowTemp(int nozzle, int bed);      /* 0x89ca4 */
void LaserTestSetHeightPicture(const char *path); /* 0x89d1c */
void LaserTestSetPicture(const char *path);       /* 0x89d84: the same again */
void LaserTestShowHeight(const char *text);       /* 0x89dec */
void LaserTestShowOffset(const char *text);       /* 0x89f90: X and Y */
void ui_laser_test_init(lv_obj_t *parent);        /* 0x8a6f8 */

#endif
