/* The page for the sound of a touch; nothing opens it.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Touchtone.c (0xfb290-0xfd5a8), 1:1 reference. GPLv3. */
#include "ui_Screen_Touchtone.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"

lv_obj_t *ui_Screen_Touchtone;
static unsigned char isListStyled; /* the open list has its colours */
static lv_style_t styleSelected;
static lv_style_t styleList;
static lv_style_t styleScrollbar;
lv_obj_t *touchtoneSwitchSound;
lv_obj_t *touchtoneImageSettings;
lv_obj_t *panelBottom;
lv_obj_t *touchtonePanelBody;
lv_obj_t *touchtoneImageFiles;
lv_obj_t *dropdownTone;
lv_obj_t *labelTone;
lv_obj_t *touchtoneButtonBack;
lv_obj_t *touchtonePanelNavigation;
lv_obj_t *touchtoneImageAxisMove;
lv_obj_t *labelVolume;
lv_obj_t *touchtoneImageHome;
lv_obj_t *touchtoneLabelSound;
lv_obj_t *sliderVolume;
lv_obj_t *touchtonePanelContent;
lv_obj_t *imageLoud;
lv_obj_t *imageQuiet;
lv_obj_t *touchtoneLabelBack;
lv_obj_t *touchtoneImageService;

static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_switchSound(lv_event_t *e);
static void ui_event_sliderVolume(lv_event_t *e);
static void ui_event_dropdownTone(lv_event_t *e);

void TouchtoneCreate(void)
{
    ui_Screen_Touchtone = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_Touchtone, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    touchtonePanelNavigation = lv_obj_create(ui_Screen_Touchtone);
    lv_obj_set_width(touchtonePanelNavigation, 80);
    lv_obj_set_height(touchtonePanelNavigation, 480);
    lv_obj_clear_flag(touchtonePanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtonePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(touchtonePanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(touchtonePanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(touchtonePanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(touchtonePanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touchtonePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(touchtonePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(touchtonePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(touchtonePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(touchtonePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneImageHome = lv_img_create(touchtonePanelNavigation);
    lv_img_set_src(touchtoneImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(touchtoneImageHome, 80);
    lv_obj_set_height(touchtoneImageHome, 96);
    lv_obj_add_flag(touchtoneImageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(touchtoneImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtoneImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneImageAxisMove = lv_img_create(touchtonePanelNavigation);
    lv_img_set_src(touchtoneImageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(touchtoneImageAxisMove, 80);
    lv_obj_set_height(touchtoneImageAxisMove, 96);
    lv_obj_set_x(touchtoneImageAxisMove, 0);
    lv_obj_set_y(touchtoneImageAxisMove, 96);
    lv_obj_add_flag(touchtoneImageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(touchtoneImageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtoneImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touchtoneImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneImageFiles = lv_img_create(touchtonePanelNavigation);
    lv_img_set_src(touchtoneImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(touchtoneImageFiles, 80);
    lv_obj_set_height(touchtoneImageFiles, 96);
    lv_obj_set_x(touchtoneImageFiles, 0);
    lv_obj_set_y(touchtoneImageFiles, 192);
    lv_obj_add_flag(touchtoneImageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(touchtoneImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtoneImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touchtoneImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneImageSettings = lv_img_create(touchtonePanelNavigation);
    lv_img_set_src(touchtoneImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(touchtoneImageSettings, 80);
    lv_obj_set_height(touchtoneImageSettings, 96);
    lv_obj_set_x(touchtoneImageSettings, 0);
    lv_obj_set_y(touchtoneImageSettings, 288);
    lv_obj_add_flag(touchtoneImageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(touchtoneImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtoneImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touchtoneImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneImageService = lv_img_create(touchtonePanelNavigation);
    lv_img_set_src(touchtoneImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(touchtoneImageService, 80);
    lv_obj_set_height(touchtoneImageService, 96);
    lv_obj_set_x(touchtoneImageService, 0);
    lv_obj_set_y(touchtoneImageService, 384);
    lv_obj_add_flag(touchtoneImageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(touchtoneImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtoneImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touchtoneImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtonePanelBody = lv_obj_create(ui_Screen_Touchtone);
    lv_obj_set_width(touchtonePanelBody, 720);
    lv_obj_set_height(touchtonePanelBody, 480);
    lv_obj_set_x(touchtonePanelBody, 80);
    lv_obj_set_y(touchtonePanelBody, 0);
    lv_obj_clear_flag(touchtonePanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtonePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(touchtonePanelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(touchtonePanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(touchtonePanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(touchtonePanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touchtonePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(touchtonePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(touchtonePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(touchtonePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(touchtonePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtonePanelContent = lv_obj_create(touchtonePanelBody);
    lv_obj_set_width(touchtonePanelContent, 696);
    lv_obj_set_height(touchtonePanelContent, 456);
    lv_obj_set_x(touchtonePanelContent, -1);
    lv_obj_set_y(touchtonePanelContent, -1);
    lv_obj_set_align(touchtonePanelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(touchtonePanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtonePanelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(touchtonePanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(touchtonePanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(touchtonePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(touchtonePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(touchtonePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(touchtonePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(touchtonePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBottom = lv_obj_create(touchtonePanelContent);
    lv_obj_set_width(panelBottom, 665);
    lv_obj_set_height(panelBottom, 75);
    lv_obj_set_x(panelBottom, 12);
    lv_obj_set_y(panelBottom, 363);
    lv_obj_clear_flag(panelBottom, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBottom, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBottom, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBottom, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBottom, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBottom, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBottom, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBottom, LV_BORDER_SIDE_TOP, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBottom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBottom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBottom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBottom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneButtonBack = lv_btn_create(panelBottom);
    lv_obj_set_width(touchtoneButtonBack, 116);
    lv_obj_set_height(touchtoneButtonBack, 60);
    lv_obj_set_x(touchtoneButtonBack, 0);
    lv_obj_set_y(touchtoneButtonBack, 10);
    lv_obj_set_align(touchtoneButtonBack, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(touchtoneButtonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(touchtoneButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(touchtoneButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(touchtoneButtonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(touchtoneButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(touchtoneButtonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(touchtoneButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(touchtoneButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(touchtoneButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(touchtoneButtonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(touchtoneButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(touchtoneButtonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(touchtoneButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(touchtoneButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(touchtoneButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(touchtoneButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneLabelBack = lv_label_create(touchtoneButtonBack);
    lv_obj_set_width(touchtoneLabelBack, lv_pct(100));
    lv_obj_set_height(touchtoneLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(touchtoneLabelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(touchtoneLabelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(touchtoneLabelBack, textBack[language]);
    lv_obj_set_style_text_align(touchtoneLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(touchtoneLabelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneLabelSound = lv_label_create(touchtonePanelContent);
    lv_obj_set_width(touchtoneLabelSound, 300);
    lv_obj_set_height(touchtoneLabelSound, 28);
    lv_obj_set_x(touchtoneLabelSound, 30);
    lv_obj_set_y(touchtoneLabelSound, 35);
    lv_label_set_long_mode(touchtoneLabelSound, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(touchtoneLabelSound, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(touchtoneLabelSound, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(touchtoneLabelSound, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    touchtoneSwitchSound = lv_switch_create(touchtonePanelContent);
    lv_obj_set_width(touchtoneSwitchSound, 74);
    lv_obj_set_height(touchtoneSwitchSound, 36);
    lv_obj_set_x(touchtoneSwitchSound, 602);
    lv_obj_set_y(touchtoneSwitchSound, 35);
    lv_obj_set_style_bg_color(touchtoneSwitchSound, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(touchtoneSwitchSound, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    labelVolume = lv_label_create(touchtonePanelContent);
    lv_obj_set_width(labelVolume, 300);
    lv_obj_set_height(labelVolume, 28);
    lv_obj_set_x(labelVolume, 30);
    lv_obj_set_y(labelVolume, 105);
    lv_label_set_long_mode(labelVolume, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(labelVolume, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelVolume, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelVolume, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    char options[100] = {0};
    labelTone = lv_label_create(touchtonePanelContent);
    lv_obj_set_width(labelTone, 300);
    lv_obj_set_height(labelTone, 28);
    lv_obj_set_x(labelTone, 30);
    lv_obj_set_y(labelTone, 181);
    lv_label_set_long_mode(labelTone, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_text_color(labelTone, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTone, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    memset(options, 0, sizeof(options));
    dropdownTone = lv_dropdown_create(touchtonePanelContent);
    lv_dropdown_set_options(dropdownTone, options);
    lv_obj_set_width(dropdownTone, 300);
    lv_obj_set_height(dropdownTone, 50);
    lv_obj_set_x(dropdownTone, 376);
    lv_obj_set_y(dropdownTone, 171);
    lv_obj_add_flag(dropdownTone, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownTone, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownTone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownTone, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownTone, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownTone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownTone, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownTone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownTone, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownTone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownTone, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(dropdownTone, 17, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownTone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(dropdownTone, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(dropdownTone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownTone, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownTone, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownTone, LV_TEXT_ALIGN_LEFT, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownTone, lv_font24.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    sliderVolume = lv_slider_create(touchtonePanelContent);
    lv_slider_set_range(sliderVolume, 0, 10);
    lv_slider_set_value(sliderVolume, 10, LV_ANIM_OFF);
    lv_obj_set_width(sliderVolume, 207);
    lv_obj_set_height(sliderVolume, 8);
    lv_obj_set_x(sliderVolume, 419);
    lv_obj_set_y(sliderVolume, 118);
    lv_obj_set_style_radius(sliderVolume, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderVolume, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderVolume, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderVolume, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderVolume, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderVolume, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderVolume, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderVolume, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderVolume, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    imageQuiet = lv_img_create(touchtonePanelContent);
    lv_img_set_src(imageQuiet, &ui_img_Touchtone_38x38_2);
    lv_obj_set_width(imageQuiet, 38);
    lv_obj_set_height(imageQuiet, 38);
    lv_obj_set_x(imageQuiet, 381);
    lv_obj_set_y(imageQuiet, 103);
    lv_obj_add_flag(imageQuiet, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageQuiet, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageQuiet, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageLoud = lv_img_create(touchtonePanelContent);
    lv_img_set_src(imageLoud, &ui_img_Touchtone_38x38_1);
    lv_obj_set_width(imageLoud, 38);
    lv_obj_set_height(imageLoud, 38);
    lv_obj_set_x(imageLoud, 638);
    lv_obj_set_y(imageLoud, 103);
    lv_obj_add_flag(imageLoud, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLoud, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageLoud, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(touchtoneButtonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(touchtoneSwitchSound, ui_event_switchSound, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(sliderVolume, ui_event_sliderVolume, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownTone, ui_event_dropdownTone, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_SETTINGS);
}

static void ui_event_switchSound(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (lv_obj_has_state(touchtoneSwitchSound, LV_STATE_CHECKED)) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Touchtone.c:326", "open the sound");
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "a1");
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Touchtone.c:331", "close the sound");
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "a0");
        }
    }
}

static void ui_event_sliderVolume(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        PlayTouchTone(1);
    if (code == LV_EVENT_VALUE_CHANGED) {
        int volume = 0;
        volume = lv_slider_get_value(sliderVolume);
        char text[5] = {0};
        snprintf(text, sizeof(text), "h%d", volume);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, strlen(text), text);
    }
}

static void ui_event_dropdownTone(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        unsigned short selected = lv_dropdown_get_selected(dropdownTone);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Touchtone.c:361", "keytone_setting_ddlist_1 value is %d\n", selected);
        switch (selected) {
        case 0:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "i1");
            break;
        case 1:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "i2");
            break;
        case 2:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "i3");
            break;
        case 3:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "i4");
            break;
        default:
            break;
        }
    }
    if (code == LV_EVENT_READY) {
        if (isListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        isListStyled++;
        if (styleSelected.prop_cnt > 1) {
            lv_style_reset(&styleSelected);
        } else {
            lv_style_init(&styleSelected);
        }
        lv_style_set_radius(&styleSelected, 0);
        lv_style_set_bg_color(&styleSelected, lv_color_make(23, 204, 95));
        lv_style_set_bg_grad_color(&styleSelected, lv_color_make(23, 204, 95));
        lv_style_set_bg_grad_dir(&styleSelected, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleSelected, 255);
        lv_style_set_border_color(&styleSelected, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleSelected, 0);
        lv_style_set_text_color(&styleSelected, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleSelected, lv_font24.font);
        lv_obj_add_style(list, &styleSelected, LV_PART_SELECTED | LV_STATE_DEFAULT);
        if (styleList.prop_cnt > 1) {
            lv_style_reset(&styleList);
        } else {
            lv_style_init(&styleList);
        }
        lv_style_set_radius(&styleList, 0);
        lv_style_set_bg_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&styleList, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleList, 255);
        lv_style_set_border_color(&styleList, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleList, 0);
        lv_style_set_text_color(&styleList, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleList, lv_font24.font);
        lv_obj_add_style(list, &styleList, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (styleScrollbar.prop_cnt > 1) {
            lv_style_reset(&styleScrollbar);
        } else {
            lv_style_init(&styleScrollbar);
        }
        lv_style_set_radius(&styleScrollbar, 3);
        lv_style_set_bg_color(&styleScrollbar, lv_color_make(0, 255, 0));
        lv_style_set_bg_grad_color(&styleScrollbar, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&styleScrollbar, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleScrollbar, 255);
        lv_obj_add_style(list, &styleScrollbar, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

void TouchtoneShowLanguage(void)
{
    unsigned char language = GetLanguage();
    char unused[100] __attribute__((unused)) = {0};
    if (touchtoneLabelBack != NULL)
        lv_label_set_text(touchtoneLabelBack, textBack[language]);
}
