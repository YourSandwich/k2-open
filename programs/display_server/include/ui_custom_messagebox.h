/* The pop-up with a title, a text and buttons: display-server 1.1.8.0's k1_horizontal_ui/ui_custom_messagebox.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_CUSTOM_MESSAGEBOX_H
#define UI_CUSTOM_MESSAGEBOX_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

void CloseMessagebox(void);     /* 0x123158: when it may */
/* no page calls the next seven; without actions there is always a cross to close it */
void ShowMessagebox(const char *title, const char *text, const char **buttonNames, void (**buttonActions)(void), int count,
                    char inRow, char withClose);                    /* 0x12326c */
void SetMessageboxBackground(lv_color_t color, lv_opa_t opacity);   /* 0x1240cc: until it closes */
void SetMessageboxTextColor(lv_color_t color);                      /* 0x12413c */
void SetMessageboxTextBackground(lv_color_t color);                 /* 0x1241b8 */
void SetMessageboxButtonColor(int button, lv_color_t color);        /* 0x124234 */
void SetMessageboxButtonTextColor(int button, lv_color_t color);    /* 0x1242a8 */
void ClearMessageboxBackground(void);                               /* 0x12431c */
void AllowMessageboxClose(bool allow);                              /* 0x124384 */

#endif
