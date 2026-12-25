/* Time-lapse settings: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_camera_settings.c, by stock entry. Names
 * are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_CAMERA_SETTINGS_H
#define UI_SCREEN_CAMERA_SETTINGS_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_camera_settings; /* 0x207a318 */

void ui_screen_camera_settings_screen_init(void);        /* 0x18d610 */
void CameraSettingsShowLocation(unsigned char location); /* 0x1901c4: where the videos go */
void CameraSettingsShowInterval(unsigned char seconds);  /* 0x190280 */
void CameraSettingsShowSwitch(bool on);                  /* 0x1902f4 */
void CameraSettingsShowFrameRate(unsigned char frames);  /* 0x190380 */
void CameraSettingsShowLanguage(void);                   /* 0x190440 */

#endif
