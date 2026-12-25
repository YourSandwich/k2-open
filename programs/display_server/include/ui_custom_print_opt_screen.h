/* k1_horizontal_ui/ui_custom_print_opt_screen.c of display-server 1.1.8.0: a page to pause, resume or stop a print; nothing uses it. GPLv3. */
#ifndef UI_CUSTOM_PRINT_OPT_SCREEN_H
#define UI_CUSTOM_PRINT_OPT_SCREEN_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

bool IsPrintOptionsShown(void); /* 0x1275d8 */
void ShowPrintOptions(unsigned char printing, void (*pause)(void),
                      void (*stop)(void)); /* 0x12774c: pause also resumes */

#endif
