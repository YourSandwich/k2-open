/* Root access: account and addresses, switch it off: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_RootAccountInfo.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_ROOTACCOUNTINFO_H
#define UI_SCREEN_ROOTACCOUNTINFO_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_RootAccountInfo; /* 0x1ab8004 */

void ui_Screen_RootAccountInfo_screen_init(void); /* 0xd0f80 */
void RootAccountInfoLoad(void);                   /* 0xd2e00 */
void RootAccountInfoShowLanguage(void);           /* 0xd2e7c */
void RootAccountInfoShowAccess(bool on);          /* 0xd34b8 */
void RootAccountInfoShowAddress(const char *ip);  /* 0xd35f0: of the two web pages */

#endif
