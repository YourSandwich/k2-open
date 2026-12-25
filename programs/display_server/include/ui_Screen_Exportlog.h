/* Save the log to a USB stick: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Exportlog.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_EXPORTLOG_H
#define UI_SCREEN_EXPORTLOG_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern bool startExportLogToLocal;    /* 0x14dac1c */
extern lv_obj_t *ui_Screen_Exportlog; /* 0x2079d8c */

void ui_Screen_Exportlog_screen_init(void);      /* 0x7b174 */
void ExportlogShowState(int state, int percent); /* 0x7cd00 */
void ExportlogShowLanguage(void);                /* 0x7cfa8 */
void ui_event_msgbox(lv_event_t *e); /* 0x7cb60: nothing calls it */
void ExportlogCloseMsgbox(int button); /* 0x7ccd0: nothing calls it */

#endif
