/* Leave out one object of a running print: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_ExcludeObject.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_EXCLUDEOBJECT_H
#define UI_SCREEN_EXCLUDEOBJECT_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_ExcludeObject; /* 0x2079ca0 */

void ui_Screen_ExcludeObject_screen_init(void);  /* 0x7523c */
void ExcludeObjectClear(void);                   /* 0x78bfc */
void ExcludeObjectShowObjects(const char *json); /* 0x793b0 */
void ExcludeObjectShowLanguage(void);            /* 0x79478 */

#endif
