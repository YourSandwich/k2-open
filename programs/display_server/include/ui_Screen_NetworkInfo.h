/* The network's addresses: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_NetworkInfo.c, by stock entry. Names
 * are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_NETWORKINFO_H
#define UI_SCREEN_NETWORKINFO_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_NetworkInfo; /* 0x2079de4 */

void ui_Screen_NetworkInfo_screen_init(void); /* 0xcbd68 */
void NetworkInfoShow(void);                   /* 0xcd498: the wired network's four addresses */
void NetworkInfoShowLanguage(void);           /* 0xcd684 */

#endif
