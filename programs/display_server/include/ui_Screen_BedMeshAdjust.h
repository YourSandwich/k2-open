/* Measure the bed by hand or by itself, and its values: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_Screen_BedMeshAdjust.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_BEDMESHADJUST_H
#define UI_SCREEN_BEDMESHADJUST_H

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_Screen_BedMeshAdjust; /* 0x137b120 */

void BedMeshAdjustFreeButtons(void);  /* 0x602d0: the measurement is over */
void BedMeshAdjustOpen(void);         /* 0x60340 */
void BedMeshAdjustShowLanguage(void); /* 0x60460 */

/* nobody calls these */
void ui_Screen_BedMeshAdjust_screen_init(void);               /* 0x5e90c */
void BedMeshAdjustShowMesh(int length, char *text);           /* 0x5fb5c */
void BedMeshAdjustShowPoint(unsigned int length, char *text); /* 0x5ff7c */
void BedMeshAdjustChoose(lv_event_t *e);                      /* 0x60370 */
void BedMeshAdjustEmpty(int unused);                          /* 0x60440 */

#endif
