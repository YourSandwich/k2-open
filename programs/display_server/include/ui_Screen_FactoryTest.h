/* The main board: touch, storage, USB, network, sound, screen, versions of the boards: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_FactoryTest.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_FACTORYTEST_H
#define UI_SCREEN_FACTORYTEST_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_FactoryTest; /* 0x14dac48 */

void SendGcode(const char *gcode);                    /* 0x7d7cc: as it stands, to Klipper */
void FactoryTestShowFilament(char state);             /* 0x7ffe0: empty */
void FactoryTestShowBedTemp(int temp);                /* 0x80004 */
void FactoryTestShowChamberTemp(int temp);            /* 0x800a4 */
void FactoryTestShowCamera(int camera, int there);    /* 0x8022c: 0 chamber, 1 nozzle */
void FactoryTestShowUdisk(void);                      /* 0x802ec */
void FactoryTestShowNetworks(char *list, int length); /* 0x819c8 */
void FactoryTestLoad(void);                           /* 0x83fdc */
void ui_Screen_FactoryTest_screen_init(void);         /* 0x8406c */

#endif
