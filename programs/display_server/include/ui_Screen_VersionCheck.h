/* The versions of printer and CFS: display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_VersionCheck.c, by stock
 * entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_VERSIONCHECK_H
#define UI_SCREEN_VERSIONCHECK_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

/* What the page shows of the printer or of a box: malloc'ed once, never freed. */
typedef struct {
    lv_obj_t *panel;
    lv_obj_t *nameLabel;
    lv_obj_t *versionLabel;
    lv_obj_t *newDot; /* red: there is a newer version */
} VersionRow;

extern lv_obj_t *ui_Screen_VersionCheck; /* 0x207a27c */

void ui_Screen_VersionCheck_screen_init(void);                  /* 0x1067cc */
void VersionCheckShowLanguage(void);                            /* 0x1081c0 */
void VersionCheckShowVersion(const char *version);              /* 0x10834c */
void VersionCheckShowNew(bool there);                           /* 0x1088f0 */
void VersionCheckShowNewBoxes(unsigned char boxes, bool there); /* 0x108984 */
void VersionCheckHideNewBoxes(void);                            /* 0x108b10 */
bool IsVersionCheckShown(void);                                 /* 0x108bac */

/* nothing in stock's program calls these */
bool VersionRowSetPressed(VersionRow *row, void (*callback)(lv_event_t *), void *data); /* 0x10675c */

#endif
