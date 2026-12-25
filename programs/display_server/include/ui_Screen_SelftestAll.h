/* The check itself: fans, heaters, motors, bed: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestAll.c,
 * by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SELFTESTALL_H
#define UI_SCREEN_SELFTESTALL_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

typedef enum {
    CHECK_NOZZLE,
    CHECK_BED,
    CHECK_NOZZLE_FAN,
    CHECK_MODEL_FAN,
    CHECK_CUTTER,
    CHECK_SHAPING,
    CHECK_LEVELING, /* on a K2 Plus in the first start: the three Z axes */
    CHECK_BELTS,
} SelftestCheck;
#define CHECK_END (-1) /* behind the last one of a list */

/* The picture of a check that runs. */
typedef struct {
    lv_obj_t *panel;
    lv_timer_t *timer;
} Checking;

/* One line of the list of checks. */
typedef struct {
    lv_obj_t *panel;
    lv_obj_t *name;
    lv_obj_t *result;
    Checking checking;
} CheckLine;

extern lv_obj_t *ui_Screen_SelftestAll; /* 0x1ab80a4 */
extern bool startSelftestUpload;        /* 0x1ab80bc: the log goes to Creality from the first start */

void ui_Screen_SelftestAll_screen_init(void);                 /* 0xd5724 */
void SelftestAllShowLanguage(void);                           /* 0xd6c08 */
void SelftestAllShowTemp(int nozzle, int bed, int bedTarget); /* 0xd6c74: the heating as a test */
bool IsSelftestAllShown(void);                                /* 0xd6ff4 */
void SelftestAllCheckDone(SelftestCheck check, bool good);    /* 0xd7fcc */
void SelftestAllSetChecks(const int *checks, int count);      /* 0xd8244: the calibrations that are ticked */

/* nobody calls these */
void delete_singlecheck_obj(CheckLine line); /* 0xd7720 */

#endif
