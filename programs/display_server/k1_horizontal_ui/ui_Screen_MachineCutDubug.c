/* k1_horizontal_ui/ui_Screen_MachineCutDubug.c of display-server 1.1.8.0 (0x9f684-0xa255c). GPLv3. Moves, heats and cuts. */
#include "ui_Screen_MachineCutDubug.h"

#include <string.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui_screen_AxisMove.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_Widgets.h"

static bool isFirst = 1;
static double cutMax = -6.8;
static double cutMin = -9.5;
static lv_obj_t *panelPage;
static int pageWidth;
static int pageHeight;
static int barWidth;
static int barHeight;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonPass;
static lv_obj_t *labelPass;
static lv_obj_t *buttonFail;
static lv_obj_t *labelFail;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelLast;
static lv_obj_t *panelContent;
static lv_obj_t *labelState;
static lv_obj_t *buttonCalibrate;
static int runCount;
static lv_obj_t *buttonRun;
static lv_obj_t *labelButton;
static lv_obj_t *labelPosition;
static lv_obj_t *labelResult;
static lv_obj_t *panelRuns;
static lv_obj_t *labelRuns;
static lv_obj_t *runLabels[1];
static lv_obj_t *buttonRunAgain;
static void *unused1 __attribute__((unused));
static bool isCalibrating;
static void *unused2 __attribute__((unused));
static double cutPosition;

static void StyleButton(lv_obj_t *button);
static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y);
static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous);
static void ShowPart(int part);
static void ui_event_button(lv_event_t *e);
static void CheckCutPosition(double position);
static void ui_event_buttonPass(lv_event_t *e);
static void ui_event_buttonFail(lv_event_t *e);
static void ForgetPage(void);
static void ReadLastState(void);

static void ReadCutLimits(void)
{
    UpdataPara para = GetUpdataPara();
    cutMax = para.box.check_cut_pos_x_max;
    cutMin = para.box.check_cut_pos_x_min;
}

void ui_machine_cut_debug_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:113", "ui_machine_cut_debug_init\n");
    ReadCutLimits();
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
    buttonPass = lv_btn_create(panelBar);
    lv_obj_set_size(buttonPass, 130, 50);
    lv_obj_align_to(buttonPass, panelBar, LV_ALIGN_TOP_RIGHT, -20, 4);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonPass, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPass, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPass, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPass, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPass, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonPass, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonPass, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonPass, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonPass, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:185", "-----------cut debug pass btn : %s ",
             textTestPassed);
    labelPass = CreateTestLabel(buttonPass, textTestPassed, lv_font25.font, lv_color_white(), 9, buttonPass, 0, 0);
    buttonFail = lv_btn_create(panelBar);
    lv_obj_set_size(buttonFail, 130, 50);
    lv_obj_align_to(buttonFail, buttonPass, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonFail, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonFail, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonFail, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonFail, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonFail, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonFail, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonFail, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonFail, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonFail, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:203", "-----------cut debug fail button : %s ",
             textTestFailed);
    labelFail = CreateTestLabel(buttonFail, textTestFailed, lv_font25.font, lv_color_white(), 9, buttonFail, 0, 0);
    lv_obj_add_state(buttonFail, LV_STATE_DISABLED);
    lv_obj_add_state(buttonPass, LV_STATE_DISABLED);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(buttonPass, ui_event_buttonPass, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFail, ui_event_buttonFail, LV_EVENT_ALL, NULL);
    buttonTab = CreateTab(panelBar, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "切刀设置", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0, 0);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:222", "-----------cut setting button real text : %s ",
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
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, -23);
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
    labelState = lv_label_create(panelContent);
    lv_label_set_text(labelState, "请点击切刀校准按钮进行校准");
    lv_obj_set_style_align(labelState, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelState, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelState, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelState, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelState, LV_ALIGN_TOP_MID, 0, 52);
    buttonCalibrate = lv_btn_create(panelContent);
    lv_obj_set_size(buttonCalibrate, 140, 50);
    lv_obj_align_to(buttonCalibrate, panelContent, LV_ALIGN_BOTTOM_MID, 0, -20);
    StyleButton(buttonCalibrate);
    labelButton = CreateLabelAt(buttonCalibrate, "切刀校准", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                buttonCalibrate, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:274",
             "-----------cut bebug running button real text : %s ", lv_label_get_text(labelButton));
    labelPosition = CreateLabelAt(panelContent, "切刀X坐标:", lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID,
                                  panelContent, 0, 136);
    lv_label_set_recolor(labelPosition, 1);
    lv_obj_align(labelPosition, LV_ALIGN_TOP_MID, 0, 136);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:279", "-----------cut bebug x pos lebel real text : %s ",
             lv_label_get_text(labelPosition));
    labelResult = CreateLabelAt(panelContent, "结果:", lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID, panelContent,
                                0, 206);
    lv_label_set_recolor(labelResult, 1);
    lv_obj_align(labelResult, LV_ALIGN_TOP_MID, 0, 206);
    buttonRun = lv_btn_create(panelContent);
    lv_obj_set_size(buttonRun, 109, 50);
    lv_obj_align_to(buttonRun, panelContent, LV_ALIGN_BOTTOM_MID, -100, -20);
    StyleButton(buttonRun);
    labelButton = CreateLabelAt(buttonRun, "运行", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonRun, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:292", "-----------cut bebug running btn real text : %s ",
             lv_label_get_text(labelButton));
    lv_obj_add_flag(buttonRun, LV_OBJ_FLAG_HIDDEN);
    panelRuns = lv_obj_create(panelPage);
    lv_obj_set_width(panelRuns, 800);
    lv_obj_set_height(panelRuns, 410);
    lv_obj_set_align(panelRuns, LV_ALIGN_BOTTOM_MID);
    lv_obj_add_flag(panelRuns, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_color(panelRuns, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRuns, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRuns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRuns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelRuns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelRuns = lv_label_create(panelRuns);
    lv_label_set_text(labelRuns, "运行结果:");
    lv_obj_set_style_align(labelRuns, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelRuns, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRuns, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRuns, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRuns, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelRuns, LV_ALIGN_TOP_LEFT, 28, 26);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:317", "-----------cut result prompt real text : %s ",
             lv_label_get_text(labelRuns));
    for (int i = 0; i == 0; i++) {
        runLabels[i] = lv_label_create(panelRuns);
        lv_obj_set_style_text_line_space(runLabels[i], 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(runLabels[i], 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(runLabels[i], lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_recolor(runLabels[i], 1);
        lv_obj_align_to(runLabels[i], labelRuns, LV_ALIGN_OUT_BOTTOM_LEFT, 28, i * 60 + 30);
        lv_label_set_text(runLabels[i], "");
    }
    buttonRunAgain = lv_btn_create(panelRuns);
    lv_obj_set_size(buttonRunAgain, 109, 50);
    lv_obj_align_to(buttonRunAgain, panelRuns, LV_ALIGN_BOTTOM_MID, 0, -20);
    StyleButton(buttonRunAgain);
    labelButton = CreateLabelAt(buttonRunAgain, "再次运行", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                                buttonRunAgain, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:336", "-----------cut running retry btn real text : %s ",
             lv_label_get_text(labelButton));
    ShowPart(1);
    lv_obj_add_event_cb(buttonCalibrate, ui_event_button, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonRun, ui_event_button, LV_EVENT_ALL, (void *)1);
    lv_obj_add_event_cb(buttonRunAgain, ui_event_button, LV_EVENT_ALL, (void *)2);
    lv_obj_add_event_cb(buttonBack, ui_event_button, LV_EVENT_ALL, (void *)3);
    isFirst = 1;
    if (GetDeviceState().homed.x == 0 && GetDeviceState().homed.y == 0) {
        CmdHome(1, 1, 0);
    }
    if (GetDeviceState().homed.z == 0) {
        CmdHome(0, 0, 1);
    }
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 1, "j");
    ReadLastState();
}

static void StyleButton(lv_obj_t *button)
{
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_PRESSED);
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
    lv_obj_set_size(button, 145, 59);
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

lv_obj_t *CreateRow(lv_obj_t *parent, const lv_obj_t *label, const char *text, int width, lv_align_t align,
                    lv_coord_t x, lv_coord_t y)
{
    (void)width;
    label = CreateLabelAt(parent, text, lv_font25.font, lv_color_white(), align, parent, x, y);
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_size(panel, 95, 52);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(panel, label, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panel, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panel, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_BETWEEN);
    return panel;
}

static void ShowPart(int part)
{
    switch (part) {
    case 1:
        if (panelContent != NULL && panelRuns != NULL) {
            lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelRuns, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 2:
        if (panelContent != NULL && panelRuns != NULL) {
            lv_obj_clear_flag(panelRuns, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelContent, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    }
}

void ShowRunResult(int run, int good, char *text)
{
    int count = 1;
    if (run >= count) {
        return;
    }
    if (runLabels[run] == NULL) {
        return;
    }
    if (good != 0) {
        lv_label_set_text_fmt(runLabels[run], "#17cc5f ● #  %s", "Pass");
    } else {
        lv_label_set_text_fmt(runLabels[run], "#BD1F30 ● #  %s", text != NULL ? text : "");
    }
}

static void ui_event_button(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    int i __attribute__((unused)) = 0;
    char gcode[256] = {0};
    if (code == LV_EVENT_CLICKED) {
        char which = (int)lv_event_get_user_data(e);
        switch (which) {
        case 0:
            if (!IsFilamentSensorEmpty()) {
                ShowMsgbox("挤出机有耗材会影响切刀校准，请退出耗材后重试", NULL, 1000, lv_scr_act());
                return;
            }
            CheckCutPosition(cutPosition);
            isCalibrating = 1;
            SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 1, "h");
            lv_obj_add_state(buttonBack, LV_STATE_DISABLED);
            lv_obj_add_state(buttonCalibrate, LV_STATE_DISABLED);
            break;
        case 1:
            ShowPart(2);
            strcat(gcode, "BOX_CUT_MATERIAL");
            GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 1, "k");
            break;
        case 2:
            strcat(gcode, "BOX_CUT_MATERIAL");
            GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 1, "k");
            break;
        case 3:
            if (panelPage != NULL) {
                lv_obj_del(panelPage);
                panelPage = NULL;
                ForgetPage();
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:533", "ui_machine_cut_debug finished\n");
            }
            isCalibrating = 0;
            CmdSetHeaterTemp(0, 1);
            break;
        default:
            break;
        }
        SendGcode(gcode);
    }
}

void MachineCutDubugShowCalibration(unsigned char state)
{
    if (panelPage == NULL) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:548", "RefreshCutcalibrateState:%d\n", state);
    switch (state) {
    case 0:
        if (buttonBack != NULL) {
            lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
        }
        if (buttonCalibrate != NULL) {
            lv_obj_clear_state(buttonCalibrate, LV_STATE_DISABLED);
        }
        if (labelState != NULL) {
            lv_label_set_text(labelState, "切刀校准失败");
        }
        ShowTestResult(TEST_CUTTER, TEST_FAILED);
        SaveTestResult(TEST_CUTTER, TEST_FAILED);
        CheckCutPosition(cutPosition);
        break;
    case 1:
        if (buttonBack != NULL) {
            lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
        }
        if (buttonCalibrate != NULL) {
            lv_obj_clear_state(buttonCalibrate, LV_STATE_DISABLED);
        }
        if (labelState != NULL) {
            lv_label_set_text(labelState, "切刀校准完成");
        }
        CheckCutPosition(cutPosition);
        break;
    case 2:
        isCalibrating = 1;
        if (buttonBack != NULL) {
            lv_obj_add_state(buttonBack, LV_STATE_DISABLED);
        }
        if (buttonCalibrate != NULL) {
            lv_obj_add_state(buttonCalibrate, LV_STATE_DISABLED);
        }
        if (labelState != NULL) {
            lv_label_set_text(labelState, "切刀校准中...");
        }
        break;
    default:
        break;
    }
}

void MachineCutDubugShowPosition(double x)
{
    cutPosition = x;
    if (isFirst && panelPage != NULL && labelPosition != NULL) {
        lv_label_set_text_fmt(labelPosition, "切刀X坐标: %.1f (标准范围%.1f 到 %.1f)", cutPosition, cutMax, cutMin);
        isFirst = 0;
    }
}

static void CheckCutPosition(double position)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:589", "cut posX : %f", position);
    if (position >= cutMin && position <= cutMax) {
        if (isCalibrating) {
            ShowTestResult(TEST_CUTTER, TEST_PASSED);
            SaveTestResult(TEST_CUTTER, TEST_PASSED);
            isCalibrating = 0;
            if (labelPosition != NULL) {
                lv_label_set_text_fmt(labelPosition, "切刀X坐标: #17CC5F %.1f # (标准范围%.1f 到 %.1f)", position,
                                      cutMax, cutMin);
            }
            if (labelResult != NULL) {
                lv_label_set_text_fmt(labelResult, "结果: #17CC5F %s #", "通过");
            }
            if (buttonBack != NULL) {
                lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
            }
        } else if (labelPosition != NULL) {
            lv_label_set_text_fmt(labelPosition, "切刀X坐标: %.1f (标准范围%.1f 到 %.1f)", position, cutMax, cutMin);
        }
    } else if (isCalibrating) {
        ShowTestResult(TEST_CUTTER, TEST_FAILED);
        SaveTestResult(TEST_CUTTER, TEST_FAILED);
        isCalibrating = 0;
        if (labelPosition != NULL) {
            lv_label_set_text_fmt(labelPosition, "切刀X坐标: #BD1F30 %.1f # (标准范围%.1f 到 %.1f)", position, cutMax,
                                  cutMin);
        }
        if (labelResult != NULL) {
            lv_label_set_text_fmt(labelResult, "结果: #BD1F30 %s #", "不通过");
        }
        if (buttonBack != NULL) {
            lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
        }
    } else if (labelPosition != NULL) {
        lv_label_set_text_fmt(labelPosition, "切刀X坐标: %.1f (标准范围%.1f 到 %.1f)", position, cutMax, cutMin);
    }
}

void MachineCutDubugShowCutter(char active)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineCutDubug.c:644", "cut state isActive : %d", active);
    if (panelPage == NULL) {
        return;
    }
}

static void ui_event_buttonPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_CUTTER, TEST_PASSED);
        SaveTestResult(TEST_CUTTER, TEST_PASSED);
    }
}

static void ui_event_buttonFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_CUTTER, TEST_FAILED);
        SaveTestResult(TEST_CUTTER, TEST_FAILED);
    }
}

static void ForgetPage(void)
{
    panelPage = NULL;
    pageWidth = 0;
    pageHeight = 0;
    barWidth = 0;
    barHeight = 0;
    panelBar = NULL;
    buttonBack = NULL;
    buttonPass = NULL;
    labelPass = NULL;
    buttonFail = NULL;
    labelFail = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    panelLine = NULL;
    labelLast = NULL;
    panelContent = NULL;
    labelState = NULL;
    buttonCalibrate = NULL;
    runCount = 0;
    buttonRun = NULL;
    labelButton = NULL;
    labelPosition = NULL;
    labelResult = NULL;
    panelRuns = NULL;
    labelRuns = NULL;
    runLabels[0] = NULL;
    buttonRunAgain = NULL;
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
    lv_obj_clear_flag(labelLast, LV_OBJ_FLAG_HIDDEN);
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
        struct json_object *cutter = json_object_object_get(root, "Cutter");
        if (cutter != NULL && json_object_is_type(cutter, json_type_int)) {
            int state = json_object_get_int(cutter);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}
