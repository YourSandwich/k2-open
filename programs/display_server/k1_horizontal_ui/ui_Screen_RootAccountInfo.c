/* Root access: a switch, the account and the addresses of the two web pages; switching it off starts the SSH server again.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_RootAccountInfo.c (0xd0b68-0xd3744), 1:1 reference. GPLv3. */
#include "ui_Screen_RootAccountInfo.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"

lv_obj_t *ui_Screen_RootAccountInfo = NULL;
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *labelTitle;
static lv_obj_t *line;
static lv_obj_t *labelAccess;
static lv_obj_t *buttonHint;
static lv_obj_t *labelQuestion;
static lv_obj_t *hint;
static lv_obj_t *imageHint;
static lv_obj_t *labelHint;
static lv_obj_t *switchAccess;
static lv_obj_t *panelRows;
static lv_obj_t *labelAccount;
static lv_obj_t *labelPassword;
static lv_obj_t *labelFluidd;
static lv_obj_t *labelCamera;
static lv_obj_t *rowDisclaimer;
static lv_obj_t *labelDisclaimer;
static lv_obj_t *imageDisclaimerMore;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;

static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_switchAccess(lv_event_t *e);
static void ui_event_buttonHint(lv_event_t *e);
static void ui_event_panelContent(lv_event_t *e);
static void ui_event_rowDisclaimer(lv_event_t *e);

static int RootAccountInfoCreateHint(lv_obj_t *parent, lv_obj_t **hintOut, lv_obj_t **labelOut, lv_obj_t **imageOut)
{
    if (parent == NULL || labelOut == NULL || hintOut == NULL || imageOut == NULL)
        return -1;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_RootAccountInfo.c:59", "create create_show_panel");
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, 696);
    lv_obj_set_height(panel, LV_SIZE_CONTENT);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_min_height(panel, 50, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_x(panel, 0);
    *hintOut = panel;
    lv_obj_t *image = lv_img_create(panel);
    lv_obj_set_width(image, LV_SIZE_CONTENT);
    lv_obj_set_height(image, LV_SIZE_CONTENT);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_dir_up.png");
    lv_img_set_src(image, text);
    lv_obj_set_align(image, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(image, 140);
    lv_obj_set_y(image, 0);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    *imageOut = image;
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_width(label, 661);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(label, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(label, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(label, LV_ALIGN_TOP_LEFT);
    lv_obj_set_y(label, 15);
    lv_obj_set_x(label, 25);
    lv_obj_set_style_min_height(label, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
    *labelOut = label;
    return 0;
}

void ui_Screen_RootAccountInfo_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_RootAccountInfo = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_RootAccountInfo, LV_OBJ_FLAG_SCROLLABLE);
    panelBody = lv_obj_create(ui_Screen_RootAccountInfo);
    lv_obj_set_size(panelBody, 720, 480);
    lv_obj_align(panelBody, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNavigation = lv_obj_create(ui_Screen_RootAccountInfo);
    lv_obj_set_size(panelNavigation, 80, 480);
    lv_obj_align(panelNavigation, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNavigation, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelNavigation, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panelNavigation, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHome = lv_img_create(panelNavigation);
    lv_img_set_src(imageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(imageHome, 80);
    lv_obj_set_height(imageHome, 96);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(imageAxisMove, 80);
    lv_obj_set_height(imageAxisMove, 96);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, 96);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, 96);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_size(panelContent, 696, 456);
    lv_obj_align(panelContent, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelContent, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_CLICKABLE);
    labelTitle = lv_label_create(panelContent);
    lv_label_set_text(labelTitle, textRootAccount[language]);
    lv_obj_set_size(labelTitle, LV_SIZE_CONTENT, 110);
    lv_obj_set_style_text_align(labelTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelTitle, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_set_style_text_color(labelTitle, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    line = lv_obj_create(panelContent);
    lv_obj_set_size(line, 660, 1);
    lv_obj_align(line, LV_ALIGN_TOP_MID, 0, 65);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(line, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelAccess = lv_label_create(panelContent);
    lv_obj_set_width(labelAccess, LV_SIZE_CONTENT);
    lv_obj_set_height(labelAccess, LV_SIZE_CONTENT);
    lv_obj_align(labelAccess, LV_ALIGN_TOP_LEFT, 25, 90);
    lv_label_set_text(labelAccess, textRootAccess[GetLanguage()]);
    lv_obj_set_style_text_color(labelAccess, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAccess, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAccess, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonHint = lv_obj_create(panelContent);
    lv_obj_set_width(buttonHint, 30);
    lv_obj_set_height(buttonHint, 30);
    lv_obj_align_to(buttonHint, labelAccess, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(buttonHint, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonHint, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonHint, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonHint, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonHint, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonHint, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(buttonHint, 15);
    labelQuestion = lv_label_create(buttonHint);
    lv_obj_set_width(labelQuestion, LV_SIZE_CONTENT);
    lv_obj_set_height(labelQuestion, LV_SIZE_CONTENT);
    lv_obj_align(labelQuestion, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelQuestion, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelQuestion, "？");
    lv_obj_set_style_text_color(labelQuestion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelQuestion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelQuestion, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelQuestion, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    switchAccess = lv_switch_create(panelContent);
    lv_obj_set_width(switchAccess, 74);
    lv_obj_set_height(switchAccess, 36);
    lv_obj_align(switchAccess, LV_ALIGN_TOP_RIGHT, -25, 92);
    lv_obj_add_flag(switchAccess, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchAccess, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchAccess, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchAccess, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchAccess, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchAccess, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchAccess, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchAccess, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchAccess, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchAccess, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchAccess, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    panelRows = lv_obj_create(panelContent);
    lv_obj_set_size(panelRows, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(panelRows, LV_ALIGN_TOP_LEFT, 0, 133);
    lv_obj_set_style_bg_color(panelRows, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRows, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRows, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelRows, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollbar_mode(panelRows, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_left(panelRows, 25, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelRows, 25, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelRows, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_top(panelRows, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelRows, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_min_width(panelRows, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_max_width(panelRows, 600, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_min_height(panelRows, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_align(panelRows, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_flex_grow(panelRows, 14);
    labelAccount = lv_label_create(panelRows);
    lv_obj_set_width(labelAccount, LV_SIZE_CONTENT);
    lv_obj_set_height(labelAccount, LV_SIZE_CONTENT);
    lv_obj_align(labelAccount, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelAccount, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelAccount, "账号: root");
    lv_obj_set_style_text_color(labelAccount, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAccount, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelAccount, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPassword = lv_label_create(panelRows);
    lv_obj_set_width(labelPassword, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPassword, LV_SIZE_CONTENT);
    lv_obj_align(labelPassword, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelPassword, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelPassword, "密码: " ROOT_PASSWORD);
    lv_obj_set_style_text_color(labelPassword, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPassword, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPassword, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPassword, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFluidd = lv_label_create(panelRows);
    lv_obj_set_width(labelFluidd, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFluidd, LV_SIZE_CONTENT);
    lv_obj_align(labelFluidd, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelFluidd, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelFluidd, "Fluidd地址: xxx.xxx.xxx.xxx:4408");
    lv_obj_set_style_text_color(labelFluidd, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFluidd, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFluidd, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFluidd, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCamera = lv_label_create(panelRows);
    lv_obj_set_width(labelCamera, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCamera, LV_SIZE_CONTENT);
    lv_obj_align(labelCamera, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelCamera, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelCamera, "摄像头地址: xxx.xxx.xxx.xxx:8000");
    lv_obj_set_style_text_color(labelCamera, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCamera, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCamera, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCamera, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowDisclaimer = lv_obj_create(panelContent);
    lv_obj_set_size(rowDisclaimer, LV_SIZE_CONTENT, 50);
    lv_obj_align(rowDisclaimer, LV_ALIGN_BOTTOM_LEFT, 25, -16);
    lv_obj_set_style_bg_color(rowDisclaimer, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowDisclaimer, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowDisclaimer, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowDisclaimer, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(rowDisclaimer, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(rowDisclaimer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(rowDisclaimer, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(rowDisclaimer, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(rowDisclaimer, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(rowDisclaimer, 9, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(rowDisclaimer, 9, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(rowDisclaimer, LV_OBJ_FLAG_CLICKABLE);
    labelDisclaimer = lv_label_create(rowDisclaimer);
    lv_obj_set_width(labelDisclaimer, LV_SIZE_CONTENT);
    lv_obj_set_height(labelDisclaimer, LV_SIZE_CONTENT);
    lv_obj_align(labelDisclaimer, LV_ALIGN_LEFT_MID, 1, 0);
    lv_label_set_text(labelDisclaimer, textViewRootDisclaimer[GetLanguage()]);
    lv_obj_set_style_text_color(labelDisclaimer, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDisclaimer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDisclaimer, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageDisclaimerMore = lv_img_create(rowDisclaimer);
    lv_img_set_src(imageDisclaimerMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageDisclaimerMore, LV_SIZE_CONTENT);
    lv_obj_set_height(imageDisclaimerMore, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageDisclaimerMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageDisclaimerMore, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_recolor(imageDisclaimerMore, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageDisclaimerMore, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(imageDisclaimerMore, labelDisclaimer, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_size(buttonBack, 116, 60);
    lv_obj_set_style_pad_all(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_FLOATING);
    lv_obj_align(buttonBack, LV_ALIGN_BOTTOM_RIGHT, -18, -10);
    labelBack = lv_label_create(buttonBack);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_size(labelBack, 110, 60);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelBack, LV_LABEL_LONG_DOT);
    lv_obj_align_to(labelBack, buttonBack, LV_ALIGN_CENTER, 0, 15);
    lv_obj_set_style_text_color(labelBack, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    RootAccountInfoCreateHint(panelContent, &hint, &labelHint, &imageHint);
    if (hint != NULL)
        lv_obj_set_y(hint, 121);
    if (labelHint != NULL)
        lv_label_set_text(labelHint, textWithRootAccessEnabledBackendControl[language]);
    if (imageHint != NULL && buttonHint != NULL)
        lv_obj_align_to(imageHint, buttonHint, LV_ALIGN_OUT_BOTTOM_MID, 0, 4);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, (void *)3);
    lv_obj_add_event_cb(switchAccess, ui_event_switchAccess, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(rowDisclaimer, ui_event_rowDisclaimer, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonHint, ui_event_buttonHint, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelContent, ui_event_panelContent, LV_EVENT_ALL, NULL);
    RootAccountInfoShowAccess(0);
}

void RootAccountInfoLoad(void)
{
    lv_disp_load_scr(ui_Screen_RootAccountInfo);
    if (hint != NULL)
        lv_obj_add_flag(hint, LV_OBJ_FLAG_HIDDEN);
    if (labelCamera != NULL)
        lv_obj_add_flag(labelCamera, LV_OBJ_FLAG_HIDDEN);
}

void RootAccountInfoShowLanguage(void)
{
    unsigned char language = GetLanguage();
    lv_label_set_text(labelTitle, textRootAccount[language]);
    lv_label_set_text(labelBack, textBack[language]);
    if (labelAccess != NULL) {
        lv_label_set_text(labelAccess, textRootAccess[language]);
        if (buttonHint != NULL)
            lv_obj_align_to(buttonHint, labelAccess, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        if (imageHint != NULL && buttonHint != NULL)
            lv_obj_align_to(imageHint, buttonHint, LV_ALIGN_OUT_BOTTOM_MID, 0, 4);
    }
    if (labelAccount != NULL)
        lv_label_set_text_fmt(labelAccount, "%s: %s", textAccount_2[language], "root");
    if (labelPassword != NULL)
        lv_label_set_text_fmt(labelPassword, "%s: %s", textPassword[language], ROOT_PASSWORD);
    if (labelFluidd != NULL)
        LabelSetName(labelFluidd, textFluiddURL[language]);
    if (labelCamera != NULL)
        LabelSetName(labelCamera, textCameraURL[language]);
    if (labelDisclaimer != NULL) {
        lv_label_set_text(labelDisclaimer, textViewRootDisclaimer[language]);
        if (language == 3 || language == 6) {
            lv_obj_set_style_text_font(labelDisclaimer, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_font(labelDisclaimer, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        lv_obj_align_to(imageDisclaimerMore, labelDisclaimer, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
    if (labelHint != NULL)
        lv_label_set_text(labelHint, textWithRootAccessEnabledBackendControl[language]);
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int page = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (page) {
        case 0:
            ChangePage(PAGE_PRINT_HOME);
            break;
        case 1:
            ChangePage(PAGE_AXIS_MOVE);
            break;
        case 2:
            ChangePage(PAGE_FILE_MANAGE);
            break;
        case 3:
            ChangePage(PAGE_SETTINGS);
            break;
        case 4:
            ChangePage(PAGE_CUSTOMER_SERVICE);
            break;
        default:
            break;
        }
    }
}

static void ui_event_switchAccess(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        bool on = lv_obj_has_state(switchAccess, LV_STATE_CHECKED);
        if (on) {
            ChangePage(PAGE_ROOT_POLICY);
        } else {
            char text[256] = {0};
            snprintf(text, sizeof(text), "rm %s", FileManagerGetUserAgreeRootPath());
            system(text);
            system("/etc/init.d/dropbear restart");
        }
        RootAccountInfoShowAccess(0);
    }
}

static void ui_event_buttonHint(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_RootAccountInfo.c:532",
                 "--------------ui_event_root_permissions_tips_panel_cb");
        if (lv_obj_has_flag(hint, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_clear_flag(hint, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(hint, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ui_event_panelContent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_RootAccountInfo.c:550",
                 "--------------ui_event_root_permissions_tips_panel_cb");
        if (!lv_obj_has_flag(hint, LV_OBJ_FLAG_HIDDEN))
            lv_obj_add_flag(hint, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_rowDisclaimer(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_ROOT_POLICY);
}

void RootAccountInfoShowAccess(bool on)
{
    if (on) {
        if (switchAccess != NULL)
            lv_obj_add_state(switchAccess, LV_STATE_CHECKED);
        if (labelAccount != NULL)
            lv_obj_clear_flag(labelAccount, LV_OBJ_FLAG_HIDDEN);
        if (labelPassword != NULL)
            lv_obj_clear_flag(labelPassword, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (switchAccess != NULL)
            lv_obj_clear_state(switchAccess, LV_STATE_CHECKED);
        if (labelAccount != NULL)
            lv_obj_add_flag(labelAccount, LV_OBJ_FLAG_HIDDEN);
        if (labelPassword != NULL)
            lv_obj_add_flag(labelPassword, LV_OBJ_FLAG_HIDDEN);
    }
}

void RootAccountInfoShowAddress(const char *ip)
{
    if (ip == NULL || *ip == '\0') {
        if (labelFluidd != NULL)
            LabelSetValue(labelFluidd, "******:4408");
        if (labelCamera != NULL)
            LabelSetValue(labelCamera, "******:8000");
        return;
    }
    char text[24] = {0};
    snprintf(text, sizeof(text), "%s:4408", ip);
    if (labelFluidd != NULL)
        LabelSetValue(labelFluidd, text);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:8000", ip);
    if (labelCamera != NULL)
        LabelSetValue(labelCamera, text);
}
