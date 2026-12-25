/* Maintenance: rails, camera, fans: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_daily_maintenance.c, by
 * stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_DAILY_MAINTENANCE_H
#define UI_SCREEN_DAILY_MAINTENANCE_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

extern lv_obj_t *ui_screen_daily_maintenance; /* 0x207a334 */

void ui_screen_daily_maintenance_screen_init(void); /* 0x1959b4 */
void MaintenanceShowLanguage(void);                 /* 0x197380 */
void MaintenanceShowLubricationDue(bool due);       /* 0x197ac0: the red point, as the next two */
void MaintenanceShowCameraDue(bool due);            /* 0x197b38 */
void MaintenanceShowFanDue(bool due);               /* 0x197bb0 */

#endif
