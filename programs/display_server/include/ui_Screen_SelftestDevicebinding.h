/* Bind to a cloud account: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SELFTESTDEVICEBINDING_H
#define UI_SCREEN_SELFTESTDEVICEBINDING_H

#include "lvgl/lvgl.h"

#include "custom.h"

extern lv_obj_t *ui_Screen_SelftestDevicebinding; /* 0x2079e88 */

void ui_Screen_SelftestDevicebinding_screen_init(void);         /* 0xd9284 */
void SelftestDevicebindingShowUser(bool bound, CloudUser user); /* 0xdcbc8 */
void SelftestDevicebindingShowServerOption(int option);         /* 0xdce5c */
void SelftestDevicebindingShowQrcode(void);                     /* 0xdcf50 */

#endif
