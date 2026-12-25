/* Page: list of printed files, three at a time: part of display-server 1.1.8.0, by stock entry; stock does not name
 * the file. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_PRINTHISTORY_H
#define UI_SCREEN_PRINTHISTORY_H

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

extern lv_obj_t *ui_screen_PrintHistory; /* 0x1aba918 */

void ui_screen_PrintHistory_screen_init(void);             /* 0x171fec */
void PrintHistoryLoad(void);                               /* 0x17498c */
void PrintHistoryShowFiles(PrintedFile *files, int count); /* 0x174d54: a page of three */
void PrintHistoryShowCount(int count);                     /* 0x174ff4 */
void PrintHistorySetRefresh(void);                         /* 0x175118: a print is over */
void PrintHistoryShowLanguage(void);                       /* 0x175140 */

#endif
