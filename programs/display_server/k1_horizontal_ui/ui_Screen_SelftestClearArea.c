/* First start, page 2: keep the space round the printer free.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestClearArea.c (0x61194-0x62154), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestClearArea.h"

#include <stdio.h>

#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"

lv_obj_t *ui_Screen_SelftestClearArea;
lv_obj_t *labelWelcomeToYourNew;
lv_obj_t *selftestClearAreaImagePrinter;
lv_obj_t *labelPleaseKeepTheGreen;
lv_obj_t *selftestClearAreaPanelBody;
lv_obj_t *selftestClearAreaLabelNext;
lv_obj_t *selftestClearAreaLabelPrev;
lv_obj_t *selftestClearAreaButtonNext;
lv_obj_t *selftestClearAreaButtonPrev;
lv_obj_t *selftestClearAreaLabelPicture;

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_SELFTEST_SCREWS);
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_SELFTEST_PRIVACY_POLICY);
    }
}

static void ui_event_Screen_SelftestClearArea(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
}

void ui_Screen_SelftestClearArea_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_SelftestClearArea = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestClearArea, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SelftestClearArea, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SelftestClearArea, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestClearArea, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_SelftestClearArea, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelWelcomeToYourNew = lv_label_create(ui_Screen_SelftestClearArea);
    lv_obj_set_width(labelWelcomeToYourNew, LV_SIZE_CONTENT);
    lv_obj_set_height(labelWelcomeToYourNew, LV_SIZE_CONTENT);
    lv_obj_set_x(labelWelcomeToYourNew, 0);
    lv_obj_set_y(labelWelcomeToYourNew, 16);
    lv_obj_set_align(labelWelcomeToYourNew, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(labelWelcomeToYourNew, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelWelcomeToYourNew, textWelcomeToYourNewCreality3D[language]);
    lv_obj_set_style_text_color(labelWelcomeToYourNew, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelWelcomeToYourNew, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelWelcomeToYourNew, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestClearAreaPanelBody = lv_obj_create(ui_Screen_SelftestClearArea);
    lv_obj_set_width(selftestClearAreaPanelBody, 780);
    lv_obj_set_height(selftestClearAreaPanelBody, 56);
    lv_obj_set_x(selftestClearAreaPanelBody, 0);
    lv_obj_set_y(selftestClearAreaPanelBody, 52);
    lv_obj_set_align(selftestClearAreaPanelBody, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(selftestClearAreaPanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestClearAreaPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestClearAreaPanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestClearAreaPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestClearAreaPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(selftestClearAreaPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(selftestClearAreaPanelBody, LV_OBJ_FLAG_HIDDEN);
    labelPleaseKeepTheGreen = lv_label_create(ui_Screen_SelftestClearArea);
    lv_obj_set_width(labelPleaseKeepTheGreen, 770);
    lv_obj_set_height(labelPleaseKeepTheGreen, LV_SIZE_CONTENT);
    lv_label_set_text(labelPleaseKeepTheGreen, textPleaseKeepTheGreenAreaClean[language]);
    lv_obj_align(labelPleaseKeepTheGreen, LV_ALIGN_TOP_MID, 0, 48);
    lv_obj_set_style_text_color(labelPleaseKeepTheGreen, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPleaseKeepTheGreen, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPleaseKeepTheGreen, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPleaseKeepTheGreen, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelPleaseKeepTheGreen, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestClearAreaLabelPicture = lv_label_create(ui_Screen_SelftestClearArea);
    lv_obj_set_width(selftestClearAreaLabelPicture, 620);
    lv_obj_set_height(selftestClearAreaLabelPicture, 284);
    lv_obj_set_x(selftestClearAreaLabelPicture, 90);
    lv_obj_set_y(selftestClearAreaLabelPicture, 106);
    lv_label_set_long_mode(selftestClearAreaLabelPicture, LV_LABEL_LONG_DOT);
    lv_label_set_text(selftestClearAreaLabelPicture, "");
    lv_obj_set_style_radius(selftestClearAreaLabelPicture, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestClearAreaLabelPicture, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestClearAreaLabelPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[256] = {0};
    if (deviceModel == 1017) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2_s1_boot_machine.png");
    } else if (deviceModel == 1018) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_f028_boot_machine.png");
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_boot4.png");
    }
    selftestClearAreaImagePrinter = lv_img_create(selftestClearAreaLabelPicture);
    lv_img_set_src(selftestClearAreaImagePrinter, text);
    lv_obj_set_width(selftestClearAreaImagePrinter, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestClearAreaImagePrinter, LV_SIZE_CONTENT);
    if (deviceModel == 1018) {
        lv_obj_set_y(selftestClearAreaImagePrinter, -7);
    }
    lv_obj_set_align(selftestClearAreaImagePrinter, LV_ALIGN_CENTER);
    lv_obj_add_flag(selftestClearAreaImagePrinter, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(selftestClearAreaImagePrinter, LV_OBJ_FLAG_SCROLLABLE);
    selftestClearAreaButtonPrev = lv_btn_create(ui_Screen_SelftestClearArea);
    lv_obj_set_width(selftestClearAreaButtonPrev, 146);
    lv_obj_set_height(selftestClearAreaButtonPrev, 60);
    lv_obj_set_x(selftestClearAreaButtonPrev, 200);
    lv_obj_set_y(selftestClearAreaButtonPrev, 400);
    lv_obj_set_align(selftestClearAreaButtonPrev, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(selftestClearAreaButtonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestClearAreaButtonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestClearAreaButtonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestClearAreaButtonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestClearAreaButtonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestClearAreaButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestClearAreaButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestClearAreaLabelPrev = lv_label_create(selftestClearAreaButtonPrev);
    lv_obj_set_width(selftestClearAreaLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestClearAreaLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestClearAreaLabelPrev, LV_ALIGN_CENTER);
    lv_label_set_long_mode(selftestClearAreaLabelPrev, LV_LABEL_LONG_DOT);
    lv_label_set_text(selftestClearAreaLabelPrev, textPrev[language]);
    lv_obj_set_style_text_color(selftestClearAreaLabelPrev, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestClearAreaLabelPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestClearAreaLabelPrev, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestClearAreaButtonNext = lv_btn_create(ui_Screen_SelftestClearArea);
    lv_obj_set_width(selftestClearAreaButtonNext, 146);
    lv_obj_set_height(selftestClearAreaButtonNext, 60);
    lv_obj_set_x(selftestClearAreaButtonNext, -200);
    lv_obj_set_y(selftestClearAreaButtonNext, 400);
    lv_obj_set_align(selftestClearAreaButtonNext, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(selftestClearAreaButtonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestClearAreaButtonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestClearAreaButtonNext, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestClearAreaButtonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestClearAreaButtonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestClearAreaButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestClearAreaButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestClearAreaLabelNext = lv_label_create(selftestClearAreaButtonNext);
    lv_obj_set_width(selftestClearAreaLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestClearAreaLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestClearAreaLabelNext, LV_ALIGN_CENTER);
    lv_label_set_long_mode(selftestClearAreaLabelNext, LV_LABEL_LONG_DOT);
    lv_label_set_text(selftestClearAreaLabelNext, textNext[language]);
    lv_obj_set_style_text_color(selftestClearAreaLabelNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestClearAreaLabelNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestClearAreaLabelNext, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(selftestClearAreaButtonPrev, ui_event_buttonPrev, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestClearAreaButtonNext, ui_event_buttonNext, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SelftestClearArea, ui_event_Screen_SelftestClearArea, LV_EVENT_ALL, NULL);
}

void SelftestClearAreaShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelWelcomeToYourNew != NULL) {
        lv_label_set_text(labelWelcomeToYourNew, textWelcomeToYourNewCreality3D[language]);
    }
    if (labelPleaseKeepTheGreen != NULL) {
        lv_label_set_text(labelPleaseKeepTheGreen, textPleaseKeepTheGreenAreaClean[language]);
        lv_obj_update_layout(labelPleaseKeepTheGreen);
        lv_coord_t height = lv_obj_get_height(labelPleaseKeepTheGreen);
        if (height > 30) {
            lv_obj_align(labelPleaseKeepTheGreen, LV_ALIGN_TOP_MID, 0, 48);
        } else {
            lv_obj_align(labelPleaseKeepTheGreen, LV_ALIGN_TOP_MID, 0, 56);
        }
    }
    if (selftestClearAreaLabelNext != NULL) {
        lv_label_set_text(selftestClearAreaLabelNext, textNext[language]);
    }
    if (selftestClearAreaLabelPrev != NULL) {
        lv_label_set_text(selftestClearAreaLabelPrev, textPrev[language]);
    }
}
