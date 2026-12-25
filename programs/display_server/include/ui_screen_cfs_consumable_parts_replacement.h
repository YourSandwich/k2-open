/* Wearing parts of the CFS: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_cfs_consumable_parts_replacement.c,
 * by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_CFS_CONSUMABLE_PARTS_REPLACEMENT_H
#define UI_SCREEN_CFS_CONSUMABLE_PARTS_REPLACEMENT_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_cfs_consumable_parts_replacement; /* 0x207a32c */

void ui_screen_cfs_consumable_parts_replacement_screen_init(void); /* 0x190914 */
void CfsPartsShowLanguage(void);                                   /* 0x191e58 */
void CfsPartsShowTubeDue(bool due);                                /* 0x1922e4: the red point */
void CfsPartsShowDesiccantDue(bool due);                           /* 0x19235c */

#endif
