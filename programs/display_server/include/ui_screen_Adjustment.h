/* An older page for moves, temperatures and speed: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_Adjustment.c,
 * by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_ADJUSTMENT_H
#define UI_SCREEN_ADJUSTMENT_H

#include "lvgl/lvgl.h"

void AdjustmentShowZOffset(float offset);   /* 0x12ceec */
void AdjustmentShowPrintSpeed(int percent); /* 0x12cf44 */
void AdjustmentShowPrintFlow(int percent);  /* 0x12cf9c */
void AdjustmentShowLanguage(void);          /* 0x12cff4 */

/* nobody calls these */
void ui_event_smallZStep(lv_event_t *e);     /* 0x129de0 */
void ui_event_largeZStep(lv_event_t *e);     /* 0x129e28 */
void ui_event_zUp(lv_event_t *e);            /* 0x129f48 */
void ui_event_zDown(lv_event_t *e);          /* 0x129f90 */
void ui_event_step1(lv_event_t *e);          /* 0x129fd8 */
void ui_event_step5(lv_event_t *e);          /* 0x12a020 */
void ui_event_step10(lv_event_t *e);         /* 0x12a068 */
void ui_event_step25(lv_event_t *e);         /* 0x12a0b0 */
void ui_event_zOffset(lv_event_t *e);        /* 0x12a0f8 */
void ui_event_printSpeed(lv_event_t *e);     /* 0x12a140 */
void ui_event_printFlow(lv_event_t *e);      /* 0x12a188 */
void ui_event_switchSilent(lv_event_t *e);   /* 0x12a1d0 */
void ui_screen_Adjustment_screen_init(void); /* 0x12a3c8 */
void AdjustmentLoad(void);                   /* 0x12c4f8 */
float AdjustmentGetZStep(void);              /* 0x12c6b8 */
int AdjustmentGetStep(void);                 /* 0x12c91c */

#endif
