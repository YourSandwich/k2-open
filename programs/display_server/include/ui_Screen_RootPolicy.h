/* The warning before root access: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_RootPolicy.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_ROOTPOLICY_H
#define UI_SCREEN_ROOTPOLICY_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_RootPolicy; /* 0x1ab8078 */

void ui_Screen_RootPolicy_screen_init(void); /* 0xd4468 */
void RootPolicyLoad(void);                   /* 0xd529c */
void RootPolicyShowLanguage(void);           /* 0xd52c0 */

#endif
