/* k1_horizontal_ui/ui_Screen_MachineSwitchAxisZ.c of display-server 1.1.8.0 (0xb3850-0xb802c). GPLv3. Turns the motors off. */
#include "ui_Screen_MachineSwitchAxisZ.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <json-c/json.h>

#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui_Screen_MachineTest.h"

static lv_obj_t *panelPage;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelLast;
static lv_obj_t *labelHint;
static lv_obj_t *panelContent;
static lv_obj_t *panelSteps;
static lv_obj_t *labelSteps;
static lv_obj_t *imageStep1;
static lv_obj_t *imageGood1;
static lv_obj_t *labelBad1;
static lv_obj_t *imageArrow1;
static lv_obj_t *imageStep2;
static lv_obj_t *imageGood2;
static lv_obj_t *labelBad2;
static lv_obj_t *imageArrow2;
static lv_obj_t *imageStep3;
static lv_obj_t *imageGood3;
static lv_obj_t *labelBad3;
static lv_obj_t *labelLeft;
static lv_obj_t *labelRight;
static lv_obj_t *panelButtons;
static lv_obj_t *buttonBottom;
static lv_obj_t *labelBottom;
static lv_obj_t *imageArrow;
static lv_obj_t *buttonLeft;
static lv_obj_t *labelLiftLeft;
static int lineWidth;
static lv_obj_t *buttonRight;
static lv_obj_t *labelLiftRight;
static unsigned char stepsGood;
static unsigned char stepsDone;
static unsigned char seconds1;
static unsigned char seconds2;
static unsigned char seconds3;
static unsigned char startState;

static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y);
static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous);
static void ui_event_button(lv_event_t *e);
static void ForgetPage(void);
static void ReadLastState(void);
static void BlockButtons(void);
static void ShowBottomResult(unsigned char result);
static void ShowLeftResult(unsigned char result);
static void ShowRightResult(unsigned char result);
static void ShowLeftSwitch(bool on);
static void ShowRightSwitch(bool on);
static void Beep(void);

void ui_machine_switch_axis_z_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineSwitchAxisZ.c:86", "ui_machine_axiswist_pres_init\n");
    stepsGood = 0;
    stepsDone = 0;
    seconds1 = 0;
    seconds2 = 0;
    seconds3 = 0;
    startState = 0;
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBar = lv_obj_create(panelPage);
    lv_obj_set_size(panelBar, 800, 59);
    lv_obj_set_pos(panelBar, 0, 11);
    lv_obj_add_flag(panelBar, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBar, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBar, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelBar);
    lv_obj_set_size(buttonBack, 80, 59);
    lv_obj_align(buttonBack, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonBack, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonBack, &ui_img_shared_13x26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonBack, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, 0);
    labelHint = lv_label_create(panelBar);
    lv_label_set_text(labelHint, "请在15s内将热床压至底部");
    lv_obj_set_size(labelHint, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_text_font(labelHint, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelHint, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHint, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelHint, 1);
    lv_obj_set_align(labelHint, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelHint, -270);
    buttonTab = CreateTab(panelBar, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "Z轴测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0, 0);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineSwitchAxisZ.c:163", "axiswist_press setting btn real text %s",
             lv_label_get_text(labelTab));
    int w2 = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, w2, 2);
    lv_obj_set_pos(panelLine, 796 - w2 + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelPage);
    lv_obj_set_width(panelContent, 800);
    lv_obj_set_height(panelContent, 410);
    lv_obj_set_align(panelContent, LV_ALIGN_BOTTOM_MID);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSteps = lv_obj_create(panelContent);
    lv_obj_set_size(panelSteps, 784, 296);
    lv_obj_align_to(panelSteps, panelContent, LV_ALIGN_TOP_MID, 0, 17);
    lv_obj_clear_flag(panelSteps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSteps, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSteps, lv_color_hex(0x333538), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSteps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSteps, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelSteps, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSteps = CreateTestLabel(panelSteps, "步骤:", lv_font25.font, lv_color_hex(0x42BDD8), 1, panelSteps, 9, 7);
    lv_obj_set_size(labelSteps, 66, 32);
    char picture[256] = {0};
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SwitchAxisStep1.png");
    imageStep1 = lv_img_create(panelSteps);
    lv_img_set_src(imageStep1, picture);
    lv_obj_set_width(imageStep1, LV_SIZE_CONTENT);
    lv_obj_set_height(imageStep1, LV_SIZE_CONTENT);
    lv_obj_set_align(imageStep1, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(imageStep1, 33);
    lv_obj_set_y(imageStep1, 33);
    lv_obj_add_flag(imageStep1, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageStep1, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    imageGood1 = lv_img_create(panelSteps);
    lv_img_set_src(imageGood1, picture);
    lv_obj_set_width(imageGood1, LV_SIZE_CONTENT);
    lv_obj_set_height(imageGood1, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageGood1, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageGood1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(imageGood1, imageStep1, LV_ALIGN_OUT_BOTTOM_MID, 20, 8);
    lv_obj_add_flag(imageGood1, LV_OBJ_FLAG_HIDDEN);
    labelBad1 = lv_label_create(panelSteps);
    lv_label_set_text(labelBad1, "不通过：未触发");
    lv_obj_set_size(labelBad1, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_text_font(labelBad1, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBad1, lv_color_hex(0xF55254), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBad1, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelBad1, 1);
    lv_obj_align_to(labelBad1, imageStep1, LV_ALIGN_OUT_BOTTOM_MID, 10, 5);
    lv_obj_add_flag(labelBad1, LV_OBJ_FLAG_HIDDEN);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "switch_axis_test_step_dir.png");
    imageArrow1 = lv_img_create(panelSteps);
    lv_img_set_src(imageArrow1, picture);
    lv_obj_set_width(imageArrow1, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow1, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow1, imageStep1, LV_ALIGN_OUT_RIGHT_MID, 20, -3);
    lv_obj_add_flag(imageArrow1, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow1, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SwitchAxisStep2.png");
    imageStep2 = lv_img_create(panelSteps);
    lv_img_set_src(imageStep2, picture);
    lv_obj_set_width(imageStep2, LV_SIZE_CONTENT);
    lv_obj_set_height(imageStep2, LV_SIZE_CONTENT);
    lv_obj_set_align(imageStep2, LV_ALIGN_TOP_MID);
    lv_obj_set_y(imageStep2, 33);
    lv_obj_add_flag(imageStep2, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageStep2, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    imageGood2 = lv_img_create(panelSteps);
    lv_img_set_src(imageGood2, picture);
    lv_obj_set_width(imageGood2, LV_SIZE_CONTENT);
    lv_obj_set_height(imageGood2, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageGood2, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageGood2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(imageGood2, imageStep2, LV_ALIGN_OUT_BOTTOM_MID, 20, 8);
    lv_obj_add_flag(imageGood2, LV_OBJ_FLAG_HIDDEN);
    labelBad2 = lv_label_create(panelSteps);
    lv_label_set_text(labelBad2, "不通过：未触发");
    lv_obj_set_size(labelBad2, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_text_font(labelBad2, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBad2, lv_color_hex(0xF55254), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBad2, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelBad2, 1);
    lv_obj_align_to(labelBad2, imageStep2, LV_ALIGN_OUT_BOTTOM_MID, 10, 5);
    lv_obj_add_flag(labelBad2, LV_OBJ_FLAG_HIDDEN);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "switch_axis_test_step_dir.png");
    imageArrow2 = lv_img_create(panelSteps);
    lv_img_set_src(imageArrow2, picture);
    lv_obj_set_width(imageArrow2, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow2, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow2, imageStep2, LV_ALIGN_OUT_RIGHT_MID, 20, -3);
    lv_obj_add_flag(imageArrow2, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow2, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SwitchAxisStep3.png");
    imageStep3 = lv_img_create(panelSteps);
    lv_img_set_src(imageStep3, picture);
    lv_obj_set_width(imageStep3, LV_SIZE_CONTENT);
    lv_obj_set_height(imageStep3, LV_SIZE_CONTENT);
    lv_obj_set_align(imageStep3, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(imageStep3, -33);
    lv_obj_set_y(imageStep3, 33);
    lv_obj_add_flag(imageStep3, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageStep3, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    imageGood3 = lv_img_create(panelSteps);
    lv_img_set_src(imageGood3, picture);
    lv_obj_set_width(imageGood3, LV_SIZE_CONTENT);
    lv_obj_set_height(imageGood3, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageGood3, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageGood3, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(imageGood3, imageStep3, LV_ALIGN_OUT_BOTTOM_MID, 20, 8);
    lv_obj_add_flag(imageGood3, LV_OBJ_FLAG_HIDDEN);
    labelBad3 = lv_label_create(panelSteps);
    lv_label_set_text(labelBad3, "不通过：未触发");
    lv_obj_set_size(labelBad3, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_text_font(labelBad3, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBad3, lv_color_hex(0xF55254), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBad3, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelBad3, 1);
    lv_obj_align_to(labelBad3, imageStep3, LV_ALIGN_OUT_BOTTOM_MID, 10, 5);
    lv_obj_add_flag(labelBad3, LV_OBJ_FLAG_HIDDEN);
    labelLeft = lv_label_create(panelSteps);
    lv_obj_set_size(labelLeft, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_text_font(labelLeft, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLeft, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLeft, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLeft, 1);
    lv_obj_align(labelLeft, LV_ALIGN_BOTTOM_LEFT, 217, 0);
    lv_label_set_text(labelLeft, "左(Z1)：   ");
    labelRight = lv_label_create(panelSteps);
    lv_obj_set_size(labelRight, LV_SIZE_CONTENT, 32);
    lv_obj_set_style_text_font(labelRight, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRight, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelRight, 1);
    lv_obj_align(labelRight, LV_ALIGN_BOTTOM_RIGHT, -217, 0);
    lv_label_set_text(labelRight, "右(Z2)：   ");
    panelButtons = lv_obj_create(panelContent);
    lv_obj_set_size(panelButtons, 784, 66);
    lv_obj_align_to(panelButtons, panelContent, LV_ALIGN_BOTTOM_MID, 0, -17);
    lv_obj_clear_flag(panelButtons, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelButtons, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelButtons, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBottom = lv_btn_create(panelButtons);
    lv_obj_set_size(buttonBottom, 170, 60);
    lv_obj_align(buttonBottom, LV_ALIGN_LEFT_MID, 40, 0);
    lv_obj_add_flag(buttonBottom, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBottom, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBottom, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBottom, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBottom, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonBottom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBottom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBottom, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBottom = lv_label_create(buttonBottom);
    lv_obj_set_size(labelBottom, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelBottom, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBottom, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBottom, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelBottom, 1);
    lv_label_set_text(labelBottom, "已至最底部");
    lv_obj_set_align(labelBottom, LV_ALIGN_CENTER);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "switch_axis_test_option_dir.png");
    imageArrow = lv_img_create(panelButtons);
    lv_img_set_src(imageArrow, picture);
    lv_obj_set_width(imageArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow, buttonBottom, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_add_flag(imageArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow, LV_OBJ_FLAG_SCROLLABLE);
    buttonLeft = lv_btn_create(panelButtons);
    lv_obj_set_size(buttonLeft, 170, 60);
    lv_obj_align(buttonLeft, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(buttonLeft, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonLeft, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonLeft, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLeft, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_state(buttonLeft, LV_STATE_DISABLED);
    labelLiftLeft = lv_label_create(buttonLeft);
    lv_obj_set_size(labelLiftLeft, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_align(labelLiftLeft, LV_ALIGN_CENTER);
    lv_obj_set_style_text_font(labelLiftLeft, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLiftLeft, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLiftLeft, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLiftLeft, 1);
    lv_label_set_text(labelLiftLeft, "向上抬起");
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "switch_axis_test_option_dir.png");
    imageArrow = lv_img_create(panelButtons);
    lv_img_set_src(imageArrow, picture);
    lv_obj_set_width(imageArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow, buttonLeft, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_add_flag(imageArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow, LV_OBJ_FLAG_SCROLLABLE);
    buttonRight = lv_btn_create(panelButtons);
    lv_obj_set_size(buttonRight, 170, 60);
    lv_obj_align(buttonRight, LV_ALIGN_RIGHT_MID, -40, 0);
    lv_obj_add_flag(buttonRight, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonRight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonRight, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRight, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_state(buttonRight, LV_STATE_DISABLED);
    labelLiftRight = lv_label_create(buttonRight);
    lv_obj_set_size(labelLiftRight, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelLiftRight, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLiftRight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLiftRight, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLiftRight, 1);
    lv_obj_set_align(labelLiftRight, LV_ALIGN_CENTER);
    lv_label_set_text(labelLiftRight, "向上抬起");
    lv_obj_add_event_cb(buttonBottom, ui_event_button, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonLeft, ui_event_button, LV_EVENT_ALL, (void *)1);
    lv_obj_add_event_cb(buttonRight, ui_event_button, LV_EVENT_ALL, (void *)2);
    lv_obj_add_event_cb(buttonBack, ui_event_button, LV_EVENT_ALL, (void *)3);
    bool left = 0;
    bool right = 0;
    left = GetDeviceState().zEndstopPin[0] != 0;
    right = GetDeviceState().zEndstopPin[1] != 0;
    ShowLeftSwitch(left);
    ShowRightSwitch(right);
    ReadLastState();
    CmdMotorsOff();
}

static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(label, base, align, x, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
}

static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, 150, 59);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(button, previous, LV_ALIGN_OUT_RIGHT_MID, -1, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT,
                                 LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_USER_1);
    return button;
}

static void WatchBottom(lv_timer_t *timer)
{
    (void)timer;
    seconds1++;
    char result = 0;
    bool left = 0;
    bool right = 0;
    left = GetDeviceState().zEndstopPin[0] != 0;
    right = GetDeviceState().zEndstopPin[1] != 0;
    ShowLeftSwitch(left);
    ShowRightSwitch(right);
    if (seconds1 == 15) {
        if (left && right) {
            result = 1;
        } else if (left) {
            result = 2;
        } else if (right) {
            result = 4;
        } else {
            result = 8;
        }
    } else if (left && right) {
        result = 1;
    }
    if (result != 0) {
        Beep();
        ShowBottomResult(result);
        return;
    }
    lv_timer_t *again = lv_timer_create(WatchBottom, 1000, NULL);
    lv_timer_set_repeat_count(again, 1);
}

static void WatchLeft(lv_timer_t *timer)
{
    (void)timer;
    seconds2++;
    char result = 0;
    bool left = 0;
    bool right = 0;
    left = GetDeviceState().zEndstopPin[0] != 0;
    right = GetDeviceState().zEndstopPin[1] != 0;
    ShowLeftSwitch(left);
    ShowRightSwitch(right);
    if (seconds2 == 15) {
        if (!left) {
            if (right) {
                result = 4;
            } else {
                result = 8;
            }
        } else if (!right) {
            result = 2;
        } else {
            result = 1;
        }
    } else if (!left && right) {
        result = 4;
    } else if (left && !right) {
        result = 2;
    }
    if (result != 0) {
        Beep();
        ShowLeftResult(result);
        if ((stepsDone & 7) == 7) {
            if ((stepsGood & 7) == 7) {
                ShowTestResult(TEST_AXIS_Z, TEST_PASSED);
                SaveTestResult(TEST_AXIS_Z, TEST_PASSED);
            } else {
                ShowTestResult(TEST_AXIS_Z, TEST_FAILED);
                SaveTestResult(TEST_AXIS_Z, TEST_FAILED);
            }
        }
        return;
    }
    lv_timer_t *again = lv_timer_create(WatchLeft, 1000, NULL);
    lv_timer_set_repeat_count(again, 1);
}

static void WatchRight(lv_timer_t *timer)
{
    (void)timer;
    seconds3++;
    char result = 0;
    bool left = 0;
    bool right = 0;
    left = GetDeviceState().zEndstopPin[0] != 0;
    right = GetDeviceState().zEndstopPin[1] != 0;
    ShowLeftSwitch(left);
    ShowRightSwitch(right);
    if (seconds3 == 15) {
        if (!right) {
            if (left) {
                result = 2;
            } else {
                result = 8;
            }
        } else if (left) {
            result = 1;
        } else {
            result = 4;
        }
    } else if (!right && left) {
        result = 2;
    } else if (right && !left) {
        result = 4;
    }
    if (result != 0) {
        Beep();
        ShowRightResult(result);
        if ((stepsDone & 7) == 7) {
            if ((stepsGood & 7) == 7) {
                ShowTestResult(TEST_AXIS_Z, TEST_PASSED);
                SaveTestResult(TEST_AXIS_Z, TEST_PASSED);
            } else {
                ShowTestResult(TEST_AXIS_Z, TEST_FAILED);
                SaveTestResult(TEST_AXIS_Z, TEST_FAILED);
            }
            lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
        }
        return;
    }
    lv_timer_t *again = lv_timer_create(WatchRight, 1000, NULL);
    lv_timer_set_repeat_count(again, 1);
}

static void ui_event_button(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        char which = (int)lv_event_get_user_data(e);
        bool left = 0;
        bool right = 0;
        left = GetDeviceState().zEndstopPin[0] != 0;
        right = GetDeviceState().zEndstopPin[1] != 0;
        ShowLeftSwitch(left);
        ShowRightSwitch(right);
        switch (which) {
        case 0: {
            stepsDone |= 1;
            if (labelHint != NULL) {
                lv_label_set_text(labelHint, "请在15s内将热床压至底部");
            }
            BlockButtons();
            seconds1 = 0;
            lv_timer_t *timer = lv_timer_create(WatchBottom, 1000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            break;
        }
        case 1: {
            stepsDone |= 2;
            if (labelHint != NULL) {
                lv_label_set_text(labelHint, "请在15s内抬起左侧床板");
            }
            startState = 0;
            startState |= GetDeviceState().zEndstopPin[0] != 0 ? 1 : ~1;
            startState |= GetDeviceState().zEndstopPin[1] != 0 ? 2 : ~2;
            BlockButtons();
            seconds2 = 0;
            lv_timer_t *timer = lv_timer_create(WatchLeft, 1000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            break;
        }
        case 2: {
            stepsDone |= 4;
            if (labelHint != NULL) {
                lv_label_set_text(labelHint, "请在15s内抬起右侧床板");
            }
            startState = 0;
            startState |= GetDeviceState().zEndstopPin[0] != 0 ? 1 : ~1;
            startState |= GetDeviceState().zEndstopPin[1] != 0 ? 2 : ~2;
            BlockButtons();
            seconds3 = 0;
            lv_timer_t *timer = lv_timer_create(WatchRight, 1000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            break;
        }
        case 3:
            if (panelPage != NULL) {
                lv_obj_del(panelPage);
                panelPage = NULL;
                ForgetPage();
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineSwitchAxisZ.c:772",
                         "ui_machine_axiswist_pres finished\n");
            }
            break;
        default:
            break;
        }
    }
}

static void ForgetPage(void)
{
    panelPage = NULL;
    panelBar = NULL;
    buttonBack = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    panelLine = NULL;
    labelLast = NULL;
    labelHint = NULL;
    panelContent = NULL;
    panelSteps = NULL;
    labelSteps = NULL;
    imageStep1 = NULL;
    imageGood1 = NULL;
    labelBad1 = NULL;
    imageArrow1 = NULL;
    imageStep2 = NULL;
    imageGood2 = NULL;
    labelBad2 = NULL;
    imageArrow2 = NULL;
    imageStep3 = NULL;
    imageGood3 = NULL;
    labelBad3 = NULL;
    labelLeft = NULL;
    labelRight = NULL;
    panelButtons = NULL;
    buttonBottom = NULL;
    labelBottom = NULL;
    imageArrow = NULL;
    buttonLeft = NULL;
    labelLiftLeft = NULL;
    lineWidth = 0;
    buttonRight = NULL;
    labelLiftRight = NULL;
}

static void ShowLastState(TestResult state)
{
    if (panelPage == NULL || labelLast == NULL) {
        return;
    }
    if (state == TEST_PASSED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#108020 %s#", "通过");
    } else if (state == TEST_FAILED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#FF1030 %s#", "不通过");
    } else {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#FFD15B %s#", "待测试");
    }
    if (labelLast != NULL) {
        lv_obj_clear_flag(labelLast, LV_OBJ_FLAG_HIDDEN);
    }
    return;
}

static void ReadLastState(void)
{
    if (access(FileManagerGetMachineTestInfoPath(), F_OK) != 0) {
        ShowLastState(TEST_OPEN);
        return;
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineTestInfoPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *axisZ = json_object_object_get(root, "AxisZ");
        if (axisZ != NULL && json_object_is_type(axisZ, json_type_int)) {
            int state = json_object_get_int(axisZ);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}

static void BlockButtons(void)
{
    if (panelPage == NULL) {
        return;
    }
    if (buttonBottom != NULL) {
        lv_obj_add_state(buttonBottom, LV_STATE_DISABLED);
    }
    if (buttonLeft != NULL) {
        lv_obj_add_state(buttonLeft, LV_STATE_DISABLED);
    }
    if (buttonRight != NULL) {
        lv_obj_add_state(buttonRight, LV_STATE_DISABLED);
    }
}

static void FreeButtons(void)
{
    signed char done = stepsDone & 7;
    if (done == 7) {
        if (buttonBottom != NULL) {
            lv_obj_set_style_bg_color(buttonBottom, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonBottom, LV_STATE_DISABLED);
        }
        if (buttonLeft != NULL) {
            lv_obj_set_style_bg_color(buttonLeft, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonLeft, LV_STATE_DISABLED);
        }
        if (buttonRight != NULL) {
            lv_obj_set_style_bg_color(buttonRight, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonRight, LV_STATE_DISABLED);
        }
    } else if (done == 3) {
        if (buttonBottom != NULL) {
            lv_obj_set_style_bg_color(buttonBottom, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonBottom, LV_STATE_DISABLED);
        }
        if (buttonLeft != NULL) {
            lv_obj_set_style_bg_color(buttonLeft, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonLeft, LV_STATE_DISABLED);
        }
    } else if (buttonBottom != NULL) {
        lv_obj_set_style_bg_color(buttonBottom, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_state(buttonBottom, LV_STATE_DISABLED);
    }
}

static void ShowBottomResult(unsigned char result)
{
    signed char state = result & 15;
    FreeButtons();
    unsigned char step = 1;
    stepsGood &= ~step;
    if (state == 1) {
        if (imageGood1 != NULL) {
            lv_obj_clear_flag(imageGood1, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad1 != NULL) {
            lv_obj_add_flag(labelBad1, LV_OBJ_FLAG_HIDDEN);
        }
        if (buttonLeft != NULL && lv_obj_has_state(buttonLeft, LV_STATE_DISABLED)) {
            lv_obj_set_style_bg_color(buttonLeft, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonLeft, LV_STATE_DISABLED);
        }
        stepsGood |= step;
    } else if (state == 2) {
        if (imageGood1 != NULL) {
            lv_obj_add_flag(imageGood1, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad1 != NULL) {
            lv_obj_clear_flag(labelBad1, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelBad1, "不通过: Z2未触发");
        }
    } else if (state == 4) {
        if (imageGood1 != NULL) {
            lv_obj_add_flag(imageGood1, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad1 != NULL) {
            lv_obj_clear_flag(labelBad1, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelBad1, "不通过: Z1未触发");
        }
    } else {
        if (imageGood1 != NULL) {
            lv_obj_add_flag(imageGood1, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad1 != NULL) {
            lv_obj_clear_flag(labelBad1, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelBad1, "不通过: Z1Z2均未触发");
        }
    }
}

static void ShowLeftResult(unsigned char result)
{
    signed char state = result & 15;
    FreeButtons();
    unsigned char step = 2;
    stepsGood &= ~step;
    if (state == 4) {
        if (imageGood2 != NULL) {
            lv_obj_clear_flag(imageGood2, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad2 != NULL) {
            lv_obj_add_flag(labelBad2, LV_OBJ_FLAG_HIDDEN);
        }
        if (buttonRight != NULL && lv_obj_has_state(buttonRight, LV_STATE_DISABLED)) {
            lv_obj_set_style_bg_color(buttonRight, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonRight, LV_STATE_DISABLED);
        }
        stepsGood |= step;
    } else if (state == 8) {
        if ((startState & 3) == 0) {
            if (imageGood2 != NULL) {
                lv_obj_add_flag(imageGood2, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelBad2 != NULL) {
                lv_obj_clear_flag(labelBad2, LV_OBJ_FLAG_HIDDEN);
                lv_label_set_text(labelBad2, "不通过: 一直未变化");
            }
        } else {
            if (imageGood2 != NULL) {
                lv_obj_clear_flag(imageGood2, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelBad2 != NULL) {
                lv_obj_add_flag(labelBad2, LV_OBJ_FLAG_HIDDEN);
            }
            stepsGood |= step;
        }
        if (buttonRight != NULL && lv_obj_has_state(buttonRight, LV_STATE_DISABLED)) {
            lv_obj_set_style_bg_color(buttonRight, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(buttonRight, LV_STATE_DISABLED);
        }
    } else if (state == 2) {
        if (imageGood2 != NULL) {
            lv_obj_add_flag(imageGood2, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad2 != NULL) {
            lv_obj_clear_flag(labelBad2, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelBad2, "不通过：左侧装反");
        }
    } else {
        if (imageGood2 != NULL) {
            lv_obj_add_flag(imageGood2, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad2 != NULL) {
            lv_obj_clear_flag(labelBad2, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelBad2, "不通过: 一直未变化");
        }
    }
}

static void ShowRightResult(unsigned char result)
{
    int state = result & 15;
    FreeButtons();
    unsigned char step = 4;
    stepsGood &= ~step;
    if (state == 2) {
        if (imageGood3 != NULL) {
            lv_obj_clear_flag(imageGood3, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad3 != NULL) {
            lv_obj_add_flag(labelBad3, LV_OBJ_FLAG_HIDDEN);
        }
        stepsGood |= step;
    } else if (state == 8) {
        if ((startState & 3) == 0) {
            if (imageGood3 != NULL) {
                lv_obj_add_flag(imageGood3, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelBad3 != NULL) {
                lv_obj_clear_flag(labelBad3, LV_OBJ_FLAG_HIDDEN);
                lv_label_set_text(labelBad3, "不通过: 一直未变化");
            }
        } else {
            if (imageGood3 != NULL) {
                lv_obj_clear_flag(imageGood3, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelBad3 != NULL) {
                lv_obj_add_flag(labelBad3, LV_OBJ_FLAG_HIDDEN);
            }
            stepsGood |= step;
        }
    } else if (state == 4) {
        if (imageGood3 != NULL) {
            lv_obj_add_flag(imageGood3, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad3 != NULL) {
            lv_obj_clear_flag(labelBad3, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelBad3, "不通过: 右侧装反");
        }
    } else {
        if (imageGood3 != NULL) {
            lv_obj_add_flag(imageGood3, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelBad3 != NULL) {
            lv_obj_clear_flag(labelBad3, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelBad3, "不通过: 一直未变化");
        }
    }
}

static void ShowLeftSwitch(bool on)
{
    if (labelLeft == NULL) {
        return;
    }
    if (on) {
        lv_label_set_text(labelLeft, "左(Z1)：#17CC5F 已触发 #");
    } else {
        lv_label_set_text(labelLeft, "左(Z1)：#83868B 未触发 #");
    }
}

static void ShowRightSwitch(bool on)
{
    if (labelRight == NULL) {
        return;
    }
    if (on) {
        lv_label_set_text(labelRight, "右(Z2)：#17CC5F 已触发 #");
    } else {
        lv_label_set_text(labelRight, "右(Z2)：#83868B 未触发 #");
    }
}

static void Beep(void)
{
    system("/usr/bin/beep.sh 0.2");
}
