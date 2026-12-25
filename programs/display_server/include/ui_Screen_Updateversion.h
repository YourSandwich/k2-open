/* Update from the internet or a USB stick: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Updateversion.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_UPDATEVERSION_H
#define UI_SCREEN_UPDATEVERSION_H

#include <stdbool.h>

void ui_Screen_Updateversion_screen_init(void); /* 0xfd6c8 */
void EnterUpdatePage(int mode); /* 0x1021fc: asks for updates: 1 printer online, 2 USB, 3 and 4 boards, 5 and 6 boxes */
void UpdateversionShowProgress(unsigned char state, const char *percent); /* 0x10231c */
void UpdateversionShowNew(int mode, char *model, char *version, char *size, char *text, int there,
                          bool important); /* 0x1030ac */
void UpdateversionShowLanguage(void);           /* 0x104470 */
void UpdateversionSetFromCheck(unsigned char box); /* 0x105014 */
void UpdateversionShowUsbBoxVersion(unsigned char box, const char *version); /* 0x105048 */
void UpdateversionShowOnlineBoxVersion(unsigned char box, const char *version); /* 0x105334 */
unsigned long long UpdateversionGetDismissTime(void);           /* 0x105a04: when the last offer was put off, ms */

/* nothing in stock's program calls these */
void UpdateversionUsbReady(int unused);                         /* 0x104d1c */
void UpdateversionUsbBooting(int unused);                       /* 0x104d8c */
void UpdateversionOnlineReady(int unused);                      /* 0x104e8c */
void UpdateversionOnlineBooting(int unused);                    /* 0x104ec4 */

#endif
