/* Wi-Fi: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestNetwork.c, by stock entry. Names are ours:
 * stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SELFTESTNETWORK_H
#define UI_SCREEN_SELFTESTNETWORK_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "ui_Screen_Settings.h"

extern WifiNetwork selftestNetworks[100];   /* 0x1ab81b4 */
extern lv_obj_t *ui_Screen_SelftestNetwork; /* 0x2079f1c */

void ui_Screen_SelftestNetwork_screen_init(void);         /* 0xdd724 */
void SelftestNetworkShowNetworks(char *list, int length); /* 0xdeeb0 */
void SelftestNetworkShowWired(bool connected);            /* 0xdffc0 */

#endif
