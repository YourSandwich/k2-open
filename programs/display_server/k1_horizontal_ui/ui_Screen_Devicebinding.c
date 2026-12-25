/* Bind the printer to a cloud account, by a QR code.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Devicebinding.c (0x7128c-0x74b48), 1:1 reference. GPLv3. */
#include "ui_Screen_Devicebinding.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_Screen_Devicebinding;
static lv_timer_t *timerRefresh;
static unsigned char isListStyled;
lv_obj_t *devicebindingImageAxisMove;
lv_obj_t *devicebindingPanelContent;
lv_obj_t *devicebindingLabelRegion;
lv_obj_t *devicebindingImageHome;
lv_obj_t *devicebindingPanelBody;
lv_obj_t *labelScan;
lv_obj_t *devicebindingImageSettings;
lv_obj_t *devicebindingDropdownRegion;
lv_obj_t *devicebindingPanelNavigation;
lv_obj_t *devicebindingButtonLogout;
lv_obj_t *devicebindingPanelTitle;
lv_obj_t *devicebindingImageFiles;
lv_obj_t *devicebindingImageUser;
lv_obj_t *labelNoCode;
lv_obj_t *devicebindingButtonBack;
lv_obj_t *devicebindingQrcode;
lv_obj_t *labelUserTitle;
lv_obj_t *devicebindingImageService;
lv_obj_t *devicebindingLabelBack;
lv_obj_t *panelUserImage;
lv_obj_t *panelNoCode;
lv_obj_t *devicebindingPanelUser;
lv_obj_t *devicebindingLabelTitle;
lv_obj_t *devicebindingLabelUserId;
void *devicebindingUnused1;
lv_obj_t *devicebindingLabelLogout;
lv_obj_t *devicebindingLabelUserName;

static void ui_event_imageHome(lv_event_t *e);
static void ui_event_imageAxisMove(lv_event_t *e);
static void ui_event_imageFiles(lv_event_t *e);
static void ui_event_imageSettings(lv_event_t *e);
static void ui_event_imageService(lv_event_t *e);
static void ui_event_dropdownRegion(lv_event_t *e);
static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_buttonLogout(lv_event_t *e);
static void ui_event_Screen_Devicebinding(lv_event_t *e);
static lv_timer_t *StartRefresh(void);
static void StopRefresh(lv_timer_t *timer);

void ui_Screen_Devicebinding_screen_init(void)
{
    ui_Screen_Devicebinding = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_Devicebinding, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    devicebindingPanelNavigation = lv_obj_create(ui_Screen_Devicebinding);
    lv_obj_set_width(devicebindingPanelNavigation, 80);
    lv_obj_set_height(devicebindingPanelNavigation, 480);
    lv_obj_clear_flag(devicebindingPanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingPanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(devicebindingPanelNavigation, lv_color_hex(0x000000),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(devicebindingPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(devicebindingPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(devicebindingPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(devicebindingPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(devicebindingPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingImageHome = lv_img_create(devicebindingPanelNavigation);
    lv_img_set_src(devicebindingImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(devicebindingImageHome, 80);
    lv_obj_set_height(devicebindingImageHome, 96);
    lv_obj_add_flag(devicebindingImageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(devicebindingImageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(devicebindingImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingImageAxisMove = lv_img_create(devicebindingPanelNavigation);
    lv_img_set_src(devicebindingImageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(devicebindingImageAxisMove, 80);
    lv_obj_set_height(devicebindingImageAxisMove, 96);
    lv_obj_set_x(devicebindingImageAxisMove, 0);
    lv_obj_set_y(devicebindingImageAxisMove, 96);
    lv_obj_add_flag(devicebindingImageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(devicebindingImageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(devicebindingImageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingImageFiles = lv_img_create(devicebindingPanelNavigation);
    lv_img_set_src(devicebindingImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(devicebindingImageFiles, 80);
    lv_obj_set_height(devicebindingImageFiles, 96);
    lv_obj_set_x(devicebindingImageFiles, 0);
    lv_obj_set_y(devicebindingImageFiles, 192);
    lv_obj_add_flag(devicebindingImageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(devicebindingImageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(devicebindingImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingImageSettings = lv_img_create(devicebindingPanelNavigation);
    lv_img_set_src(devicebindingImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(devicebindingImageSettings, 80);
    lv_obj_set_height(devicebindingImageSettings, 96);
    lv_obj_set_x(devicebindingImageSettings, 0);
    lv_obj_set_y(devicebindingImageSettings, 288);
    lv_obj_add_flag(devicebindingImageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(devicebindingImageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(devicebindingImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingImageService = lv_img_create(devicebindingPanelNavigation);
    lv_img_set_src(devicebindingImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(devicebindingImageService, 80);
    lv_obj_set_height(devicebindingImageService, 96);
    lv_obj_set_x(devicebindingImageService, 0);
    lv_obj_set_y(devicebindingImageService, 384);
    lv_obj_add_flag(devicebindingImageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(devicebindingImageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(devicebindingImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingPanelBody = lv_obj_create(ui_Screen_Devicebinding);
    lv_obj_set_width(devicebindingPanelBody, 720);
    lv_obj_set_height(devicebindingPanelBody, 480);
    lv_obj_set_x(devicebindingPanelBody, 80);
    lv_obj_set_y(devicebindingPanelBody, 0);
    lv_obj_clear_flag(devicebindingPanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingPanelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(devicebindingPanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(devicebindingPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(devicebindingPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(devicebindingPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(devicebindingPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(devicebindingPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingPanelContent = lv_obj_create(devicebindingPanelBody);
    lv_obj_set_width(devicebindingPanelContent, 696);
    lv_obj_set_height(devicebindingPanelContent, 456);
    lv_obj_set_align(devicebindingPanelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(devicebindingPanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingPanelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingPanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(devicebindingPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(devicebindingPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(devicebindingPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(devicebindingPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingPanelTitle = lv_obj_create(devicebindingPanelContent);
    lv_obj_set_width(devicebindingPanelTitle, 665);
    lv_obj_set_height(devicebindingPanelTitle, 65);
    lv_obj_set_x(devicebindingPanelTitle, 10);
    lv_obj_set_y(devicebindingPanelTitle, 0);
    lv_obj_clear_flag(devicebindingPanelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingPanelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingPanelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingPanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(devicebindingPanelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(devicebindingPanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingPanelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(devicebindingPanelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(devicebindingPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(devicebindingPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(devicebindingPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(devicebindingPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingLabelTitle = lv_label_create(devicebindingPanelTitle);
    lv_obj_set_width(devicebindingLabelTitle, 600);
    lv_obj_set_height(devicebindingLabelTitle, 28);
    lv_obj_set_x(devicebindingLabelTitle, 15);
    lv_obj_set_y(devicebindingLabelTitle, 0);
    lv_obj_set_align(devicebindingLabelTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(devicebindingLabelTitle, textCrealityCloudLogin[language]);
    lv_obj_set_style_text_color(devicebindingLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(devicebindingLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingLabelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingButtonBack = lv_btn_create(devicebindingPanelContent);
    lv_obj_set_width(devicebindingButtonBack, 116);
    lv_obj_set_height(devicebindingButtonBack, 60);
    lv_obj_set_x(devicebindingButtonBack, 560);
    lv_obj_set_y(devicebindingButtonBack, 381);
    lv_obj_add_flag(devicebindingButtonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(devicebindingButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingButtonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(devicebindingButtonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(devicebindingButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(devicebindingButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(devicebindingButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(devicebindingButtonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(devicebindingButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingButtonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(devicebindingButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(devicebindingButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(devicebindingButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(devicebindingButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingLabelBack = lv_label_create(devicebindingButtonBack);
    lv_obj_set_width(devicebindingLabelBack, lv_pct(100));
    lv_obj_set_height(devicebindingLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(devicebindingLabelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(devicebindingLabelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(devicebindingLabelBack, textBack[language]);
    lv_obj_set_style_text_align(devicebindingLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingLabelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelScan = lv_label_create(devicebindingPanelContent);
    lv_obj_set_width(labelScan, 600);
    lv_obj_set_height(labelScan, LV_SIZE_CONTENT);
    lv_obj_set_x(labelScan, 25);
    lv_obj_set_y(labelScan, 87);
    lv_label_set_long_mode(labelScan, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelScan, textUseTheCrealityCloudAppTo_3[language]);
    lv_obj_set_style_text_color(labelScan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelScan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelScan, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingLabelRegion = lv_label_create(devicebindingPanelContent);
    lv_label_set_text(devicebindingLabelRegion, "区域");
    lv_obj_set_width(devicebindingLabelRegion, LV_SIZE_CONTENT);
    lv_obj_set_height(devicebindingLabelRegion, 28);
    lv_obj_align_to(devicebindingLabelRegion, labelScan, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 22);
    lv_obj_set_style_text_font(devicebindingLabelRegion, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(devicebindingLabelRegion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(devicebindingLabelRegion, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[150] = {0};
    sprintf(text, "%s\n%s", "中国大陆", "国际");
    if (GetConfig().serverOpt == 2) {
        sprintf(text, "%s", GetConfig().serverLocal == 1 ? "中国大陆" : "国际");
    } else {
        sprintf(text, "%s\n%s", "中国大陆", "国际");
    }
    devicebindingDropdownRegion = lv_dropdown_create(devicebindingPanelContent);
    lv_dropdown_set_options(devicebindingDropdownRegion, text);
    lv_obj_set_width(devicebindingDropdownRegion, 363);
    lv_obj_set_height(devicebindingDropdownRegion, 52);
    lv_obj_align_to(devicebindingDropdownRegion, devicebindingLabelRegion, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_add_flag(devicebindingDropdownRegion, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(devicebindingDropdownRegion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(devicebindingDropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(devicebindingDropdownRegion, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingDropdownRegion, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(devicebindingDropdownRegion, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingDropdownRegion, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingDropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(devicebindingDropdownRegion, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(devicebindingDropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingDropdownRegion, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(devicebindingDropdownRegion, lv_color_hex(0xFFFFFF),
                                LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(devicebindingDropdownRegion, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingDropdownRegion, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(devicebindingDropdownRegion, &ui_img_shared_21x18);
    devicebindingQrcode = lv_qrcode_create(devicebindingPanelContent, 160, lv_color_hex(0xFFFFFF),
                                           lv_color_hex(0x2D2E31));
    lv_obj_set_width(devicebindingQrcode, 160);
    lv_obj_set_height(devicebindingQrcode, 160);
    lv_obj_align(devicebindingQrcode, LV_ALIGN_TOP_MID, 0, 217);
    lv_obj_add_flag(devicebindingQrcode, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(devicebindingQrcode, LV_OBJ_FLAG_SCROLLABLE);
    panelNoCode = lv_obj_create(devicebindingPanelContent);
    lv_obj_set_width(panelNoCode, 600);
    lv_obj_set_height(panelNoCode, 100);
    lv_obj_align(panelNoCode, LV_ALIGN_TOP_MID, 0, 217);
    lv_obj_clear_flag(panelNoCode, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNoCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNoCode, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNoCode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNoCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNoCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNoCode = lv_label_create(panelNoCode);
    lv_obj_set_width(labelNoCode, 600);
    lv_obj_set_height(labelNoCode, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelNoCode, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelNoCode, textIoTInitializationFailedPleaseCheckServer[language]);
    lv_obj_set_style_text_color(labelNoCode, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNoCode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNoCode, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNoCode, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingPanelUser = lv_obj_create(devicebindingPanelContent);
    lv_obj_set_width(devicebindingPanelUser, 696);
    lv_obj_set_height(devicebindingPanelUser, 300);
    lv_obj_align(devicebindingPanelUser, LV_ALIGN_TOP_MID, 0, 80);
    lv_obj_clear_flag(devicebindingPanelUser, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingPanelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingPanelUser, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingPanelUser, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingPanelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(devicebindingPanelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelUserImage = lv_obj_create(devicebindingPanelUser);
    lv_obj_set_width(panelUserImage, 78);
    lv_obj_set_height(panelUserImage, 78);
    lv_obj_align(panelUserImage, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_clear_flag(panelUserImage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelUserImage, 39, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUserImage, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUserImage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUserImage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelUserImage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingImageUser = lv_img_create(panelUserImage);
    lv_obj_set_width(devicebindingImageUser, LV_SIZE_CONTENT);
    lv_obj_set_height(devicebindingImageUser, LV_SIZE_CONTENT);
    lv_obj_align(devicebindingImageUser, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(devicebindingImageUser, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(devicebindingImageUser, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingImageUser, 39, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_clip_corner(devicebindingImageUser, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUserTitle = lv_label_create(devicebindingPanelUser);
    lv_obj_set_width(labelUserTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelUserTitle, 30);
    lv_obj_align_to(labelUserTitle, panelUserImage, LV_ALIGN_OUT_RIGHT_TOP, 10, 0);
    lv_label_set_text_fmt(labelUserTitle, "%s:", textUserName[language]);
    lv_obj_set_style_text_color(labelUserTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUserTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUserTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_update_layout(labelUserTitle);
    lv_coord_t width = lv_obj_get_width(labelUserTitle);
    devicebindingLabelUserName = lv_label_create(devicebindingPanelUser);
    lv_obj_set_width(devicebindingLabelUserName, 388 - width + 2);
    lv_obj_set_height(devicebindingLabelUserName, 30);
    lv_obj_align_to(devicebindingLabelUserName, labelUserTitle, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_label_set_long_mode(devicebindingLabelUserName, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text_fmt(devicebindingLabelUserName, "%s", "");
    lv_obj_set_style_text_color(devicebindingLabelUserName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(devicebindingLabelUserName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingLabelUserName, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_anim_speed(devicebindingLabelUserName, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingLabelUserId = lv_label_create(devicebindingPanelUser);
    lv_obj_set_width(devicebindingLabelUserId, 400);
    lv_obj_set_height(devicebindingLabelUserId, 30);
    lv_obj_align_to(devicebindingLabelUserId, labelUserTitle, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
    lv_label_set_long_mode(devicebindingLabelUserId, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(devicebindingLabelUserId, "ID:");
    lv_obj_set_style_text_color(devicebindingLabelUserId, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(devicebindingLabelUserId, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingLabelUserId, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingButtonLogout = lv_btn_create(devicebindingPanelUser);
    lv_obj_set_width(devicebindingButtonLogout, 106);
    lv_obj_set_height(devicebindingButtonLogout, 52);
    lv_obj_align(devicebindingButtonLogout, LV_ALIGN_TOP_RIGHT, -25, 21);
    lv_obj_add_flag(devicebindingButtonLogout, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(devicebindingButtonLogout, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(devicebindingButtonLogout, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(devicebindingButtonLogout, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(devicebindingButtonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(devicebindingButtonLogout, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(devicebindingButtonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(devicebindingButtonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(devicebindingButtonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(devicebindingButtonLogout, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(devicebindingButtonLogout, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(devicebindingButtonLogout, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(devicebindingButtonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingButtonLogout, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(devicebindingButtonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    devicebindingLabelLogout = lv_label_create(devicebindingButtonLogout);
    lv_obj_set_width(devicebindingLabelLogout, lv_pct(100));
    lv_obj_set_height(devicebindingLabelLogout, LV_SIZE_CONTENT);
    lv_obj_set_align(devicebindingLabelLogout, LV_ALIGN_CENTER);
    lv_label_set_long_mode(devicebindingLabelLogout, LV_LABEL_LONG_WRAP);
    lv_label_set_text(devicebindingLabelLogout, textLogout[language]);
    lv_obj_set_style_text_align(devicebindingLabelLogout, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(devicebindingLabelLogout, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(devicebindingLabelLogout, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(devicebindingLabelLogout, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(devicebindingButtonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(devicebindingButtonLogout, ui_event_buttonLogout, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(devicebindingImageHome, ui_event_imageHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(devicebindingImageAxisMove, ui_event_imageAxisMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(devicebindingImageFiles, ui_event_imageFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(devicebindingImageSettings, ui_event_imageSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(devicebindingImageService, ui_event_imageService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(devicebindingDropdownRegion, ui_event_dropdownRegion, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_Devicebinding, ui_event_Screen_Devicebinding, LV_EVENT_ALL, NULL);
}

static void ui_event_imageHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_PRINT_HOME);
    }
}

static void ui_event_imageAxisMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_AXIS_MOVE);
}

static void ui_event_imageFiles(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_FILE_MANAGE);
    }
}

static void ui_event_imageSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_SETTINGS);
    }
}

static void ui_event_imageService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_CUSTOMER_SERVICE);
    }
}

static void ui_event_dropdownRegion(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        int selected = lv_dropdown_get_selected(target);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:453", "Change the Serveroptions:%d", selected);
        char text[10] = {0};
        snprintf(text, sizeof(text), "p%d", selected + 1);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, text);
    } else if (code == LV_EVENT_READY) {
        if (isListStyled > 2)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        isListStyled++;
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
        lv_obj_set_style_bg_color(list, lv_color_hex(0x17CC5F), LV_PART_SELECTED | LV_STATE_CHECKED);
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_SETTINGS);
}

static void Logout(void)
{
    PlayTouchTone(1);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:500", "log out cxyclound");
    SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 3, "61");
    CloseSelftestMsgbox();
    ChangePage(PAGE_SETTINGS);
}

static void CloseLogoutQuestion(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void ui_event_buttonLogout(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:517", "user sure log out");
        MsgboxAction actions[2] = {CloseLogoutQuestion, Logout};
        ShowSelftestMsgbox(textAreYouSure[GetLanguage()], textIfYouLogOutYouWill[GetLanguage()],
                           textCancel_1[GetLanguage()], textLogout[GetLanguage()], actions);
    }
}

static void ui_event_privacy(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *button = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == button) {
            ChangePage(PAGE_SETTINGS);
        } else {
            if (timerRefresh != NULL)
                timerRefresh = NULL;
            timerRefresh = StartRefresh();
            lv_obj_add_flag(devicebindingPanelUser, LV_OBJ_FLAG_HIDDEN);
            GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "6");
        }
    }
}

static void ui_event_Screen_Devicebinding(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:551", "load the devicebingding page");
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowPrivacyMsgbox(textYourConsentToThePrivacyPolicy[language], textReconsider[language],
                              textAgree[language], ui_event_privacy, ui_event_privacy);
            lv_obj_add_flag(devicebindingPanelUser, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(devicebindingQrcode, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (timerRefresh != NULL)
                timerRefresh = NULL;
            timerRefresh = StartRefresh();
            lv_obj_add_flag(devicebindingQrcode, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(devicebindingPanelUser, LV_OBJ_FLAG_HIDDEN);
            GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "6");
            GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "p");
        }
        return;
    }
    if (code == LV_EVENT_SCREEN_UNLOADED && timerRefresh != NULL)
        StopRefresh(timerRefresh);
}

void DevicebindingShowLanguage(void)
{
    if (ui_Screen_Devicebinding == NULL)
        return;
    unsigned char language = GetLanguage();
    if (devicebindingLabelTitle != NULL)
        lv_label_set_text(devicebindingLabelTitle, textCrealityCloudLogin[language]);
    if (devicebindingLabelBack != NULL)
        lv_label_set_text(devicebindingLabelBack, textBack[language]);
    if (labelScan != NULL)
        lv_label_set_text(labelScan, textUseTheCrealityCloudAppTo_3[language]);
    if (devicebindingLabelLogout != NULL) {
        lv_label_set_text(devicebindingLabelLogout, textLogout[language]);
        if (strlen(textLogout[language]) > 7) {
            lv_obj_set_width(devicebindingButtonLogout, 156);
        } else {
            lv_obj_set_width(devicebindingButtonLogout, 106);
        }
    }
    if (devicebindingLabelRegion != NULL)
        lv_label_set_text(devicebindingLabelRegion, textRegion[language]);
    if (devicebindingDropdownRegion != NULL) {
        char text[256] = {0};
        memset(text, 0, sizeof(text));
        sprintf(text, "%s\n%s", textChinasMainland[language], textInternational[language]);
        char selected = lv_dropdown_get_selected(devicebindingDropdownRegion);
        lv_dropdown_clear_options(devicebindingDropdownRegion);
        lv_dropdown_set_options(devicebindingDropdownRegion, text);
        lv_dropdown_set_selected(devicebindingDropdownRegion, selected);
    }
    if (labelNoCode != NULL)
        lv_label_set_text(labelNoCode, textIoTInitializationFailedPleaseCheckServer[language]);
    if (devicebindingLabelRegion != NULL && labelScan != NULL)
        lv_obj_align_to(devicebindingLabelRegion, labelScan, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 22);
    if (devicebindingLabelRegion != NULL && devicebindingDropdownRegion != NULL)
        lv_obj_align_to(devicebindingDropdownRegion, devicebindingLabelRegion, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    if (labelUserTitle != NULL) {
        lv_label_set_text_fmt(labelUserTitle, "%s:", textUserName[language]);
        lv_obj_update_layout(labelUserTitle);
        lv_coord_t width = lv_obj_get_width(labelUserTitle);
        lv_obj_set_width(devicebindingLabelUserName, 388 - width + 2);
        lv_obj_align_to(devicebindingLabelUserName, labelUserTitle, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
}

void FitUserImage(int unused)
{
    LV_UNUSED(unused);
    lv_coord_t width = lv_obj_get_width(devicebindingImageUser);
    lv_coord_t height = lv_obj_get_height(devicebindingImageUser);
    int scale = 19968 / width;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:644", "UserImg width: %d,height:%d, scale:%d", width,
             height, scale);
    lv_img_set_zoom(devicebindingImageUser, scale);
}

void DevicebindingShowUser(bool there, CloudUser user)
{
    if (ui_Screen_Devicebinding == NULL)
        return;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:651", "Load cloud user information,reslut: %d", there);
    if (!there)
        return;
    lv_obj_clear_flag(devicebindingPanelUser, LV_OBJ_FLAG_HIDDEN);
    if (devicebindingLabelUserName != NULL)
        lv_label_set_text(devicebindingLabelUserName, user.name);
    if (devicebindingLabelUserId != NULL)
        lv_label_set_text_fmt(devicebindingLabelUserId, "ID:%s", user.id);
    if (devicebindingImageUser != NULL) {
        char text[258] = {0};
        snprintf(text, sizeof(text), "%s:%s", "S", user.picture);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:668", "UserImg file path: %s", text);
        lv_obj_clear_flag(devicebindingImageUser, LV_OBJ_FLAG_HIDDEN);
        lv_img_set_src(devicebindingImageUser, text);
        lv_obj_update_layout(devicebindingImageUser);
        lv_coord_t width = lv_obj_get_width(devicebindingImageUser);
        lv_coord_t height = lv_obj_get_height(devicebindingImageUser);
        if (width > 0 && height > 0) {
            int scale = 19968 / width;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:677", "UserImg width: %d,height:%d, scale:%d",
                     width, height, scale);
            lv_img_set_zoom(devicebindingImageUser, scale);
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:683", "UserImg width: %d,height:%d", width, height);
            lv_obj_add_flag(devicebindingImageUser, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void DevicebindingShowServerOption(int option)
{
    if (ui_Screen_Devicebinding == NULL)
        return;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:692", "Change Server Option:%d", option);
    if (devicebindingDropdownRegion != NULL)
        lv_dropdown_set_selected(devicebindingDropdownRegion, option - 1);
}

static void RefreshQrcode(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:699", "refresh the Mqttstate");
    DevicebindingShowQrcode();
}

static lv_timer_t *StartRefresh(void)
{
    lv_timer_t *timer = lv_timer_create(RefreshQrcode, 1000, NULL);
    lv_timer_set_repeat_count(timer, -1);
    return timer;
}

static void StopRefresh(lv_timer_t *timer)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:731", "delete the refreshstate timer");
    if (timer == NULL)
        return;
    lv_timer_del(timer);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:735", "delete the refreshtate timer success");
}

void DevicebindingShowQrcode(void)
{
    if (ui_Screen_Devicebinding == NULL)
        return;
    if (systemState.mqttState != 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:743", "device binding qrcode exist,%s %s",
                 GetConfig().dn, GetConfig().deviceMac);
        char text[64] = {0};
        snprintf(text, sizeof(text), "%s %s", GetConfig().dn, GetConfig().deviceMac);
        lv_qrcode_update(devicebindingQrcode, text, strlen(text));
        lv_obj_clear_flag(labelScan, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(devicebindingQrcode, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelNoCode, LV_OBJ_FLAG_HIDDEN);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Devicebinding.c:754", "device binding qrcode not exist");
        lv_obj_add_flag(labelScan, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(devicebindingQrcode, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelNoCode, LV_OBJ_FLAG_HIDDEN);
    }
}
