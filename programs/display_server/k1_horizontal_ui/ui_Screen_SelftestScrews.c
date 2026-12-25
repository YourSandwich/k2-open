/* First start, page 1: take out the four screws that hold the bed.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestScrews.c (0x605e4-0x61194), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestScrews.h"

#include <stdio.h>

#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"

lv_obj_t *ui_Screen_SelftestScrews;
lv_obj_t *selftestScrewsButtonPrev;
lv_obj_t *selftestScrewsLabelPrev;
lv_obj_t *selftestScrewsLabelNext;
lv_obj_t *selftestScrewsButtonNext;
lv_obj_t *labelPleaseRemoveTheFour;
void *selftestScrewsUnused1;
lv_obj_t *selftestScrewsImagePrinter;
lv_obj_t *selftestScrewsLabelPicture;

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_CHANGE_LANGUAGE);
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_SELFTEST_CLEAR_AREA);
    }
}

void ui_Screen_SelftestScrews_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_SelftestScrews = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestScrews, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SelftestScrews, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SelftestScrews, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestScrews, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_SelftestScrews, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPleaseRemoveTheFour = lv_label_create(ui_Screen_SelftestScrews);
    lv_obj_set_width(labelPleaseRemoveTheFour, 770);
    lv_obj_set_height(labelPleaseRemoveTheFour, LV_SIZE_CONTENT);
    lv_obj_align(labelPleaseRemoveTheFour, LV_ALIGN_TOP_MID, 0, 30);
    lv_label_set_text(labelPleaseRemoveTheFour, textPleaseRemoveTheFourScrewsA[language]);
    lv_obj_set_style_text_color(labelPleaseRemoveTheFour, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPleaseRemoveTheFour, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPleaseRemoveTheFour, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPleaseRemoveTheFour, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestScrewsLabelPicture = lv_label_create(ui_Screen_SelftestScrews);
    lv_obj_set_width(selftestScrewsLabelPicture, 620);
    lv_obj_set_height(selftestScrewsLabelPicture, 286);
    lv_obj_set_x(selftestScrewsLabelPicture, 90);
    lv_obj_set_y(selftestScrewsLabelPicture, 104);
    lv_label_set_long_mode(selftestScrewsLabelPicture, LV_LABEL_LONG_DOT);
    lv_label_set_text(selftestScrewsLabelPicture, "");
    lv_obj_set_style_radius(selftestScrewsLabelPicture, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestScrewsLabelPicture, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestScrewsLabelPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[256] = {0};
    if (deviceModel == 1015) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_boot0_K2.png");
    } else if (deviceModel == 1014) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_boot0_K2.png");
    } else if (deviceModel == 1017) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_boot0_K2.png");
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_boot0.png");
    }
    selftestScrewsImagePrinter = lv_img_create(selftestScrewsLabelPicture);
    lv_img_set_src(selftestScrewsImagePrinter, text);
    lv_obj_set_width(selftestScrewsImagePrinter, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestScrewsImagePrinter, LV_SIZE_CONTENT);
    lv_obj_align(selftestScrewsImagePrinter, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(selftestScrewsImagePrinter, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(selftestScrewsImagePrinter, LV_OBJ_FLAG_SCROLLABLE);
    selftestScrewsButtonPrev = lv_btn_create(ui_Screen_SelftestScrews);
    lv_obj_set_width(selftestScrewsButtonPrev, 146);
    lv_obj_set_height(selftestScrewsButtonPrev, 60);
    lv_obj_set_x(selftestScrewsButtonPrev, 200);
    lv_obj_set_y(selftestScrewsButtonPrev, 400);
    lv_obj_set_align(selftestScrewsButtonPrev, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(selftestScrewsButtonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestScrewsButtonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestScrewsButtonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestScrewsButtonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestScrewsButtonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestScrewsButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestScrewsButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestScrewsLabelPrev = lv_label_create(selftestScrewsButtonPrev);
    lv_obj_set_width(selftestScrewsLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestScrewsLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestScrewsLabelPrev, LV_ALIGN_CENTER);
    lv_label_set_long_mode(selftestScrewsLabelPrev, LV_LABEL_LONG_DOT);
    lv_label_set_text(selftestScrewsLabelPrev, textPrev[language]);
    lv_obj_set_style_text_color(selftestScrewsLabelPrev, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestScrewsLabelPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestScrewsLabelPrev, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestScrewsButtonNext = lv_btn_create(ui_Screen_SelftestScrews);
    lv_obj_set_width(selftestScrewsButtonNext, 146);
    lv_obj_set_height(selftestScrewsButtonNext, 60);
    lv_obj_set_x(selftestScrewsButtonNext, -200);
    lv_obj_set_y(selftestScrewsButtonNext, 400);
    lv_obj_set_align(selftestScrewsButtonNext, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(selftestScrewsButtonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestScrewsButtonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestScrewsButtonNext, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestScrewsButtonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestScrewsButtonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestScrewsButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestScrewsButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestScrewsLabelNext = lv_label_create(selftestScrewsButtonNext);
    lv_obj_set_width(selftestScrewsLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestScrewsLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestScrewsLabelNext, LV_ALIGN_CENTER);
    lv_label_set_long_mode(selftestScrewsLabelNext, LV_LABEL_LONG_DOT);
    lv_label_set_text(selftestScrewsLabelNext, textNext[language]);
    lv_obj_set_style_text_color(selftestScrewsLabelNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestScrewsLabelNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestScrewsLabelNext, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(selftestScrewsButtonNext, ui_event_buttonNext, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestScrewsButtonPrev, ui_event_buttonPrev, LV_EVENT_ALL, NULL);
}

void SelftestScrewsShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelPleaseRemoveTheFour != NULL) {
        lv_label_set_text(labelPleaseRemoveTheFour, textPleaseRemoveTheFourScrewsA[language]);
    }
    if (selftestScrewsLabelPrev != NULL) {
        lv_label_set_text(selftestScrewsLabelPrev, textPrev[language]);
    }
    if (selftestScrewsLabelNext != NULL) {
        lv_label_set_text(selftestScrewsLabelNext, textNext[language]);
    }
}
