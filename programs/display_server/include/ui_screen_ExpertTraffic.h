/* Flow in percent: display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertTraffic.c, by stock entry. Names are
 * ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_EXPERTTRAFFIC_H
#define UI_SCREEN_EXPERTTRAFFIC_H

#include "lvgl/lvgl.h"

void ExpertTrafficShowPercent(int percent);     /* 0x1599bc: the flow */
void ui_screen_ExpertTraffic_screen_init(void); /* 0x159c98: a part of the expert page */
void ExpertTrafficOpen(void);                   /* 0x15a58c */
void ExpertTrafficShowLanguage(void);           /* 0x15a638 */

/* nobody calls these */
void ExpertTrafficCreateLabel(lv_obj_t *parent, lv_obj_t *label, unsigned short width, unsigned short height, const char *text,
                              const lv_font_t *font, lv_color_t color); /* 0x1595fc */
void ExpertTrafficLoad(void);                                 /* 0x15a610 */

#endif
