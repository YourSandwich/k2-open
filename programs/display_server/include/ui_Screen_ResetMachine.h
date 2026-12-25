/* Factory reset, by kind of data: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_ResetMachine.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_RESETMACHINE_H
#define UI_SCREEN_RESETMACHINE_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_ResetMachine; /* 0x2079df4 */

void ui_Screen_ResetMachine_screen_init(void); /* 0xcdff8 */
void ResetMachineShowLanguage(void);           /* 0xd08c8 */

#endif
