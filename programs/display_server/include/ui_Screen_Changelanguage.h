/* The language: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Changelanguage.c, by stock entry. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_CHANGELANGUAGE_H
#define UI_SCREEN_CHANGELANGUAGE_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_Changelanguage; /* 0x2079a6c */

const char *GetFirstStartMark(void); /* 0x621a4: a file of this name on the USB stick starts the first start again */
void ui_Screen_Changelanguage_screen_init(void);         /* 0x621c4 */
const char *ChangelanguageGetName(signed char language); /* 0x654ac: and chooses it */
void ChangelanguageShowLanguage(void);                   /* 0x65514 */
void ChangelanguageDone(unsigned char language);         /* 0x65640 */

/* nothing in stock's program calls these */
void StartBeltTest(void);                                       /* 0x6569c */

#endif
