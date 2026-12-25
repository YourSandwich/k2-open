/* Time-lapse settings.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_camera_settings.c (0x18cec4-0x190778), 1:1 reference. GPLv3. */
#include "ui_screen_camera_settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_numbers_keys.h"
#include "ui_screen_PrintHome.h"

lv_obj_t *ui_screen_camera_settings;
static const char *frameRateNames[2] = {"MP4-15", "MP4-25"};
static short frameRates[2] = {15, 25};
static const char *positionNames[2] = {"每层起始位置", "喷头移开时"};
static char positions[2] = {'0', '1'};
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *labelTimeLapse;
static lv_obj_t *switchTimeLapse;
static lv_obj_t *labelPosition;
static lv_obj_t *labelInterval;
static lv_obj_t *labelFrameRate;
static lv_obj_t *dropdownPosition;
static lv_obj_t *labelSeconds;
static lv_obj_t *dropdownFrameRate;
static bool isTimeLapseOn;
static unsigned char isFrameRateListStyled;
static unsigned char isPositionListStyled;
lv_obj_t *labelAI;
lv_obj_t *imageAIArrow;
lv_obj_t *labelVideoList;
lv_obj_t *panelAI;
lv_obj_t *imageAI;
lv_obj_t *imageVideoListArrow;
lv_obj_t *panelVideoList;
lv_obj_t *imageVideoList;

static void SwitchTimeLapse(lv_event_t *e);
static void EnterInterval(lv_event_t *e);
static void ui_event_panelVideoList(lv_event_t *e);
static void ui_event_panelAI(lv_event_t *e);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_SETTINGS);
}

static void ui_event_switchTimeLapse(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        SwitchTimeLapse(e);
}

static void ui_event_labelSeconds(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        EnterInterval(e);
}

static void ui_event_screen_camera_settings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_camera_settings.c:109", "load camerasetting page.");
        lv_obj_add_flag(labelPosition, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(dropdownPosition, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == imageHome)
            ChangePage(PAGE_PRINT_HOME);
        if (target == imageAxisMove)
            ChangePage(PAGE_AXIS_MOVE);
        if (target == imageFiles)
            ChangePage(PAGE_FILE_MANAGE);
        if (target == imageSettings)
            ChangePage(PAGE_SETTINGS);
        if (target == imageService)
            ChangePage(PAGE_CUSTOMER_SERVICE);
    }
}

static void ui_event_dropdownFrameRate(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_READY) {
        if (isFrameRateListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(dropdownFrameRate);
        if (list == NULL)
            return;
        isFrameRateListStyled++;
        lv_obj_set_style_text_color(list, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(list, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(list, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(list, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(list, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(list, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x17CC5F), LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_SELECTED | LV_STATE_PRESSED);
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        int selected = lv_dropdown_get_selected(dropdownFrameRate);
        if (selected >= 0 && selected <= 1) {
            CmdSetVideoFrameRate(frameRates[selected]);
            CmdGetVideoFrameRate();
        }
    }
}

static void ui_event_dropdownPosition(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_READY) {
        if (isPositionListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(dropdownPosition);
        if (list == NULL)
            return;
        isPositionListStyled++;
        lv_obj_set_style_text_color(list, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(list, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(list, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(list, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(list, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(list, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x17CC5F), LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_SELECTED | LV_STATE_PRESSED);
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        int selected = lv_dropdown_get_selected(dropdownPosition);
        if (selected >= 0 && selected <= 1) {
            CmdSetVideoLocation(positions[selected]);
            CmdGetVideoLocation();
        }
    }
}

void ui_screen_camera_settings_screen_init(void)
{
    ui_screen_camera_settings = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_camera_settings, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    panelNavigation = lv_obj_create(ui_screen_camera_settings);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHome = lv_img_create(panelNavigation);
    lv_img_set_src(imageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(imageHome, 80);
    lv_obj_set_height(imageHome, 96);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(imageAxisMove, 80);
    lv_obj_set_height(imageAxisMove, 96);
    lv_obj_set_x(imageAxisMove, 0);
    lv_obj_set_y(imageAxisMove, 96);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_set_x(imageFiles, 0);
    lv_obj_set_y(imageFiles, 192);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, 96);
    lv_obj_set_x(imageSettings, 0);
    lv_obj_set_y(imageSettings, 288);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, 96);
    lv_obj_set_x(imageService, 0);
    lv_obj_set_y(imageService, 384);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBody = lv_obj_create(ui_screen_camera_settings);
    lv_obj_set_width(panelBody, 720);
    lv_obj_set_height(panelBody, 480);
    lv_obj_set_x(panelBody, 80);
    lv_obj_set_y(panelBody, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_width(panelContent, 696);
    lv_obj_set_height(panelContent, 456);
    lv_obj_set_x(panelContent, -1);
    lv_obj_set_y(panelContent, 0);
    lv_obj_set_align(panelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTitle = lv_obj_create(panelContent);
    lv_obj_set_width(panelTitle, 665);
    lv_obj_set_height(panelTitle, 65);
    lv_obj_set_x(panelTitle, 10);
    lv_obj_set_y(panelTitle, 0);
    lv_obj_clear_flag(panelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(panelTitle);
    lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTitle, 15);
    lv_obj_set_y(labelTitle, 0);
    lv_obj_set_align(labelTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelTitle, textCamera[language]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_width(buttonBack, 116);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_set_x(buttonBack, 560);
    lv_obj_set_y(buttonBack, 381);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBack = lv_label_create(buttonBack);
    lv_obj_set_width(labelBack, lv_pct(100));
    lv_obj_set_height(labelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTimeLapse = lv_label_create(panelContent);
    lv_obj_set_width(labelTimeLapse, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTimeLapse, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTimeLapse, 26);
    lv_obj_set_y(labelTimeLapse, 95);
    lv_label_set_long_mode(labelTimeLapse, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelTimeLapse, textTimeLapsePhotography[language]);
    lv_obj_set_style_text_color(labelTimeLapse, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTimeLapse, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTimeLapse, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    switchTimeLapse = lv_switch_create(panelContent);
    lv_obj_set_width(switchTimeLapse, 74);
    lv_obj_set_height(switchTimeLapse, 36);
    lv_obj_set_x(switchTimeLapse, 586);
    lv_obj_set_y(switchTimeLapse, 90);
    lv_obj_set_style_radius(switchTimeLapse, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchTimeLapse, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchTimeLapse, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchTimeLapse, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchTimeLapse, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchTimeLapse, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchTimeLapse, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchTimeLapse, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchTimeLapse, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchTimeLapse, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    labelPosition = lv_label_create(panelContent);
    lv_obj_set_width(labelPosition, 300);
    lv_obj_set_height(labelPosition, LV_SIZE_CONTENT);
    lv_obj_set_x(labelPosition, 26);
    lv_obj_set_y(labelPosition, 149);
    lv_label_set_long_mode(labelPosition, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelPosition, textCameraPosition[language]);
    lv_obj_set_style_text_color(labelPosition, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPosition, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPosition, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelInterval = lv_label_create(panelContent);
    lv_obj_set_width(labelInterval, 300);
    lv_obj_set_height(labelInterval, 28);
    lv_obj_set_x(labelInterval, 26);
    lv_obj_set_y(labelInterval, 208);
    lv_label_set_long_mode(labelInterval, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(labelInterval, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelInterval, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelInterval, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFrameRate = lv_label_create(panelContent);
    lv_obj_set_width(labelFrameRate, 300);
    lv_obj_set_height(labelFrameRate, 28);
    lv_obj_set_x(labelFrameRate, 26);
    lv_obj_set_y(labelFrameRate, 268);
    lv_label_set_long_mode(labelFrameRate, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(labelFrameRate, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFrameRate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFrameRate, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    positionNames[0] = textStartPositionOfEachLayer[language];
    positionNames[1] = textWhenExtruderMovesAway[language];
    dropdownPosition = lv_dropdown_create(panelContent);
    lv_dropdown_clear_options(dropdownPosition);
    for (int i = 0; i <= 1; i++)
        lv_dropdown_add_option(dropdownPosition, positionNames[i], i);
    lv_obj_set_width(dropdownPosition, 283);
    lv_obj_set_height(dropdownPosition, 40);
    lv_obj_set_x(dropdownPosition, 379);
    lv_obj_set_y(dropdownPosition, 149);
    lv_obj_add_flag(dropdownPosition, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownPosition, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownPosition, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownPosition, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownPosition, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownPosition, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownPosition, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownPosition, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownPosition, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownPosition, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownPosition, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(dropdownPosition, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownPosition, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(dropdownPosition, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(dropdownPosition, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownPosition, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownPosition, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownPosition, LV_TEXT_ALIGN_LEFT, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownPosition, lv_font24.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(dropdownPosition, &ui_img_shared_21x18);
    labelSeconds = lv_label_create(panelContent);
    lv_obj_set_width(labelSeconds, 89);
    lv_obj_set_height(labelSeconds, 28);
    lv_obj_set_x(labelSeconds, -168);
    lv_obj_set_y(labelSeconds, 204);
    lv_obj_add_flag(labelSeconds, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_align(labelSeconds, LV_ALIGN_TOP_RIGHT);
    lv_label_set_long_mode(labelSeconds, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelSeconds, "4");
    lv_obj_set_style_text_color(labelSeconds, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSeconds, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSeconds, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSeconds, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelSeconds, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelSeconds, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    dropdownFrameRate = lv_dropdown_create(panelContent);
    lv_dropdown_clear_options(dropdownFrameRate);
    for (int i = 0; i <= 1; i++)
        lv_dropdown_add_option(dropdownFrameRate, frameRateNames[i], i);
    lv_obj_set_width(dropdownFrameRate, 283);
    lv_obj_set_height(dropdownFrameRate, 40);
    lv_obj_set_x(dropdownFrameRate, 379);
    lv_obj_set_y(dropdownFrameRate, 268);
    lv_obj_add_flag(dropdownFrameRate, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownFrameRate, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownFrameRate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownFrameRate, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownFrameRate, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownFrameRate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownFrameRate, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownFrameRate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownFrameRate, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownFrameRate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownFrameRate, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(dropdownFrameRate, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownFrameRate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(dropdownFrameRate, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(dropdownFrameRate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownFrameRate, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownFrameRate, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownFrameRate, LV_TEXT_ALIGN_LEFT, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownFrameRate, lv_font24.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(dropdownFrameRate, &ui_img_shared_21x18);
    panelVideoList = lv_obj_create(panelContent);
    lv_obj_set_width(panelVideoList, 696);
    lv_obj_set_height(panelVideoList, 80);
    lv_obj_set_x(panelVideoList, 0);
    lv_obj_set_y(panelVideoList, 140);
    lv_obj_clear_flag(panelVideoList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelVideoList, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelVideoList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelVideoList, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelVideoList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageVideoList = lv_img_create(panelVideoList);
    lv_img_set_src(imageVideoList, &ui_img_camera_settings_30x24);
    lv_obj_set_width(imageVideoList, 30);
    lv_obj_set_height(imageVideoList, 24);
    lv_obj_set_align(imageVideoList, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageVideoList, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageVideoList, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageVideoList, LV_OBJ_FLAG_HIDDEN);
    labelVideoList = lv_label_create(panelVideoList);
    lv_obj_set_width(labelVideoList, LV_SIZE_CONTENT);
    lv_obj_set_height(labelVideoList, LV_SIZE_CONTENT);
    lv_obj_set_x(labelVideoList, 26);
    lv_obj_set_y(labelVideoList, 0);
    lv_obj_set_align(labelVideoList, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelVideoList, textVideoList[language]);
    lv_obj_set_style_text_color(labelVideoList, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelVideoList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelVideoList, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageVideoListArrow = lv_img_create(panelVideoList);
    lv_img_set_src(imageVideoListArrow, &ui_img_shared_14x28);
    lv_obj_set_width(imageVideoListArrow, 14);
    lv_obj_set_height(imageVideoListArrow, 28);
    lv_obj_set_x(imageVideoListArrow, -36);
    lv_obj_set_align(imageVideoListArrow, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageVideoListArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageVideoListArrow, LV_OBJ_FLAG_SCROLLABLE);
    panelAI = lv_obj_create(panelContent);
    lv_obj_set_width(panelAI, 696);
    lv_obj_set_height(panelAI, 80);
    lv_obj_set_x(panelAI, 0);
    lv_obj_set_y(panelAI, 220);
    lv_obj_clear_flag(panelAI, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelAI, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAI, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelAI, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelAI, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelAI, LV_OBJ_FLAG_HIDDEN);
    imageAI = lv_img_create(panelAI);
    lv_img_set_src(imageAI, &ui_img_camera_settings_32x32);
    lv_obj_set_width(imageAI, 32);
    lv_obj_set_height(imageAI, 32);
    lv_obj_set_align(imageAI, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageAI, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAI, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_x(imageAI, 0);
    lv_obj_add_flag(imageAI, LV_OBJ_FLAG_HIDDEN);
    labelAI = lv_label_create(panelAI);
    lv_obj_set_width(labelAI, LV_SIZE_CONTENT);
    lv_obj_set_height(labelAI, LV_SIZE_CONTENT);
    lv_obj_set_x(labelAI, 26);
    lv_obj_set_y(labelAI, 0);
    lv_obj_set_align(labelAI, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelAI, textAIFunction[language]);
    lv_obj_set_style_text_color(labelAI, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAI, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAI, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAIArrow = lv_img_create(panelAI);
    lv_img_set_src(imageAIArrow, &ui_img_shared_14x28);
    lv_obj_set_width(imageAIArrow, 14);
    lv_obj_set_height(imageAIArrow, 28);
    lv_obj_set_x(imageAIArrow, -36);
    lv_obj_set_y(imageAIArrow, 0);
    lv_obj_set_align(imageAIArrow, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageAIArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAIArrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchTimeLapse, ui_event_switchTimeLapse, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(labelSeconds, ui_event_labelSeconds, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownFrameRate, ui_event_dropdownFrameRate, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownPosition, ui_event_dropdownPosition, LV_EVENT_ALL, NULL);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(imageHome, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageAxisMove, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageFiles, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageSettings, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageService, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_camera_settings, ui_event_screen_camera_settings, LV_EVENT_SCREEN_LOADED, NULL);
    lv_obj_add_event_cb(panelVideoList, ui_event_panelVideoList, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelAI, ui_event_panelAI, LV_EVENT_ALL, NULL);
    lv_obj_add_flag(labelInterval, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelSeconds, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelFrameRate, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(dropdownFrameRate, LV_OBJ_FLAG_HIDDEN);
}

static void SetInterval(void *digits)
{
    if (digits == NULL)
        return;
    char *text = digits;
    char *point = strchr(text, '.');
    if (point != NULL)
        *point = '\0';
    CmdSetVideoInterval(atoi(text));
    CmdGetVideoInterval();
}

static void SwitchTimeLapse(lv_event_t *e)
{
    LV_UNUSED(e);
    CmdSetVideoSwitch(lv_obj_has_state(switchTimeLapse, LV_STATE_CHECKED));
    CmdGetVideoSwitch();
}

static void EnterInterval(lv_event_t *e)
{
    LV_UNUSED(e);
    char text[40] = {0};
    sprintf(text, "摄像频率可输入范围0-%d", 100);
    ShowNumberKeys(text, 100, 0, SetInterval, PrintHomeTouchTone, 80, 0, 0);
}

void CameraSettingsShowLocation(unsigned char location)
{
    for (int i = 0; i <= 1; i++) {
        if (location == positions[i] && dropdownPosition != NULL) {
            lv_dropdown_set_selected(dropdownPosition, i);
            lv_dropdown_set_text(dropdownPosition, positionNames[i]);
        }
    }
}

void CameraSettingsShowInterval(unsigned char seconds)
{
    char text[8] = {0};
    sprintf(text, "%d", seconds);
    if (labelSeconds != NULL)
        lv_label_set_text(labelSeconds, text);
}

void CameraSettingsShowSwitch(bool on)
{
    isTimeLapseOn = on;
    if (switchTimeLapse != NULL) {
        if (isTimeLapseOn) {
            lv_obj_add_state(switchTimeLapse, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(switchTimeLapse, LV_STATE_CHECKED);
        }
    }
}

void CameraSettingsShowFrameRate(unsigned char frames)
{
    for (int i = 0; i <= 1; i++) {
        if (frames == frameRates[i] && dropdownFrameRate != NULL) {
            lv_dropdown_set_selected(dropdownFrameRate, i);
            lv_dropdown_set_text(dropdownFrameRate, frameRateNames[i]);
        }
    }
}

void CameraSettingsShowLanguage(void)
{
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textCamera[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    if (labelTimeLapse != NULL)
        lv_label_set_text(labelTimeLapse, textTimeLapsePhotography[language]);
    if (labelPosition != NULL)
        lv_label_set_text(labelPosition, textCameraPosition[language]);
    if (labelInterval != NULL && labelFrameRate != NULL && dropdownPosition != NULL) {
        positionNames[0] = textStartPositionOfEachLayer[language];
        positionNames[1] = textWhenExtruderMovesAway[language];
        char selected = lv_dropdown_get_selected(dropdownPosition);
        lv_dropdown_clear_options(dropdownPosition);
        for (int i = 0; i <= 1; i++)
            lv_dropdown_add_option(dropdownPosition, positionNames[i], i);
        lv_dropdown_set_selected(dropdownPosition, selected);
    }
    if (labelVideoList != NULL)
        lv_label_set_text(labelVideoList, textVideoList[language]);
    if (labelAI != NULL)
        lv_label_set_text(labelAI, textAIFunction[language]);
}

static void ui_event_panelVideoList(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_CAMERA_LIST);
        CmdListVideos();
    }
}

static void ui_event_panelAI(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_DETECTION_AI);
}
