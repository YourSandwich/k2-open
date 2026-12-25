/* The list of time-lapse videos: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_CameraList.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_CAMERALIST_H
#define UI_SCREEN_CAMERALIST_H

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

extern lv_obj_t *ui_screen_CameraList; /* 0x207a2fc */

void ui_screen_CameraList_screen_init(void);             /* 0x14ca74 */
void CameraListShowCount(unsigned short count);          /* 0x14e278 */
void CameraListShowVideos(VideoInfo *videos, int count); /* 0x14e41c: a page of three */
void CameraListShowLanguage(void);                       /* 0x14e574 */

#endif
