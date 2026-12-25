/* Bind the printer to a cloud account, by a QR code: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_Devicebinding.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_DEVICEBINDING_H
#define UI_SCREEN_DEVICEBINDING_H

#include "lvgl/lvgl.h"

#include "custom.h"

extern lv_obj_t *ui_Screen_Devicebinding; /* 0x2079adc */

void DevicebindingShowLanguage(void);                   /* 0x74060 */
void DevicebindingShowUser(bool there, CloudUser user);         /* 0x7452c */
void DevicebindingShowServerOption(int option);         /* 0x747cc */
void DevicebindingShowQrcode(void);                     /* 0x74934 */

/* nothing in stock's program calls these */
void ui_Screen_Devicebinding_screen_init(void);                 /* 0x71364 */
void FitUserImage(int unused);                                  /* 0x74484 */

#endif
