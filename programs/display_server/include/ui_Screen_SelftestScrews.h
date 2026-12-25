/* First start, page 1: remove the screws that held the bed during transport: part of display-server 1.1.8.0, by
 * stock entry; stock does not name the file. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SELFTESTSCREWS_H
#define UI_SCREEN_SELFTESTSCREWS_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_SelftestScrews; /* 0x20799d0 */

void ui_Screen_SelftestScrews_screen_init(void); /* 0x606a4 */
void SelftestScrewsShowLanguage(void);           /* 0x610c8 */

#endif
