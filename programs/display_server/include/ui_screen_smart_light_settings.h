/* The light: by hand or by itself: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_smart_light_settings.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SMART_LIGHT_SETTINGS_H
#define UI_SCREEN_SMART_LIGHT_SETTINGS_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_smart_light_settings; /* 0x207a348 */

void ui_screen_smart_light_settings_screen_init(void); /* 0x1cd2d8 */
void SmartLightShowLanguage(void);                     /* 0x1ce8b8 */
void SmartLightShowSwitch(bool on);                    /* 0x1cea4c */
bool SmartLightIsChoiceChecked(const lv_obj_t *obj); /* 0x1cef20: nothing calls it */

#endif
