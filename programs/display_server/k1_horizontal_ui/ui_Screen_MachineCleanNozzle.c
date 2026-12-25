/* k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c of display-server 1.1.8.0 (0x9bdc8-0x9f684). GPLv3. Moves and heats. */
#include "ui_Screen_MachineCleanNozzle.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_Widgets.h"

static void *unused1 __attribute__((unused));
static lv_obj_t *panelPage;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelLast;
static lv_obj_t *panelContent;
static lv_obj_t *panelSteps;
static lv_obj_t *labelBefore;
static lv_obj_t *labelSteps;
static lv_obj_t *labelStep1;
static lv_obj_t *labelStep2;
static lv_obj_t *labelStep3;
static lv_obj_t *imageNozzle;
static lv_obj_t *labelTemp;
static lv_obj_t *imageState;
static lv_obj_t *panelProgress;
static lv_obj_t *buttonStart;
static lv_obj_t *labelStart;
static lv_obj_t *imageArrow1;
static lv_obj_t *labelHeat;
static lv_obj_t *imageArrow2;
static lv_obj_t *labelExtrude;
static lv_obj_t *imageArrow3;
static lv_obj_t *labelCool;
static lv_obj_t *imageArrow4;
static lv_obj_t *labelPullOut;
static unsigned char stepsDone;
static unsigned char beeps;

static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y);
static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous);
static void ui_event_button(lv_event_t *e);
static void ForgetPage(void);
static void ReadLastState(void);
static void EnableStart(unsigned char on);
static void ShowProgress(int stage);

void ui_machine_clean_nozzle_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c:104", "ui_machine_clean_nozzle_init\n");
    stepsDone = 0;
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 1, "7");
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
    buttonTab = CreateTab(panelBar, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "喷嘴清洁", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0, 0);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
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
    char picture[256] = {0};
    panelSteps = lv_obj_create(panelContent);
    lv_obj_set_size(panelSteps, 740, 288);
    lv_obj_align_to(panelSteps, panelContent, LV_ALIGN_TOP_MID, 0, 22);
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
    labelBefore = CreateTestLabel(panelSteps, "前提：", lv_font25.font, lv_color_hex(0xFFFFFF), 1, panelSteps, 27, 20);
    lv_obj_set_size(labelBefore, LV_SIZE_CONTENT, 32);
    lv_label_set_recolor(labelBefore, 1);
    lv_label_set_text_fmt(labelBefore, "#42BDD8 %s#%s", "前提：", "请确保上次打印使用的耗材为PLA；");
    labelSteps = CreateTestLabel(panelSteps, "步骤：", lv_font25.font, lv_color_hex(0x42BDD8), 1, panelSteps, 27, 65);
    lv_obj_set_size(labelSteps, LV_SIZE_CONTENT, 32);
    labelStep1 = CreateTestLabel(panelSteps, "1.将PLA耗材插入喷头， 点击“开始” 按钮；", lv_font25.font,
                                 lv_color_hex(0xFFFFFF), 1, panelSteps, 100, 65);
    lv_obj_set_size(labelStep1, LV_SIZE_CONTENT, 32);
    lv_label_set_recolor(labelStep1, 1);
    lv_label_set_text_fmt(labelStep1, "%s#17CC5F %s#%s", "1.将PLA耗材插入喷头， 点击", "“开始”", " 按钮；");
    labelStep2 = CreateTestLabel(panelSteps, "2.蜂鸣器响时，请拔出耗材；", lv_font25.font, lv_color_hex(0xFFFFFF), 1,
                                 panelSteps, 100, 107);
    lv_obj_set_size(labelStep2, LV_SIZE_CONTENT, 32);
    labelStep3 = CreateTestLabel(panelSteps, "3.点击“ 结束” 按钮 ， 清洁完成。", lv_font25.font, lv_color_hex(0xFFFFFF),
                                 1, panelSteps, 100, 150);
    lv_obj_set_size(labelStep3, LV_SIZE_CONTENT, 32);
    lv_label_set_recolor(labelStep3, 1);
    lv_label_set_text_fmt(labelStep3, "%s#17CC5F %s#%s", "3.点击", "“结束”", " 按钮 ， 清洁完成。");
    lv_obj_add_flag(labelStep3, LV_OBJ_FLAG_HIDDEN);
    imageNozzle = lv_img_create(panelSteps);
    lv_img_set_src(imageNozzle, &ui_img_shared_33x33);
    lv_obj_set_width(imageNozzle, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNozzle, LV_SIZE_CONTENT);
    lv_obj_align_to(imageNozzle, panelSteps, LV_ALIGN_TOP_LEFT, 96, 242);
    lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_recolor(imageNozzle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTemp = lv_label_create(panelSteps);
    lv_obj_set_size(labelTemp, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTemp, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelTemp, 1);
    lv_label_set_text(labelTemp, "20/0℃");
    lv_obj_align_to(labelTemp, imageNozzle, LV_ALIGN_OUT_RIGHT_BOTTOM, 7, 0);
    imageState = lv_img_create(panelSteps);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "img_clean_nozzle_heating.png");
    lv_img_set_src(imageState, picture);
    lv_obj_set_width(imageState, LV_SIZE_CONTENT);
    lv_obj_set_height(imageState, LV_SIZE_CONTENT);
    lv_obj_align_to(imageState, imageNozzle, LV_ALIGN_OUT_RIGHT_BOTTOM, 128, -3);
    lv_obj_add_flag(imageState, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageState, LV_OBJ_FLAG_SCROLLABLE);
    panelProgress = lv_obj_create(panelContent);
    lv_obj_set_size(panelProgress, 800, 66);
    lv_obj_align_to(panelProgress, panelContent, LV_ALIGN_BOTTOM_MID, 0, -19);
    lv_obj_clear_flag(panelProgress, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelProgress, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStart = lv_btn_create(panelProgress);
    lv_obj_set_size(buttonStart, 126, 60);
    lv_obj_align(buttonStart, LV_ALIGN_LEFT_MID, 30, 0);
    lv_obj_add_flag(buttonStart, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStart, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStart, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStart, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStart = lv_label_create(buttonStart);
    lv_obj_set_size(labelStart, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelStart, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelStart, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelStart, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelStart, 1);
    lv_label_set_text(labelStart, "开始");
    lv_obj_set_align(labelStart, LV_ALIGN_CENTER);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_clean_nozzle_dir.png");
    imageArrow1 = lv_img_create(panelProgress);
    lv_img_set_src(imageArrow1, picture);
    lv_obj_set_width(imageArrow1, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow1, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow1, buttonStart, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    lv_obj_add_flag(imageArrow1, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_recolor(imageArrow1, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageArrow1, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor(imageArrow1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageArrow1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageArrow1, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_img_recolor_opa(imageArrow1, 255, LV_PART_MAIN | LV_STATE_USER_1);
    labelHeat = lv_label_create(panelProgress);
    lv_obj_set_size(labelHeat, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelHeat, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelHeat, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHeat, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelHeat, 1);
    lv_label_set_text(labelHeat, "加热中");
    lv_obj_align_to(labelHeat, imageArrow1, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
    lv_obj_set_style_text_color(labelHeat, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelHeat, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_color(labelHeat, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHeat, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelHeat, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_text_opa(labelHeat, 255, LV_PART_MAIN | LV_STATE_USER_1);
    imageArrow2 = lv_img_create(panelProgress);
    lv_img_set_src(imageArrow2, picture);
    lv_obj_set_width(imageArrow2, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow2, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow2, labelHeat, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
    lv_obj_add_flag(imageArrow2, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_recolor(imageArrow2, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageArrow2, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor(imageArrow2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageArrow2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageArrow2, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_img_recolor_opa(imageArrow2, 255, LV_PART_MAIN | LV_STATE_USER_1);
    labelExtrude = lv_label_create(panelProgress);
    lv_obj_set_size(labelExtrude, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelExtrude, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelExtrude, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelExtrude, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelExtrude, 1);
    lv_label_set_text(labelExtrude, "挤出耗材");
    lv_obj_align_to(labelExtrude, imageArrow2, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
    lv_obj_set_style_text_color(labelExtrude, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelExtrude, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_color(labelExtrude, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelExtrude, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelExtrude, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_text_opa(labelExtrude, 255, LV_PART_MAIN | LV_STATE_USER_1);
    imageArrow3 = lv_img_create(panelProgress);
    lv_img_set_src(imageArrow3, picture);
    lv_obj_set_width(imageArrow3, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow3, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow3, labelExtrude, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
    lv_obj_add_flag(imageArrow3, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow3, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_recolor(imageArrow3, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageArrow3, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor(imageArrow3, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageArrow3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageArrow3, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_img_recolor_opa(imageArrow3, 255, LV_PART_MAIN | LV_STATE_USER_1);
    labelCool = lv_label_create(panelProgress);
    lv_obj_set_size(labelCool, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelCool, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelCool, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCool, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelCool, 1);
    lv_label_set_text(labelCool, "降温至80℃");
    lv_obj_align_to(labelCool, imageArrow3, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
    lv_obj_set_style_text_color(labelCool, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelCool, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_color(labelCool, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCool, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelCool, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_text_opa(labelCool, 255, LV_PART_MAIN | LV_STATE_USER_1);
    imageArrow4 = lv_img_create(panelProgress);
    lv_img_set_src(imageArrow4, picture);
    lv_obj_set_width(imageArrow4, LV_SIZE_CONTENT);
    lv_obj_set_height(imageArrow4, LV_SIZE_CONTENT);
    lv_obj_align_to(imageArrow4, labelCool, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
    lv_obj_add_flag(imageArrow4, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow4, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_recolor(imageArrow4, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageArrow4, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor(imageArrow4, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageArrow4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageArrow4, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_img_recolor_opa(imageArrow4, 255, LV_PART_MAIN | LV_STATE_USER_1);
    labelPullOut = lv_label_create(panelProgress);
    lv_obj_set_size(labelPullOut, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(labelPullOut, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPullOut, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPullOut, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelPullOut, 1);
    lv_label_set_text(labelPullOut, "拔出耗材");
    lv_obj_align_to(labelPullOut, imageArrow4, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
    lv_obj_set_style_text_color(labelPullOut, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_opa(labelPullOut, 255, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_color(labelPullOut, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPullOut, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPullOut, lv_color_hex(0x42BDD8), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_text_opa(labelPullOut, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_add_event_cb(buttonStart, ui_event_button, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_button, LV_EVENT_ALL, (void *)2);
    ShowProgress(0);
    ReadLastState();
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

static void ui_event_button(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        char which = (int)lv_event_get_user_data(e);
        switch (which) {
        case 0:
            if (IsFilamentMissing()) {
                ShowMsgbox("请插入耗材", NULL, 2000, lv_scr_act());
                break;
            }
            stepsDone = 1;
            if (systemState.nozzleTemp > 199) {
                stepsDone |= 2;
                ShowProgress(2);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c:486",
                         "-----start fila in clean_testted_step : %d", stepsDone);
                CmdMoveExtruder(1, 360.0f, 300);
                break;
            }
            ShowProgress(1);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c:492", "-----start clean_testted_step : %d",
                     stepsDone);
            CmdSetHeaterTemp(200, 1);
            break;
        case 1:
            if (!IsFilamentMissing()) {
                ShowMsgbox("请将耗材拔出后，再点击“結束”按钮。", NULL, 2000, lv_scr_act());
                break;
            }
            ShowTestResult(TEST_CLEAN_NOZZLE, TEST_PASSED);
            SaveTestResult(TEST_CLEAN_NOZZLE, TEST_PASSED);
            stepsDone = 0;
            ShowProgress(0);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c:509", "-----end clean_testted_step : %d",
                     stepsDone);
            break;
        case 2:
            if (panelPage != NULL) {
                if (!IsFilamentMissing() && stepsDone != 0) {
                    ShowMsgbox("请将耗材拔出后，再点击“返回”按钮。", NULL, 2000, lv_scr_act());
                    break;
                }
                lv_obj_del(panelPage);
                panelPage = NULL;
                ForgetPage();
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c:525",
                         "ui_machine_clean_nozzle finished\n");
            }
            break;
        default:
            return;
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
    panelContent = NULL;
    panelSteps = NULL;
    labelSteps = NULL;
    labelBefore = NULL;
    labelStep1 = NULL;
    labelStep2 = NULL;
    labelStep3 = NULL;
    imageNozzle = NULL;
    labelTemp = NULL;
    panelProgress = NULL;
    buttonStart = NULL;
    labelStart = NULL;
    imageArrow1 = NULL;
    labelHeat = NULL;
    imageArrow2 = NULL;
    labelExtrude = NULL;
    imageArrow3 = NULL;
    labelCool = NULL;
    imageArrow4 = NULL;
    labelPullOut = NULL;
    stepsDone = 0;
    CmdSetHeaterTemp(0, 1);
    CmdSetModelFan(0);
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
        struct json_object *cleanNozzle = json_object_object_get(root, "CleanNozzle");
        if (cleanNozzle != NULL && json_object_is_type(cleanNozzle, json_type_int)) {
            int state = json_object_get_int(cleanNozzle);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}

static void Beep(void)
{
    system("/usr/bin/beep.sh 0.3");
}

static void BeepUntilPulled(lv_timer_t *timer)
{
    (void)timer;
    Beep();
    beeps++;
    if (beeps > 9) {
        EnableStart(1);
    } else if (beeps == 1) {
        ShowProgress(4);
        stepsDone |= 16;
    } else if (panelPage != NULL) {
        lv_timer_t *again = lv_timer_create(BeepUntilPulled, 1000, NULL);
        lv_timer_set_repeat_count(again, 1);
    }
}

void MachineCleanNozzleShowTemp(int current, int target)
{
    if (panelPage == NULL) {
        return;
    }
    if (labelTemp != NULL) {
        lv_label_set_text_fmt(labelTemp, "%d/%d℃", current, target);
    }
    if ((stepsDone & 15) == 1) {
        if (current > 199) {
            stepsDone |= 2;
            CmdMoveExtruder(1, 360.0f, 300);
            ShowProgress(2);
        }
    } else if ((stepsDone & 15) == 7 && current <= 80) {
        stepsDone |= 8;
        EnableStart(0);
        Beep();
        CmdSetModelFan(0);
        beeps = 0;
        lv_timer_t *timer = lv_timer_create(BeepUntilPulled, 1000, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

void MachineCleanNozzleSetExtruderState(int state)
{
    if (panelPage == NULL) {
        return;
    }
    if ((stepsDone & 15) == 3 && state != 2) {
        CmdSetHeaterTemp(80, 1);
        stepsDone |= 4;
        ShowProgress(3);
        CmdMotorsOff();
        CmdSetModelFan(100);
    }
}

static void ShowStage(int stage, unsigned int state)
{
    lv_obj_t *arrow = NULL;
    lv_obj_t *label = NULL;
    switch (stage) {
    case 1:
        arrow = imageArrow1;
        label = labelHeat;
        break;
    case 2:
        arrow = imageArrow2;
        label = labelExtrude;
        break;
    case 3:
        arrow = imageArrow3;
        label = labelCool;
        break;
    case 4:
        arrow = imageArrow4;
        label = labelPullOut;
        break;
    default:
        break;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c:738", "----index : %d, state : %d", stage, state);
    if (arrow == NULL || label == NULL) {
        return;
    }
    lv_obj_clear_state(label, LV_STATE_USER_1);
    lv_obj_clear_state(arrow, LV_STATE_USER_1);
    switch (state) {
    case 0:
        lv_obj_add_state(arrow, LV_STATE_DISABLED);
        lv_obj_add_state(label, LV_STATE_DISABLED);
        break;
    case 1:
        lv_obj_clear_state(arrow, LV_STATE_DISABLED);
        lv_obj_clear_state(label, LV_STATE_DISABLED);
        break;
    case 2:
        lv_obj_add_state(arrow, LV_STATE_USER_1);
        lv_obj_add_state(label, LV_STATE_USER_1);
    }
}

void EnableBack(unsigned char on)
{
    if (buttonBack != NULL) {
        if (on != 0) {
            lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(buttonBack, LV_STATE_DISABLED);
        }
    }
}

static void EnableStart(unsigned char on)
{
    if (buttonStart != NULL) {
        if (on != 0) {
            lv_obj_clear_state(buttonStart, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(buttonStart, LV_STATE_DISABLED);
        }
    }
}

static void CheckStart(int state)
{
    if (buttonStart != NULL) {
        if ((unsigned int)state > 1) {
            lv_obj_add_state(buttonStart, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(buttonStart, LV_STATE_CHECKED);
        }
    }
}

void EnablePullOut(int on)
{
    if (imageArrow4 != NULL) {
        if (on != 0) {
            lv_obj_clear_state(imageArrow4, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(imageArrow4, LV_STATE_DISABLED);
        }
    }
    if (labelPullOut != NULL) {
        if (on != 0) {
            lv_obj_clear_state(labelPullOut, LV_STATE_DISABLED);
        } else {
            lv_obj_add_state(labelPullOut, LV_STATE_DISABLED);
        }
    }
}

static void ShowProgress(int stage)
{
    EnableStart(1);
    CheckStart(1);
    ShowStage(1, 0);
    ShowStage(2, 0);
    ShowStage(3, 0);
    ShowStage(4, 0);
    if (imageState != NULL) {
        lv_obj_add_flag(imageState, LV_OBJ_FLAG_HIDDEN);
    }
    char picture[256] = {0};
    switch (stage) {
    case 0:
        break;
    case 1:
        CheckStart(2);
        ShowStage(1, 1);
        if (imageState != NULL) {
            snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_clean_nozzle_heating.png");
            lv_img_set_src(imageState, picture);
            lv_obj_clear_flag(imageState, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 2:
        CheckStart(2);
        EnableStart(0);
        ShowStage(1, 2);
        ShowStage(2, 1);
        break;
    case 3:
        CheckStart(2);
        ShowStage(1, 2);
        ShowStage(2, 2);
        ShowStage(3, 1);
        if (imageState != NULL) {
            snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_clean_nozzle_cooling.png");
            lv_img_set_src(imageState, picture);
            lv_obj_clear_flag(imageState, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 4:
        CheckStart(2);
        ShowStage(1, 2);
        ShowStage(2, 2);
        ShowStage(3, 2);
        ShowStage(4, 1);
        break;
    case 5:
        CheckStart(0);
        ShowStage(1, 2);
        ShowStage(2, 2);
        ShowStage(3, 2);
        ShowStage(4, 2);
    default:
        break;
    }
}

void MachineCleanNozzleShowFilament(bool empty)
{
    if (panelPage == NULL) {
        return;
    }
    if (!empty) {
        return;
    }
    if (stepsDone == 31) {
        ShowProgress(5);
        ShowTestResult(TEST_CLEAN_NOZZLE, TEST_PASSED);
        SaveTestResult(TEST_CLEAN_NOZZLE, TEST_PASSED);
        stepsDone = 0;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCleanNozzle.c:916", "-----end clean_testted_step : %d",
                 stepsDone);
        if (buttonBack != NULL) {
            lv_event_send(buttonBack, LV_EVENT_CLICKED, (void *)2);
        }
    }
}
