/* The two belt tension boards: calibrate, read back: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_MachineBeltMdl.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MACHINEBELTMDL_H
#define UI_SCREEN_MACHINEBELTMDL_H

#include "lvgl/lvgl.h"

void ui_machine_belt_mdl_init(lv_obj_t *parent);              /* 0x9098c */
void MachineBeltMdlShowTension(const char *x, const char *y); /* 0x93ad8 */
void MachineBeltMdlHomed(void);                               /* 0x95408 */

#endif
