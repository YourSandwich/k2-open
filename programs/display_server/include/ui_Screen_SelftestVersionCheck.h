/* Look for an update: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestVersionCheck.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SELFTESTVERSIONCHECK_H
#define UI_SCREEN_SELFTESTVERSIONCHECK_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_SelftestVersionCheck; /* 0x2079fac */

void ui_Screen_SelftestVersionCheck_screen_init(void); /* 0xe3e80 */
bool SelftestVersionCheckIsRunning(void);              /* 0xe60bc */
void SelftestVersionCheckShowNew(int mode, const char *current, const char *version, const char *size, const char *news,
                                 int there);                                     /* 0xe641c */
void SelftestVersionCheckShowProgress(unsigned char state, const char *percent); /* 0xe6dbc */

#endif
