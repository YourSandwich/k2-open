/* The time zone: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_TimezoneSettings.c, by stock entry. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_TIMEZONESETTINGS_H
#define UI_SCREEN_TIMEZONESETTINGS_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_TimezoneSettings; /* 0x207a170 */

void ui_Screen_TimezoneSettings_screen_init(void); /* 0xf9f50 */
void TimezoneSettingsShow(const char *timezone);   /* 0xfae50 */
void TimezoneSettingsShowLanguage(void);           /* 0xfaf8c */

/* nothing in stock's program calls these */
const char *TimezoneName(const char *text);                     /* 0xfb1f4 */

#endif
