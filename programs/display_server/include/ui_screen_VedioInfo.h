/* One video: export, upload: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_VedioInfo.c, by stock entry. Names
 * are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_VEDIOINFO_H
#define UI_SCREEN_VEDIOINFO_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_VedioInfo; /* 0x207a304 */

void ui_screen_VedioInfo_screen_init(void); /* 0x18951c */
void VideoInfoShow(short id, const char *name, const char *picture, long long time, unsigned int duration,
                   unsigned char location, unsigned short interval, unsigned char frameRate); /* 0x18c300 */
void VideoInfoShowLanguage(void);           /* 0x18c8a0 */
void VideoInfoShowExport(int percent);      /* 0x18ccd4: below 0 a fault */

#endif
