/* The cutter: find its place, trial cuts: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_MachineCutDubug.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINECUTDUBUG_H
#define UI_SCREEN_MACHINECUTDUBUG_H

#include "lvgl/lvgl.h"

void ui_machine_cut_debug_init(lv_obj_t *parent);         /* 0x9f84c */
void MachineCutDubugShowCalibration(unsigned char state); /* 0xa1a84: 1 done, 2 under way */
void MachineCutDubugShowPosition(double x);               /* 0xa1cf4 */
void MachineCutDubugShowCutter(char active);              /* 0xa20dc: a log line alone */

/* nobody calls these */
lv_obj_t *CreateRow(lv_obj_t *parent, const lv_obj_t *label, const char *text, int width, lv_align_t align,
                    lv_coord_t x, lv_coord_t y);   /* 0xa1490 */
void ShowRunResult(int run, int good, char *text); /* 0xa1738 */

#endif
