/* One video in the list: display-server 1.1.8.0's k1_horizontal_ui/ui_custom_vedioinfo_part.c, by stock entry. Names
 * are ours: stock is stripped. GPLv3. */
#ifndef UI_CUSTOM_VEDIOINFO_PART_H
#define UI_CUSTOM_VEDIOINFO_PART_H

#include "lvgl/lvgl.h"

#include "lvgl_horizontal_screen_interface.h"

/* What the screen draws for one time-lapse video. */
typedef struct {
    lv_obj_t *parent;
    lv_obj_t *panel;
    lv_obj_t *image;
    lv_obj_t *nameTitle;
    lv_obj_t *nameLabel;     /* 0x10 */
    lv_obj_t *timeTitle;
    lv_obj_t *timeLabel;     /* 0x18 */
    lv_obj_t *durationTitle;
    lv_obj_t *durationLabel; /* 0x20 */
    lv_obj_t *arrow;
    char picture[0x100];
    unsigned int printTime;
    long long time;          /* 0x130 */
    unsigned int duration;   /* s */
    short id;                /* 0x13c */
    unsigned short location;
    unsigned short interval;
    unsigned short frameRate;
} VideoPart;
_Static_assert(sizeof(VideoPart) == 0x148, "stock size");

VideoPart *VideoPartCreate(lv_obj_t *parent, short x, short y); /* 0x128b2c */
void VideoPartSetVideo(VideoPart *part, const VideoInfo *video, unsigned short id); /* 0x12947c: NULL: empty */
void VideoPartShowLanguage(VideoPart *part);                    /* 0x129a20 */

#endif
