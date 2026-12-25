/* Wearing parts of the printer: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_consumable_parts_replacement.c,
 * by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_CONSUMABLE_PARTS_REPLACEMENT_H
#define UI_SCREEN_CONSUMABLE_PARTS_REPLACEMENT_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_consumable_parts_replacement; /* 0x207a330 */

void ui_screen_consumable_parts_replacement_screen_init(void); /* 0x192570 */
void PartsShowLanguage(void);                                  /* 0x194970 */
void PartsShowTubeDue(bool due);                               /* 0x195550: the red point, as the next four */
void PartsShowNozzleWiperDue(bool due);                        /* 0x1955c8 */
void PartsShowAirFilterDue(bool due);                          /* 0x195640 */
void PartsShowCutterDue(bool due);                             /* 0x1956b8 */
void PartsShowNozzleDue(bool due);                             /* 0x195730 */

#endif
