/* Brand, type, name, colour and temperatures of a slot: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_material_info.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MATERIAL_INFO_H
#define UI_SCREEN_MATERIAL_INFO_H

#include "lvgl/lvgl.h"

#include "ui_screen_multi_color_common.h"

void CloseMaterialEdit(void);                           /* 0x19a064 */
void ShowMaterialEdit(lv_obj_t *parent, CfsSlot *slot); /* 0x19aa0c */
void CloseMaterialInfo(void);                           /* 0x19bc34 */
void ShowMaterialInfo(lv_obj_t *parent, CfsSlot *slot, const char *hint); /* 0x19bd08: only to read, with the reason */

/* nothing in stock's program calls these */
void ui_event_minTemp(lv_event_t *e);                           /* 0x1998cc */
void ui_event_maxTemp(lv_event_t *e);                           /* 0x1999a8 */
void ui_event_pressure(lv_event_t *e);                          /* 0x199acc */

#endif
