/* One print in that list: display-server 1.1.8.0's k1_horizontal_ui/ui_custom_print_history_part.c, by stock entry.
 * Names are ours: stock is stripped. GPLv3. */
#ifndef UI_CUSTOM_PRINT_HISTORY_PART_H
#define UI_CUSTOM_PRINT_HISTORY_PART_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

/* What the screen draws for one print that is over. */
typedef struct {
    lv_obj_t *parent;
    lv_obj_t *panel;
    lv_obj_t *image;
    lv_obj_t *nameLabel;
    lv_obj_t *timeLabel;     /* 0x10 */
    lv_obj_t *durationLabel;
    lv_obj_t *stateImage;
    int id;
    bool exists;             /* 0x20: the file is still there */
} HistoryPart;
_Static_assert(sizeof(HistoryPart) == 0x24, "stock size");

HistoryPart *HistoryPartCreate(lv_obj_t *parent, short x, short y); /* 0x126964 */
void HistoryPartSetFile(HistoryPart *part, int id, const char *picture, char *name, long long time, int duration,
                        bool good, bool exists); /* 0x127074 */
void HistoryPartShowLanguage(HistoryPart *part); /* 0x127420: empty */

#endif
