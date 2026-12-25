/* About the printer; hidden ways to the test pages: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_AboutDevice.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_ABOUTDEVICE_H
#define UI_SCREEN_ABOUTDEVICE_H

#include "lvgl/lvgl.h"

#include "custom.h"

extern lv_obj_t *ui_Screen_AboutDevice; /* 0x20796fc */

void ui_Screen_AboutDevice_screen_init(void);  /* 0x5073c */
void AboutDeviceShowInfo(MachineInfo info);    /* 0x58964 */
void AboutDeviceShowServer(int server);        /* 0x58dd4: 1 to 4 */
void AboutDeviceShowFactoryTestType(int type); /* 0x58ea4: 0 to 4 */
void AboutDeviceShowLevelData(int length, const char *data, char factory); /* 0x58f34: the measured points of the bed */
void AboutDeviceShowLanguage(void);            /* 0x592dc */

/* nothing in stock's program calls these */
void ui_event_openFactory(lv_event_t *e);                       /* 0x56f2c */

#endif
