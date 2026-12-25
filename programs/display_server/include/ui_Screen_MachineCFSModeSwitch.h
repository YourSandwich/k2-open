/* k1_horizontal_ui/ui_Screen_MachineCFSModeSwitch.c of display-server 1.1.8.0: switch the CFS to an endurance test; nothing opens it. GPLv3. */
#ifndef UI_SCREEN_MACHINECFSMODESWITCH_H
#define UI_SCREEN_MACHINECFSMODESWITCH_H

#include "lvgl/lvgl.h"

lv_obj_t *CreateTextAt(lv_obj_t *parent, const char *text, const lv_font_t *font, lv_color_t color, lv_align_t align,
                       const lv_obj_t *base, lv_coord_t x, lv_coord_t y); /* 0x95ca4: nobody calls it */
void ui_machine_cfsmode_switch_init(lv_obj_t *parent);                    /* 0x961f0 */

#endif
