/* PID test of the nozzle: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertHotPid.c, by stock entry. Names
 * are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_EXPERTHOTPID_H
#define UI_SCREEN_EXPERTHOTPID_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_ExpertHotPid; /* 0x207a300 */

void ui_screen_ExpertHotPid_screen_init(void);          /* 0x157440: a part of the expert page */
void ExpertHotPidRefreshButton(void);                   /* 0x158cb8: not while it prints */
void ExpertHotPidShowTemp(short current, short target); /* 0x158d6c */
void ExpertHotPidShowProgress(void);                    /* 0x158e40 */
void ExpertHotPidShowLanguage(void);                    /* 0x158f7c */

#endif
