/* k1_horizontal_ui/ui_Screen_MachineBeltMdl.c of display-server 1.1.8.0 (0x8fd8c-0x958b4). GPLv3. This page homes the axes and moves the belt motors. */
#include "ui_Screen_MachineBeltMdl.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_Widgets.h"

static lv_obj_t *panelPage;
static lv_obj_t *unused1;
static lv_obj_t *unused2;
static lv_obj_t *panelBar;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *buttonBack;
static lv_obj_t *panelLeftState;
static lv_obj_t *labelLeftState;
static lv_obj_t *panelRightState;
static lv_obj_t *labelRightState;
static lv_obj_t *labelRightTension;
static lv_obj_t *labelLeftTension;
static lv_obj_t *labelLast;
static lv_obj_t *panelNote;
static lv_obj_t *labelNoteTitle;
static lv_obj_t *labelNote1;
static lv_obj_t *labelNote2;
static lv_obj_t *imageNote;
static lv_obj_t *panelRight;
static lv_obj_t *buttonRightStart;
static lv_obj_t *imageRightInstall;
static lv_obj_t *labelRightInstall;
static lv_obj_t *buttonRightAdjust;
static lv_obj_t *imageRightRemove;
static lv_obj_t *labelRightRemove;
static lv_obj_t *buttonRightEnd;
static lv_obj_t *panelLeft;
static lv_obj_t *buttonLeftStart;
static lv_obj_t *imageLeftInstall;
static lv_obj_t *labelLeftInstall;
static lv_obj_t *buttonLeftAdjust;
static lv_obj_t *imageLeftRemove;
static lv_obj_t *labelLeftRemove;
static lv_obj_t *buttonLeftEnd;
static lv_obj_t *panelLine;
static unsigned char rightSteps;
static unsigned char leftSteps;
static unsigned char rightPassed;
static unsigned char leftPassed;
static bool isFailed;
static bool isHoming;

static void AskRightRemove(void);
static void AskLeftRemove(void);
static void TightenRight(lv_timer_t *timer);
static void TightenLeft(lv_timer_t *timer);
static void ShowRightStep(int step);
static void ShowLeftStep(int step);
static void ReadLastState(void);
static void ForgetPage(void);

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

static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous, lv_coord_t width)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, width, 59);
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
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT,
                                 LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_USER_1);
    return button;
}

void EndRightAdjust(int unused)
{
    (void)unused;
    AskRightRemove();
}

void EndLeftAdjust(int unused)
{
    (void)unused;
    AskLeftRemove();
}

void AdjustRight(void)
{
    PlayTouchTone(1);
    char text[120] = {0};
    snprintf(text, sizeof(text), "%s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdlx DIR=2 TEN=160",
             "BELT_MDL_INFO MDL_NAME=mdlx");
    SendGcode(text);
    rightSteps |= 4;
    ShowMsgbox("校准中...", NULL, 2000, lv_scr_act());
    SetMsgboxClosed(AskRightRemove);
    CloseSelftestMsgbox();
}

void AdjustLeft(void)
{
    PlayTouchTone(1);
    char text[120] = {0};
    snprintf(text, sizeof(text), "%s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdly DIR=2 TEN=160",
             "BELT_MDL_INFO MDL_NAME=mdly");
    SendGcode(text);
    leftSteps |= 4;
    ShowMsgbox("校准中...", NULL, 2000, lv_scr_act());
    SetMsgboxClosed(AskLeftRemove);
    CloseSelftestMsgbox();
}

void CloseQuestion(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void AskRightInstall(void)
{
    ShowRightStep(3);
}

static void AskLeftInstall(void)
{
    ShowLeftStep(3);
}

static void AskRightRemove(void)
{
    ShowRightStep(5);
}

static void AskLeftRemove(void)
{
    ShowLeftStep(5);
}

static void EndRightStartLeft(void)
{
    ShowRightStep(7);
    ShowLeftStep(1);
}

static void ui_event_page(lv_event_t *e)
{
    char text[120] = {0};
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        unsigned short which = (int)lv_event_get_user_data(e);
        switch (which) {
        case '1':
            snprintf(text, sizeof(text), "M84\n %s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdlx DIR=0",
                     "BELT_MDL_INFO MDL_NAME=mdlx");
            SendGcode(text);
            ShowRightStep(2);
            rightSteps |= 1;
            break;
        case '2': {
            snprintf(text, sizeof(text), "M84\n %s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdlx DIR=0",
                     "BELT_MDL_INFO MDL_NAME=mdlx");
            SendGcode(text);
            ShowRightStep(2);
            rightSteps |= 1;
            lv_timer_t *timer = lv_timer_create(TightenRight, 1000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            ShowMsgbox("开始中...", NULL, 4000, lv_scr_act());
            SetMsgboxClosed(AskRightInstall);
            break;
        }
        case '3': {
            MsgboxAction actions[2] = {CloseQuestion, AdjustRight};
            ShowSelftestMsgbox("温馨提示", "请确认是否已正确安装治具", "未安装", "已安装", actions);
        } break;
        case '7':
            snprintf(text, sizeof(text), "M84\n %s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdlx DIR=0",
                     "BELT_MDL_INFO MDL_NAME=mdlx");
            SendGcode(text);
            rightSteps |= 8;
            ShowMsgbox("结束中...", NULL, 2000, lv_scr_act());
            SetMsgboxClosed(EndRightStartLeft);
            break;
        case '4':
            snprintf(text, sizeof(text), "M84\n %s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdly DIR=0",
                     "BELT_MDL_INFO MDL_NAME=mdly");
            SendGcode(text);
            ShowLeftStep(2);
            leftSteps |= 1;
            break;
        case '5': {
            snprintf(text, sizeof(text), "M84\n %s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdly DIR=0",
                     "BELT_MDL_INFO MDL_NAME=mdly");
            SendGcode(text);
            ShowLeftStep(2);
            leftSteps |= 1;
            lv_timer_t *timer = lv_timer_create(TightenLeft, 1000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            ShowMsgbox("开始中...", NULL, 4000, lv_scr_act());
            SetMsgboxClosed(AskLeftInstall);
            break;
        }
        case '6': {
            MsgboxAction actions[2] = {CloseQuestion, AdjustLeft};
            ShowSelftestMsgbox("温馨提示", "请确认是否已正确安装治具", "未安装", "已安装", actions);
        } break;
        case '8':
            snprintf(text, sizeof(text), "M84\n %s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdly DIR=0",
                     "BELT_MDL_INFO MDL_NAME=mdly");
            SendGcode(text);
            ShowLeftStep(7);
            leftSteps |= 8;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:398", "-----------finish belt test");
            ShowMsgbox("结束中...", NULL, 2000, lv_scr_act());
            break;
        case 'Q':
            if (panelPage != NULL) {
                lv_obj_del(panelPage);
                panelPage = NULL;
                ForgetPage();
                rightSteps = 0;
                leftSteps = 0;
                rightPassed = 0;
                leftPassed = 0;
                isHoming = 0;
                if (isFailed) {
                    ShowTestResult(TEST_BELTS, TEST_FAILED);
                    SaveTestResult(TEST_BELTS, TEST_FAILED);
                    isFailed = 0;
                }
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:419", "ui_machine_belt_mdl finished\n");
            }
            break;
        default:
            break;
        }
    }
}

void ui_event_nothing1(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
}

void ui_event_nothing2(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
}

void ui_machine_belt_mdl_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:455", "ui_machine_belt_mdl_init\n");
    rightSteps = 0;
    leftSteps = 0;
    rightPassed = 0;
    leftPassed = 0;
    isFailed = 0;
    char text[256] = {0};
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
    panelLeftState = lv_obj_create(panelBar);
    lv_obj_set_size(panelLeftState, 130, 50);
    lv_obj_align_to(panelLeftState, panelBar, LV_ALIGN_TOP_RIGHT, -20, 4);
    lv_obj_set_style_radius(panelLeftState, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelLeftState, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLeftState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelLeftState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelLeftState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelLeftState, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLeftState, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLeftState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLeftState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelLeftState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    char state[40] = {0};
    snprintf(state, sizeof(state), "Y: %s", textTestPassed);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:532", "belt y result btn text %s", state);
    labelLeftState = CreateTestLabel(panelLeftState, state, lv_font24.font, lv_color_white(), 9, panelLeftState, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:535", "belt y result btn real text %s",
             lv_label_get_text(labelLeftState));
    panelRightState = lv_obj_create(panelBar);
    lv_obj_set_size(panelRightState, 130, 50);
    lv_obj_align_to(panelRightState, panelLeftState, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    lv_obj_set_style_radius(panelRightState, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelRightState, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRightState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelRightState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelRightState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRightState, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelRightState, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelRightState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRightState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRightState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(state, sizeof(state), "X: %s", textTestFailed);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:553", "belt x result btn text %s", state);
    labelRightState = CreateTestLabel(panelRightState, state, lv_font24.font, lv_color_white(), 9, panelRightState, 0,
                                      0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:556", "belt x result btn real text %s",
             lv_label_get_text(labelRightState));
    lv_obj_add_flag(panelRightState, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelLeftState, LV_OBJ_FLAG_HIDDEN);
    buttonTab = CreateTab(panelBar, buttonBack, 196);
    labelTab = CreateLabelAt(buttonTab, "皮带张紧校准", lv_font25.font, lv_color_hex(0x17CC5F), LV_ALIGN_CENTER,
                             buttonTab, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:570", "belt setting btn real text %s",
             lv_label_get_text(labelTab));
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_clear_flag(buttonTab, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, -23);
    int w2 = 800 - lv_obj_get_width(buttonBack) - lv_obj_get_width(buttonTab);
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
    panelBar = lv_obj_create(panelPage);
    lv_obj_set_size(panelBar, 800, 40);
    lv_obj_set_style_bg_color(panelBar, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(panelBar, panelPage, LV_ALIGN_TOP_MID, 0, 79);
    lv_obj_clear_flag(panelBar, LV_OBJ_FLAG_SCROLLABLE);
    labelLeftTension = lv_label_create(panelBar);
    lv_label_set_text(labelLeftTension, "L轴皮带张紧值: ");
    lv_obj_set_size(labelLeftTension, 350, 32);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:613", "belt y tension value real text %s",
             lv_label_get_text(labelLeftTension));
    lv_obj_set_style_text_font(labelLeftTension, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLeftTension, lv_color_hex(0xE2E3E3), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelLeftTension, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLeftTension, 0);
    lv_label_set_recolor(labelLeftTension, 1);
    lv_obj_set_style_text_align(labelLeftTension, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLeftTension, 1);
    labelRightTension = lv_label_create(panelBar);
    lv_label_set_text(labelRightTension, "R轴皮带张紧值: ");
    lv_obj_set_size(labelRightTension, 350, 32);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:626", "belt x tension value real text %s",
             lv_label_get_text(labelRightTension));
    lv_obj_set_style_text_font(labelRightTension, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRightTension, lv_color_hex(0xE2E3E3), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelRightTension, labelLeftTension, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    lv_label_set_recolor(labelRightTension, 1);
    lv_obj_set_style_text_align(labelRightTension, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelRightTension, 1);
    panelNote = lv_obj_create(panelPage);
    lv_obj_set_size(panelNote, 784, 206);
    lv_obj_align_to(panelNote, panelBar, LV_ALIGN_OUT_BOTTOM_MID, 0, 8);
    lv_obj_clear_flag(panelNote, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNote, lv_color_hex(0x333538), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNote, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelNote, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNote, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNote, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNote, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNote, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNote, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNoteTitle = lv_label_create(panelNote);
    lv_label_set_recolor(labelNoteTitle, 1);
    lv_label_set_text(labelNoteTitle, "提示");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:653", "belt note ui_Label_BeltNoteTips real text %s",
             lv_label_get_text(labelNoteTitle));
    lv_obj_set_style_text_line_space(labelNoteTitle, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelNoteTitle, lv_color_hex(0x919399), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNoteTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNoteTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelNoteTitle, panelNote, LV_ALIGN_TOP_LEFT, 22, 12);
    labelNote1 = lv_label_create(panelNote);
    lv_label_set_recolor(labelNote1, 1);
    lv_label_set_text_fmt(labelNote1, "1.参照右图将治具安装在#FFDE5B %s#;", "丝杆的正上方");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:663", "belt note ui_Label_BeltNoteContent1 real text %s",
             lv_label_get_text(labelNote1));
    lv_obj_set_style_text_line_space(labelNote1, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelNote1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNote1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNote1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelNote1, panelNote, LV_ALIGN_TOP_LEFT, 22, 50);
    labelNote2 = lv_label_create(panelNote);
    lv_label_set_recolor(labelNote2, 1);
    lv_label_set_text(labelNote2, "2.安装治具后再点击“R轴校准”按钮。");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:673", "belt note ui_Label_BeltNoteContent2 real text %s",
             lv_label_get_text(labelNote2));
    lv_obj_set_style_text_line_space(labelNote2, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelNote2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNote2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNote2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelNote2, panelNote, LV_ALIGN_TOP_LEFT, 22, 80);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "belt_init.png");
    imageNote = lv_img_create(panelNote);
    lv_img_set_src(imageNote, text);
    lv_obj_set_width(imageNote, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNote, LV_SIZE_CONTENT);
    lv_obj_set_align(imageNote, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(imageNote, -15);
    lv_obj_add_flag(imageNote, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNote, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageNote, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageNote, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageNote, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageNote, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageNote, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    panelRight = lv_obj_create(panelPage);
    lv_obj_set_size(panelRight, 770, 52);
    lv_obj_align_to(panelRight, panelNote, LV_ALIGN_OUT_BOTTOM_MID, 0, 14);
    lv_obj_set_style_bg_color(panelRight, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonRightStart = lv_btn_create(panelRight);
    lv_obj_set_size(buttonRightStart, 120, 52);
    lv_obj_align_to(buttonRightStart, panelRight, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRightStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x00A3FF), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(buttonRightStart, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *label = lv_label_create(buttonRightStart);
    lv_label_set_text(label, "R轴开始");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:756", "belt x zero btn real text %s",
             lv_label_get_text(label));
    lv_obj_center(label);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "belt_dir.png");
    imageRightInstall = lv_img_create(panelRight);
    lv_img_set_src(imageRightInstall, text);
    lv_obj_set_width(imageRightInstall, LV_SIZE_CONTENT);
    lv_obj_set_height(imageRightInstall, LV_SIZE_CONTENT);
    lv_obj_align_to(imageRightInstall, buttonRightStart, LV_ALIGN_OUT_RIGHT_MID, 15, 5);
    lv_obj_add_flag(imageRightInstall, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageRightInstall, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageRightInstall, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageRightInstall, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageRightInstall, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageRightInstall, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageRightInstall, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelRightInstall = lv_label_create(panelRight);
    lv_label_set_text(labelRightInstall, "安装治具");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:778", "belt ui_Label_Belt_Right_Install real text %s",
             lv_label_get_text(labelRightInstall));
    lv_obj_set_size(labelRightInstall, 90, LV_SIZE_CONTENT);
    lv_obj_align_to(labelRightInstall, imageRightInstall, LV_ALIGN_OUT_TOP_MID, 0, -10);
    lv_obj_set_style_text_opa(labelRightInstall, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRightInstall, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRightInstall, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonRightAdjust = lv_btn_create(panelRight);
    lv_obj_set_size(buttonRightAdjust, 120, 52);
    lv_obj_align_to(buttonRightAdjust, panelRight, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(buttonRightAdjust, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRightAdjust, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRightAdjust, lv_color_hex(0x00A3FF), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(buttonRightAdjust, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    label = lv_label_create(buttonRightAdjust);
    lv_label_set_text(label, "R轴校准");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:796", "belt x zero btn real text %s",
             lv_label_get_text(label));
    lv_obj_center(label);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageRightRemove = lv_img_create(panelRight);
    lv_img_set_src(imageRightRemove, text);
    lv_obj_set_width(imageRightRemove, LV_SIZE_CONTENT);
    lv_obj_set_height(imageRightRemove, LV_SIZE_CONTENT);
    lv_obj_align_to(imageRightRemove, buttonRightAdjust, LV_ALIGN_OUT_RIGHT_MID, 15, 5);
    lv_obj_add_flag(imageRightRemove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageRightRemove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageRightRemove, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageRightRemove, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageRightRemove, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageRightRemove, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageRightRemove, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelRightRemove = lv_label_create(panelRight);
    lv_label_set_text(labelRightRemove, "卸载治具");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:817", "belt x install label real text %s",
             lv_label_get_text(labelRightRemove));
    lv_obj_set_size(labelRightRemove, 90, LV_SIZE_CONTENT);
    lv_obj_align_to(labelRightRemove, imageRightRemove, LV_ALIGN_OUT_TOP_MID, 0, -10);
    lv_obj_set_style_text_opa(labelRightRemove, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRightRemove, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRightRemove, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonRightEnd = lv_btn_create(panelRight);
    lv_obj_set_size(buttonRightEnd, 120, 52);
    lv_obj_align_to(buttonRightEnd, panelRight, LV_ALIGN_RIGHT_MID, -20, 0);
    lv_obj_set_style_bg_color(buttonRightEnd, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRightEnd, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRightEnd, lv_color_hex(0x00A3FF), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(buttonRightEnd, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelEnd = lv_label_create(buttonRightEnd);
    lv_label_set_text(labelEnd, "R轴结束");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:834", "belt x end btn real text %s",
             lv_label_get_text(labelEnd));
    lv_obj_center(labelEnd);
    lv_obj_set_style_text_opa(labelEnd, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelEnd, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelLeft = lv_obj_create(panelPage);
    lv_obj_set_size(panelLeft, 770, 52);
    lv_obj_align_to(panelLeft, panelRight, LV_ALIGN_OUT_BOTTOM_MID, 0, 14);
    lv_obj_set_style_bg_color(panelLeft, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonLeftStart = lv_btn_create(panelLeft);
    lv_obj_set_size(buttonLeftStart, 120, 52);
    lv_obj_align_to(buttonLeftStart, panelLeft, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLeftStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x00A3FF), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(buttonLeftStart, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    label = lv_label_create(buttonLeftStart);
    lv_label_set_text(label, "L轴开始");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1011", "belt x zero btn real text %s",
             lv_label_get_text(label));
    lv_obj_center(label);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "belt_dir.png");
    imageLeftInstall = lv_img_create(panelLeft);
    lv_img_set_src(imageLeftInstall, text);
    lv_obj_set_width(imageLeftInstall, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLeftInstall, LV_SIZE_CONTENT);
    lv_obj_align_to(imageLeftInstall, buttonLeftStart, LV_ALIGN_OUT_RIGHT_MID, 15, 5);
    lv_obj_add_flag(imageLeftInstall, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLeftInstall, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageLeftInstall, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageLeftInstall, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageLeftInstall, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageLeftInstall, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageLeftInstall, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelLeftInstall = lv_label_create(panelLeft);
    lv_label_set_text(labelLeftInstall, "安装治具");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1033", "belt ui_Label_Belt_Right_Install real text %s",
             lv_label_get_text(labelLeftInstall));
    lv_obj_set_size(labelLeftInstall, 90, LV_SIZE_CONTENT);
    lv_obj_align_to(labelLeftInstall, imageLeftInstall, LV_ALIGN_OUT_TOP_MID, 0, -10);
    lv_obj_set_style_text_opa(labelLeftInstall, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLeftInstall, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLeftInstall, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonLeftAdjust = lv_btn_create(panelLeft);
    lv_obj_set_size(buttonLeftAdjust, 120, 52);
    lv_obj_align_to(buttonLeftAdjust, panelLeft, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_color(buttonLeftAdjust, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLeftAdjust, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLeftAdjust, lv_color_hex(0x00A3FF), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(buttonLeftAdjust, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    label = lv_label_create(buttonLeftAdjust);
    lv_label_set_text(label, "L轴校准");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1050", "belt x zero btn real text %s",
             lv_label_get_text(label));
    lv_obj_center(label);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageLeftRemove = lv_img_create(panelLeft);
    lv_img_set_src(imageLeftRemove, text);
    lv_obj_set_width(imageLeftRemove, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLeftRemove, LV_SIZE_CONTENT);
    lv_obj_align_to(imageLeftRemove, buttonLeftAdjust, LV_ALIGN_OUT_RIGHT_MID, 15, 5);
    lv_obj_add_flag(imageLeftRemove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLeftRemove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageLeftRemove, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageLeftRemove, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageLeftRemove, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageLeftRemove, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageLeftRemove, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelLeftRemove = lv_label_create(panelLeft);
    lv_label_set_text(labelLeftRemove, "卸载治具");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1071", "belt x install label real text %s",
             lv_label_get_text(labelLeftRemove));
    lv_obj_set_size(labelLeftRemove, 90, LV_SIZE_CONTENT);
    lv_obj_align_to(labelLeftRemove, imageLeftRemove, LV_ALIGN_OUT_TOP_MID, 0, -10);
    lv_obj_set_style_text_opa(labelLeftRemove, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLeftRemove, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLeftRemove, lv_color_hex(0x00FF00), LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonLeftEnd = lv_btn_create(panelLeft);
    lv_obj_set_size(buttonLeftEnd, 120, 52);
    lv_obj_align_to(buttonLeftEnd, panelLeft, LV_ALIGN_RIGHT_MID, -20, 0);
    lv_obj_set_style_bg_color(buttonLeftEnd, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLeftEnd, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLeftEnd, lv_color_hex(0x00A3FF), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(buttonLeftEnd, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelEnd = lv_label_create(buttonLeftEnd);
    lv_label_set_text(labelEnd, "L轴结束");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1088", "belt x end btn real text %s",
             lv_label_get_text(labelEnd));
    lv_obj_center(labelEnd);
    lv_obj_set_style_text_opa(labelEnd, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelEnd, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonBack, ui_event_page, LV_EVENT_CLICKED, (void *)81);
    lv_obj_add_event_cb(buttonRightStart, ui_event_page, LV_EVENT_CLICKED, (void *)50);
    lv_obj_add_event_cb(buttonRightAdjust, ui_event_page, LV_EVENT_CLICKED, (void *)51);
    lv_obj_add_event_cb(buttonRightEnd, ui_event_page, LV_EVENT_CLICKED, (void *)55);
    lv_obj_add_event_cb(buttonLeftStart, ui_event_page, LV_EVENT_CLICKED, (void *)53);
    lv_obj_add_event_cb(buttonLeftAdjust, ui_event_page, LV_EVENT_CLICKED, (void *)54);
    lv_obj_add_event_cb(buttonLeftEnd, ui_event_page, LV_EVENT_CLICKED, (void *)56);
    if (GetDeviceState().homed.x == 0 || GetDeviceState().homed.y == 0) {
        CmdHome(1, 1, 1);
        isHoming = 1;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1263",
                 "-------belt test init home xy, homing flag : %d", isHoming);
    }
    if (GetDeviceState().homed.z == 0) {
        CmdHome(0, 0, 1);
        isHoming = 1;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1269",
                 "-------belt test init home z, homing flag : %d", isHoming);
    }
    SendGcode("BOX_MOVE_TO_SAFE_POS");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 1, "f");
    char gcode[120] = {0};
    snprintf(gcode, sizeof(gcode), "%s\n M400\n %s", "BELT_MDL_INFO MDL_NAME=mdlx", "BELT_MDL_INFO MDL_NAME=mdly");
    SendGcode(gcode);
    if (isHoming) {
        ShowLeftStep(0);
        ShowRightStep(0);
    } else {
        ShowLeftStep(0);
        ShowRightStep(1);
    }
    ReadLastState();
}

void MachineBeltMdlShowTension(const char *x, const char *y)
{
    if (panelPage == NULL) {
        return;
    }
    char unused1[200] __attribute__((unused)) = {0};
    char unused2[200] __attribute__((unused)) = {0};
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1299", "mdlx : %s, mdly : %s", x, y);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1300", "-----------belt_test_all X: %0x, Y: %0x",
             rightSteps, leftSteps);
    if (x != NULL && panelPage != NULL && labelRightTension != NULL) {
        if (rightSteps != 255) {
            lv_label_set_text_fmt(labelRightTension, "R轴皮带张紧值: #17CC5F %s #", x);
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1307",
                 "RefreshBeltMdlTension belt x tension value real text %s", lv_label_get_text(labelRightTension));
        int right = atoi(x);
        if (rightSteps == 7) {
            if (right <= 162 && right > 157) {
                rightPassed |= 1;
            }
        } else if (rightSteps == 15) {
            if (right <= 150 && right > 129) {
                rightPassed |= 2;
            }
            if (rightPassed == 3) {
                lv_label_set_text_fmt(labelRightTension, "R轴皮带张紧值: #108020 %s (通过) #", x);
            } else {
                lv_label_set_text_fmt(labelRightTension, "R轴皮带张紧值: #FF1030 %s (不通过) #", x);
            }
            rightSteps = 255;
        }
    }
    if (y != NULL && panelPage != NULL && labelLeftTension != NULL) {
        if (leftSteps != 255) {
            lv_label_set_text_fmt(labelLeftTension, "L轴皮带张紧值: #17CC5F %s #", y);
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1364",
                 "RefreshBeltMdlTension belt y tension value real text %s", lv_label_get_text(labelLeftTension));
        int left = atoi(y);
        if (leftSteps == 7) {
            if (left <= 162 && left > 157) {
                leftPassed |= 1;
            }
        } else if (leftSteps == 15) {
            if (left <= 150 && left > 129) {
                leftPassed |= 2;
            }
            if (rightPassed == 3) {
                lv_label_set_text_fmt(labelLeftTension, "L轴皮带张紧值: #108020 %s (通过) #", x);
            } else {
                lv_label_set_text_fmt(labelLeftTension, "L轴皮带张紧值: #FF1030 %s (不通过) #", y);
            }
            if (leftPassed == 3 && rightPassed == 3) {
                ShowTestResult(TEST_BELTS, TEST_PASSED);
                SaveTestResult(TEST_BELTS, TEST_PASSED);
            } else {
                ShowTestResult(TEST_BELTS, TEST_FAILED);
                SaveTestResult(TEST_BELTS, TEST_FAILED);
            }
            leftSteps = 255;
            if (buttonBack != NULL) {
                lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
            }
        }
    }
}

static void AllowRightAdjust(void)
{
    ShowRightStep(4);
}

static void AllowLeftAdjust(void)
{
    ShowLeftStep(4);
}

static void TightenRight(lv_timer_t *timer)
{
    (void)timer;
    char text[120] = {0};
    snprintf(text, sizeof(text), "%s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdlx DIR=1 TEN=140",
             "BELT_MDL_INFO MDL_NAME=mdlx");
    SendGcode(text);
    rightSteps |= 2;
}

void RightStarted(int unused)
{
    (void)unused;
    AskRightInstall();
}

static void RightInstallWaited(lv_timer_t *timer)
{
    (void)timer;
    AllowRightAdjust();
}

static void RightRemoveWaited(lv_timer_t *timer)
{
    (void)timer;
    ShowRightStep(6);
}

static void TightenLeft(lv_timer_t *timer)
{
    (void)timer;
    char text[120] = {0};
    snprintf(text, sizeof(text), "%s\n M400\n %s", "BELT_MDL_CALI MDL_NAME=mdly DIR=1 TEN=140",
             "BELT_MDL_INFO MDL_NAME=mdly");
    SendGcode(text);
    leftSteps |= 2;
}

void LeftStarted(int unused)
{
    (void)unused;
    AskLeftInstall();
}

static void LeftInstallWaited(lv_timer_t *timer)
{
    (void)timer;
    AllowLeftAdjust();
}

static void LeftRemoveWaited(lv_timer_t *timer)
{
    (void)timer;
    ShowLeftStep(6);
}

void RightHomed(int unused)
{
    (void)unused;
    ShowRightStep(1);
}

static void ShowRightStep(int step)
{
    if (panelPage == NULL) {
        return;
    }
    lv_obj_add_state(buttonRightStart, LV_STATE_DISABLED);
    lv_obj_add_state(buttonRightAdjust, LV_STATE_DISABLED);
    lv_obj_add_state(buttonRightEnd, LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRightAdjust, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRightEnd, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRightInstall, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRightRemove, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    switch (step) {
    case 1:
    case 2:
        lv_obj_clear_state(buttonRightStart, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (labelNote1 != NULL) {
            lv_label_set_text(labelNote1, "请点击下方“R轴开始”按钮进行校准。");
        }
        if (labelNote2 != NULL) {
            lv_obj_add_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "belt_init.png");
            lv_img_set_src(imageNote, text);
        }
        break;
    case 3: {
        lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (labelNote1 != NULL) {
            lv_label_set_text_fmt(labelNote1, "1.参照右图将治具安装在#FFDE5B %s#;", "丝杆的正上方");
        }
        if (labelNote2 != NULL) {
            lv_obj_clear_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelNote2, "2.安装治具后再点击“R轴校准”按钮。");
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "belt_install_right_tool.png");
            lv_img_set_src(imageNote, text);
        }
        lv_timer_t *timer = lv_timer_create(RightInstallWaited, 4000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        return;
    }
    case 4:
        lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_state(buttonRightAdjust, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(buttonRightAdjust, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        return;
    case 5: {
        lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonRightAdjust, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightRemove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (labelNote1 != NULL) {
            lv_label_set_text(labelNote1, "1.参照右图将治具取出;");
        }
        if (labelNote2 != NULL) {
            lv_obj_clear_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelNote2, "2.取出治具后再点击“R轴结束”按钮。");
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "belt_uninstall_right_tool.png");
            lv_img_set_src(imageNote, text);
        }
        lv_timer_t *timer = lv_timer_create(RightRemoveWaited, 4000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        return;
    }
    case 6:
        lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonRightAdjust, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_state(buttonRightEnd, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(buttonRightEnd, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightRemove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        return;
    case 7:
        lv_obj_set_style_bg_color(buttonRightStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonRightAdjust, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonRightEnd, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelRightRemove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        return;
    default:
        if (labelNote1 != NULL) {
            lv_label_set_text(labelNote1, "请点击下方“R轴开始”按钮进行校准。");
        }
        if (labelNote2 != NULL) {
            lv_obj_add_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "belt_init.png");
            lv_img_set_src(imageNote, text);
        }
        break;
    }
}

static void ShowLeftStep(int step)
{
    if (panelPage == NULL) {
        return;
    }
    lv_obj_add_state(buttonLeftStart, LV_STATE_DISABLED);
    lv_obj_add_state(buttonLeftAdjust, LV_STATE_DISABLED);
    lv_obj_add_state(buttonLeftEnd, LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLeftAdjust, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLeftEnd, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLeftInstall, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLeftRemove, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    switch (step) {
    case 1:
    case 2:
        lv_obj_clear_state(buttonLeftStart, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (labelNote1 != NULL) {
            lv_label_set_text(labelNote1, "请点击下方“L轴开始”按钮进行校准。");
        }
        if (labelNote2 != NULL) {
            lv_obj_add_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "belt_init.png");
            lv_img_set_src(imageNote, text);
        }
        break;
    case 3: {
        lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (labelNote1 != NULL) {
            lv_label_set_text_fmt(labelNote1, "1.参照右图将治具安装在#FFDE5B %s#;", "丝杆的正上方");
        }
        if (labelNote2 != NULL) {
            lv_obj_clear_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelNote2, "2.安装治具后再点击“L轴校准”按钮。");
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "belt_install_left_tool.png");
            lv_img_set_src(imageNote, text);
        }
        lv_timer_t *timer = lv_timer_create(LeftInstallWaited, 4000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        return;
    }
    case 4:
        lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_state(buttonLeftAdjust, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(buttonLeftAdjust, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        return;
    case 5: {
        lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonLeftAdjust, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftRemove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (labelNote1 != NULL) {
            lv_label_set_text(labelNote1, "1.参照右图将治具取出;");
        }
        if (labelNote2 != NULL) {
            lv_obj_clear_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelNote2, "2.取出治具后再点击“L轴结束”按钮。");
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "belt_uninstall_left_tool.png");
            lv_img_set_src(imageNote, text);
        }
        lv_timer_t *timer = lv_timer_create(LeftRemoveWaited, 4000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        return;
    }
    case 6:
        lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonLeftAdjust, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_state(buttonLeftEnd, LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(buttonLeftEnd, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftRemove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        return;
    case 7:
        lv_obj_set_style_bg_color(buttonLeftStart, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonLeftAdjust, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(buttonLeftEnd, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftInstall, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelLeftRemove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        return;
    default:
        if (labelNote1 != NULL) {
            lv_label_set_text(labelNote1, "请点击下方“L轴开始”按钮进行校准。");
        }
        if (labelNote2 != NULL) {
            lv_obj_add_flag(labelNote2, LV_OBJ_FLAG_HIDDEN);
        }
        if (imageNote != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "belt_init.png");
            lv_img_set_src(imageNote, text);
        }
        break;
    }
}

void SetFailed(void)
{
    isFailed = 1;
}

void MachineBeltMdlHomed(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltMdl.c:1886", "-------belt test home finished, homing flag : %d",
             isHoming);
    if (isHoming) {
        ShowRightStep(1);
        isHoming = 0;
    }
}

static void ShowLastState(unsigned int state)
{
    if (panelPage == NULL || labelLast == NULL) {
        return;
    }
    if (state == 1) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#108020 %s#", "通过");
    } else if (state == 2) {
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
        ShowLastState(0);
        return;
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineTestInfoPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *belt = json_object_object_get(root, "Belt");
        if (belt != NULL && json_object_is_type(belt, json_type_int)) {
            int state = json_object_get_int(belt);
            ShowLastState(state);
        } else {
            ShowLastState(0);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(0);
}

static void ForgetPage(void)
{
    panelPage = NULL;
    unused1 = NULL;
    unused2 = NULL;
    panelBar = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    buttonBack = NULL;
    panelLeftState = NULL;
    labelLeftState = NULL;
    panelRightState = NULL;
    labelRightState = NULL;
    labelRightTension = NULL;
    labelLeftTension = NULL;
    labelLast = NULL;
    panelNote = NULL;
    labelNoteTitle = NULL;
    labelNote1 = NULL;
    labelNote2 = NULL;
    imageNote = NULL;
    panelRight = NULL;
    buttonRightStart = NULL;
    imageRightInstall = NULL;
    labelRightInstall = NULL;
    buttonRightAdjust = NULL;
    imageRightRemove = NULL;
    labelRightRemove = NULL;
    buttonRightEnd = NULL;
    panelLeft = NULL;
    buttonLeftStart = NULL;
    imageLeftInstall = NULL;
    labelLeftInstall = NULL;
    buttonLeftAdjust = NULL;
    imageLeftRemove = NULL;
    labelLeftRemove = NULL;
    buttonLeftEnd = NULL;
    panelLine = NULL;
}
