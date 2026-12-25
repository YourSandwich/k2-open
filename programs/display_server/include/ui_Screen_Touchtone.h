/* The page for the sound of a touch; nothing opens it: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_Touchtone.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_TOUCHTONE_H
#define UI_SCREEN_TOUCHTONE_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_Touchtone; /* 0x207a264 */

/* nothing in stock's program calls these */
void TouchtoneCreate(void);                                     /* 0xfb3f0 */
void TouchtoneShowLanguage(void);                               /* 0xfd534 */

#endif
