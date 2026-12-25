/* k1_horizontal_ui/ui_custom_reminderbox.c of display-server 1.1.8.0: a box with a text over the page; nothing uses it. GPLv3. */
#ifndef UI_CUSTOM_REMINDERBOX_H
#define UI_CUSTOM_REMINDERBOX_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

void ShowReminderBox(const char *text, bool icon);                      /* 0x128230 */
void ReminderBoxSetIcon(const void *image);                             /* 0x1288a0 */
void ReminderBoxSetClosable(bool on);                                   /* 0x128950: a touch closes it */
void ReminderBoxCloseAfter(unsigned short seconds, void (*done)(void)); /* 0x1289d8 */

#endif
