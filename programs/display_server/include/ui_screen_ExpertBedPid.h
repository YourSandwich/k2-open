/* PID test of the bed: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertBedPid.c, by stock entry. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_EXPERTBEDPID_H
#define UI_SCREEN_EXPERTBEDPID_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_ExpertBedPid; /* 0x1aba2c0 */

void ExpertBedPidRefreshButton(void); /* 0x1564f8: not while it prints */
void ExpertBedPidShowProgress(void);  /* 0x156648 */
void ExpertBedPidShowLanguage(void);  /* 0x156790 */

/* nobody calls these */
void ui_screen_ExpertBedPid_screen_init(void);                /* 0x154d64 */
void ExpertBedPidShowTemp(short temp, unsigned short target); /* 0x1565c4 */

#endif
