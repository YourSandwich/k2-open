/* Test of the extruder: strain gauge, load and unload, cutter taken out and put in: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_ModuleTest.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MODULETEST_H
#define UI_SCREEN_MODULETEST_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_ModuleTest; /* 0x1aba588 */

void ui_screen_ModuleTest_screen_init(void);                /* 0x1643d8 */
void ModuleTestLoad(void);                                  /* 0x1681e4 */
void ModuleTestShowAxisTwist(char state);                   /* 0x1687e0 */
void ModuleTestShowCutter(char state);                      /* 0x168b40: 0 none */
void ModuleTestShowPressure(const char *json);              /* 0x168cf0 */
void ModuleTestShowNozzleFilament(bool empty);              /* 0x168e40 */
void ModuleTestShowFilamentStep(unsigned char action, unsigned char step); /* 0x1691dc */
void ModuleTestShowNozzleTemp(short current, short target); /* 0x1694e4 */

#endif
