/* The check is done: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestCompleted.c, by stock entry. Names
 * are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SELFTESTCOMPLETED_H
#define UI_SCREEN_SELFTESTCOMPLETED_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_SelftestCompleted; /* 0x2079e74 */

void ui_Screen_SelftestCompleted_screen_init(void); /* 0xd833c */
void SelftestCompletedNextMove(int homed);          /* 0xd8df4: 1 all axes, 2 Z: the last moves of the first start */

#endif
