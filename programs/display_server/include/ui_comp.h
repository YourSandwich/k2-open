/* SquareLine Studio's components: a component's child by its number: part of display-server 1.1.8.0, by stock entry;
 * stock does not name the file. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_COMP_H
#define UI_COMP_H

#include <stdint.h>

#include "lvgl/lvgl.h"

extern uint32_t LV_EVENT_GET_COMP_CHILD; /* 0x207a2f4 */

/* no page calls these two */
lv_obj_t *GetComponentChild(lv_obj_t *component, uint32_t index); /* 0x11fe00 */
lv_obj_t *CreateSwitchComponent(lv_obj_t *parent);                /* 0x11fed4 */

#endif
