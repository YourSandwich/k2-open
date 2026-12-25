/* One video in the list of time-lapse videos.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_custom_vedioinfo_part.c (0x128a3c-0x129c2c), 1:1 reference. GPLv3. */
#include "ui_custom_vedioinfo_part.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "return_nothing.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Widgets.h"
#include "ui_screen_VedioInfo.h"

static void VideoPartOpen(VideoPart *part);

static void ui_event_VideoPart(lv_event_t *e)
{
    lv_event_code_t event_code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    VideoPart *part = lv_event_get_user_data(e);
    if (event_code == LV_EVENT_CLICKED) {
        ChangePage(29);
        VideoPartOpen(part);
    }
}

/* Without memory it returns nothing, as stock. */
VideoPart *VideoPartCreate(lv_obj_t *parent, short x, short y)
{
    VideoPart *part = lv_mem_alloc(sizeof(VideoPart));
    if (part == NULL) {
        RETURN_NOTHING;
    } else {
        unsigned char language = GetLanguage();
        lv_obj_t *panel = lv_obj_create(parent);
        part->parent = parent;
        part->panel = panel;
        lv_obj_set_width(panel, 690);
        lv_obj_set_height(panel, 92);
        lv_obj_set_x(panel, x);
        lv_obj_set_y(panel, y);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_top(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_bottom(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        char text[40] = {0};
        lv_obj_t *nameTitle = lv_label_create(panel);
        part->nameTitle = nameTitle;
        lv_obj_set_width(nameTitle, 160);
        lv_obj_set_height(nameTitle, 30);
        lv_obj_set_x(nameTitle, 132);
        lv_obj_set_y(nameTitle, 0);
        lv_label_set_long_mode(nameTitle, LV_LABEL_LONG_SCROLL);
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "%s:", textFileName[language]);
        lv_label_set_text(nameTitle, text);
        lv_obj_set_style_text_color(nameTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(nameTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(nameTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(nameTitle, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *nameLabel = lv_label_create(panel);
        part->nameLabel = nameLabel;
        lv_obj_set_width(nameLabel, 480);
        lv_obj_set_height(nameLabel, 30);
        lv_obj_set_x(nameLabel, 132);
        lv_obj_set_y(nameLabel, 0);
        lv_label_set_long_mode(nameLabel, LV_LABEL_LONG_SCROLL);
        lv_label_set_text(nameLabel, "");
        lv_obj_set_style_text_color(nameLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(nameLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(nameLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(nameLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *frame = lv_obj_create(panel);
        lv_obj_set_width(frame, 92);
        lv_obj_set_height(frame, 92);
        lv_obj_set_x(frame, 22);
        lv_obj_set_y(frame, 0);
        lv_obj_clear_flag(frame, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(frame, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(frame, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(frame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *image = lv_img_create(frame);
        part->image = image;
        lv_obj_set_width(image, LV_SIZE_CONTENT);
        lv_obj_set_height(image, LV_SIZE_CONTENT);
        lv_obj_set_align(image, LV_ALIGN_CENTER);
        lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_t *durationTitle = lv_label_create(panel);
        part->durationTitle = durationTitle;
        lv_obj_set_width(durationTitle, LV_SIZE_CONTENT);
        lv_obj_set_height(durationTitle, 30);
        lv_obj_set_x(durationTitle, 132);
        lv_obj_set_y(durationTitle, 0);
        lv_obj_set_align(durationTitle, LV_ALIGN_LEFT_MID);
        lv_label_set_long_mode(durationTitle, LV_LABEL_LONG_SCROLL_CIRCULAR);
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "%s:", textLength[language]);
        lv_label_set_text(durationTitle, text);
        lv_obj_set_style_text_color(durationTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(durationTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(durationTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(durationTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *durationLabel = lv_label_create(panel);
        part->durationLabel = durationLabel;
        lv_obj_set_width(durationLabel, 300);
        lv_obj_set_height(durationLabel, 30);
        lv_obj_align_to(durationLabel, durationTitle, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
        lv_label_set_long_mode(durationLabel, LV_LABEL_LONG_SCROLL);
        lv_label_set_text(durationLabel, "");
        lv_obj_set_style_text_color(durationLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(durationLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(durationLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(durationLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *timeTitle = lv_label_create(panel);
        part->timeTitle = timeTitle;
        lv_obj_set_width(timeTitle, LV_SIZE_CONTENT);
        lv_obj_set_height(timeTitle, 30);
        lv_obj_set_x(timeTitle, 132);
        lv_obj_set_y(timeTitle, 0);
        lv_obj_set_align(timeTitle, LV_ALIGN_BOTTOM_LEFT);
        lv_label_set_long_mode(timeTitle, LV_LABEL_LONG_SCROLL);
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "%s:", textDate[language]);
        lv_label_set_text(timeTitle, text);
        lv_obj_set_style_text_color(timeTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(timeTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(timeTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(timeTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *timeLabel = lv_label_create(panel);
        part->timeLabel = timeLabel;
        lv_obj_set_width(timeLabel, 300);
        lv_obj_set_height(timeLabel, 30);
        lv_obj_set_x(timeLabel, 300);
        lv_obj_set_y(timeLabel, 0);
        lv_obj_align_to(timeLabel, timeTitle, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
        lv_label_set_long_mode(timeLabel, LV_LABEL_LONG_SCROLL);
        lv_label_set_text(timeLabel, "");
        lv_obj_set_style_text_color(timeLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(timeLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(timeLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(timeLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *arrow = lv_img_create(panel);
        part->arrow = arrow;
        lv_img_set_src(arrow, &ui_img_shared_14x28);
        lv_obj_set_width(arrow, 14);
        lv_obj_set_height(arrow, 28);
        lv_obj_set_x(arrow, -46);
        lv_obj_set_y(arrow, 0);
        lv_obj_set_align(arrow, LV_ALIGN_RIGHT_MID);
        lv_obj_add_flag(arrow, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(arrow, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_event_cb(part->panel, ui_event_VideoPart, LV_EVENT_ALL, part);
        lv_obj_add_flag(part->nameTitle, LV_OBJ_FLAG_HIDDEN);
        return part;
    }
}

void VideoPartDelete(VideoPart *part)
{
    if (part == NULL) {
        return;
    }
    if (part->panel != NULL) {
        lv_obj_del(part->panel);
        part->panel = NULL;
    }
    lv_memset_00(part, sizeof(VideoPart));
    lv_mem_free(part);
}

void VideoPartSetVideo(VideoPart *part, const VideoInfo *video, unsigned short id)
{
    if (part == NULL) {
        return;
    }
    part->id = id;
    if (video == NULL) {
        if (part->nameLabel != NULL) {
            lv_label_set_text(part->nameLabel, "");
        }
        if (part->timeLabel != NULL) {
            lv_label_set_text(part->timeLabel, "");
        }
        if (part->durationLabel != NULL) {
            lv_label_set_text(part->durationLabel, "");
        }
        part->printTime = 0;
        part->location = 0;
        part->interval = 0;
        part->frameRate = 0;
        part->time = 0;
        part->duration = 0;
        memset(part->picture, 0, sizeof(part->picture));
        return;
    }
    if (part->nameLabel != NULL) {
        lv_label_set_text(part->nameLabel, video->name);
    }
    char text[20] = {0};
    time_t time = video->time;
    struct tm *date = localtime(&time);
    snprintf(text, sizeof(text), "%d/%02d/%02d %02d:%02d", date->tm_year + 1900, date->tm_mon + 1, date->tm_mday,
             date->tm_hour, date->tm_min);
    if (part->timeLabel != NULL) {
        lv_label_set_text(part->timeLabel, text);
    }
    memset(text, 0, sizeof(text));
    if (video->duration <= 59) {
        sprintf(text, "%ds", video->duration);
    } else {
        sprintf(text, "%dm%02ds", video->duration / 60, video->duration % 60);
    }
    if (part->durationLabel != NULL) {
        lv_label_set_text(part->durationLabel, text);
    }
    if (part->image != NULL) {
        char picture[258] = {0};
        snprintf(picture, sizeof(picture), "%s:%s", "S", video->picture);
        lv_img_set_src(part->image, picture);
        lv_obj_update_layout(part->image);
        lv_coord_t width = lv_obj_get_width(part->image);
        lv_coord_t height = lv_obj_get_height(part->image);
        if (width > 0 && height > 0) {
            int size = LV_MAX(width, height);
            int scale = 92 * 256 / size;
            logcImpl(1, "k1_horizontal_ui/ui_custom_vedioinfo_part.c:264",
                     "delay vedio img width: %d,height:%d, scale:%d", width, height, scale);
            lv_img_set_zoom(part->image, scale);
        } else {
            logcImpl(2, "k1_horizontal_ui/ui_custom_vedioinfo_part.c:270", "delay vedio img width: %d,height:%d", width,
                     height);
        }
    }
    part->printTime = video->printTime;
    part->frameRate = video->frameRate;
    part->interval = video->interval;
    part->location = video->location;
    part->time = video->time;
    part->duration = video->duration;
    strncpy(part->picture, video->picture, sizeof(part->picture));
}

static void VideoPartOpen(VideoPart *part)
{
    if (part != NULL) {
        VideoInfoShow(part->id, lv_label_get_text(part->nameLabel), part->picture, part->time, part->duration,
                      part->location, part->interval, part->frameRate);
    }
}

void VideoPartShowLanguage(VideoPart *part)
{
    if (part == NULL) {
        return;
    }
    unsigned char language = GetLanguage();
    char text[40] = {0};
    if (part->nameTitle != NULL) {
        snprintf(text, sizeof(text), "%s:", textFileName[language]);
        lv_label_set_text(part->nameTitle, text);
    }
    if (part->durationTitle != NULL) {
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "%s:", textLength[language]);
        lv_label_set_text(part->durationTitle, text);
        FitLabel(part->durationTitle, lv_font24.font, 0, 0, 300, 0);
        lv_obj_align_to(part->durationLabel, part->durationTitle, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    }
    if (part->timeTitle != NULL) {
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "%s:", textDate[language]);
        lv_label_set_text(part->timeTitle, text);
        FitLabel(part->timeTitle, lv_font24.font, 0, 0, 300, 0);
        lv_obj_align_to(part->timeLabel, part->timeTitle, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    }
}
