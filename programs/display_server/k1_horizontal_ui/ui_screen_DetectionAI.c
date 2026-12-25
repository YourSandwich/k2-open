/* The camera checks on a page of their own: spaghetti, first layer, pressure advance, flow. Nothing creates the page, so it is never shown.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_DetectionAI.c (0x14e704-0x1544e4), 1:1 reference. GPLv3. */
#include "ui_screen_DetectionAI.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Widgets.h"

static lv_obj_t *ui_screen_DetectionAI;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *buttonMove;
static lv_obj_t *buttonFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *buttonService;
static lv_obj_t *panelContent;
static lv_obj_t *panelBox;
static lv_obj_t *labelTitle;
static lv_obj_t *panelTitleLine;
static lv_obj_t *panelList;
static lv_obj_t *panelDetection;
static lv_obj_t *labelDetection;
static lv_obj_t *switchDetection;
static lv_obj_t *labelDetectionHint;
static lv_obj_t *labelSharing;
static lv_obj_t *panelSensitivity;
static lv_obj_t *labelSensitivity;
static lv_obj_t *imageSensitivityArrow;
static lv_obj_t *labelSensitivityNow;
static lv_obj_t *checkboxPause;
static lv_obj_t *panelPressureAdvance;
static lv_obj_t *labelPressureAdvance;
static lv_obj_t *labelPressureAdvanceHint;
static lv_obj_t *switchPressureAdvance;
static lv_obj_t *panelFirstLayer;
static lv_obj_t *labelFirstLayer;
static lv_obj_t *switchFirstLayer;
static lv_obj_t *panelFlowRatio;
static lv_obj_t *labelFlowRatio;
static lv_obj_t *switchFlowRatio;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static void *unused1[4] __attribute__((unused));
static lv_obj_t *panelSharing;
static lv_obj_t *labelSharingTitle;
static lv_obj_t *imageWarning;
static lv_obj_t *labelSharingOK;
static lv_obj_t *labelSharingText;

static void BackPressed(lv_event_t *e);
static void AskAboutSharing(lv_obj_t *parent, const char *text, const char *buttonText);
static void ui_event_sharingQuestion(lv_event_t *e);
static void OpenSharing(void);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        BackPressed(e);
    }
}

static void ui_event_switchDetection(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.modelCamera == 0) {
            ShowMsgbox(textNoCameraDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            if (lv_obj_has_state(switchDetection, LV_STATE_CHECKED)) {
                lv_obj_clear_state(switchDetection, LV_STATE_CHECKED);
            }
            CmdSetAiSwitch(0);
            return;
        }
        bool on = lv_obj_has_state(switchDetection, LV_STATE_CHECKED);
        CmdSetAiSwitch(on);
        if (on) {
            AskAboutSharing(ui_screen_DetectionAI, textYouCanSharePhotosToHelp[GetLanguage()], textOK_2[GetLanguage()]);
            HideSideBar();
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:127", "---------ai detection flag %d", on);
    }
}

static void ui_event_switchFirstLayer(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.laserState == 0) {
            ShowMsgbox(textAILiDARNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            if (lv_obj_has_state(switchFirstLayer, LV_STATE_CHECKED)) {
                lv_obj_clear_state(switchFirstLayer, LV_STATE_CHECKED);
            }
            CmdSetAiFirstLayer(0);
            return;
        }
        bool on = lv_obj_has_state(switchFirstLayer, LV_STATE_CHECKED);
        CmdSetAiFirstLayer(on);
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:148", "---------first layer detection flag %d", on);
    }
}

static void ui_event_switchPressureAdvance(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        bool on = lv_obj_has_state(switchPressureAdvance, LV_STATE_CHECKED);
        CmdSetAiFlowCheck(on);
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:169", "---------flowcalibration detection flag %d", on);
    }
}

static void ui_event_switchFlowRatio(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        bool on = lv_obj_has_state(switchFlowRatio, LV_STATE_CHECKED);
        CmdSetAiFlowCalibration(on);
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:190", "---------flowpercentcalibration detection flag %d",
                 on);
    }
}

static void ui_event_checkboxPause(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.modelCamera == 0) {
            ShowMsgbox(textNoCameraDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            if (lv_obj_has_state(checkboxPause, LV_STATE_CHECKED)) {
                lv_obj_clear_state(checkboxPause, LV_STATE_CHECKED);
            }
            CmdSetAiPausePrint(0);
            return;
        }
        if (lv_obj_has_state(checkboxPause, LV_STATE_CHECKED)) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:213", "AI pause print mode open");
            CmdSetAiPausePrint(1);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:218", "AI pause print mode close");
        CmdSetAiPausePrint(0);
    }
}

static void ui_event_screen_DetectionAI(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:228", "load the AI page");
        GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "s");
        GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "5");
        GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "a");
        GetPrinterItem(UI_GET_AI_CONTROL_PARA, 2, "1");
        switch (deviceModel) {
        case 1004:
            if (isModel1008) {
                lv_obj_add_flag(labelFirstLayer, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(switchFirstLayer, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(checkboxPause, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(labelPressureAdvance, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(switchPressureAdvance, LV_OBJ_FLAG_HIDDEN);
            }
            break;
        default:
            break;
        }
    }
}

static void ui_event_panelSensitivity(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:264", "AI mode change");
        DetectionAIShowHelp(aiState.flowSwitch);
        HideSideBar();
    }
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == buttonHome) {
            ChangePage(PAGE_PRINT_HOME);
        }
        if (target == buttonMove) {
            ChangePage(PAGE_AXIS_MOVE);
        }
        if (target == buttonFiles) {
            ChangePage(PAGE_FILE_MANAGE);
        }
        if (target == imageSettings) {
            ChangePage(PAGE_SETTINGS);
        }
        if (target == buttonService) {
            ChangePage(PAGE_CUSTOMER_SERVICE);
        }
    }
}

void ui_screen_DetectionAI_screen_init(void)
{
    ui_screen_DetectionAI = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_DetectionAI, LV_OBJ_FLAG_SCROLLABLE);
    panelNavigation = lv_obj_create(ui_screen_DetectionAI);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(panelNavigation, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonHome = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonHome, 80);
    lv_obj_set_height(buttonHome, 96);
    lv_obj_set_x(buttonHome, -22);
    lv_obj_set_y(buttonHome, -22);
    lv_obj_add_flag(buttonHome, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonHome, &ui_img_shared_80x96_3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonHome, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonHome, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHome, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHome, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonHome, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonMove = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonMove, 80);
    lv_obj_set_height(buttonMove, 96);
    lv_obj_set_x(buttonMove, -22);
    lv_obj_set_y(buttonMove, 74);
    lv_obj_add_flag(buttonMove, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonMove, &ui_img_shared_80x96_5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonMove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonMove, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonMove, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonMove, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonFiles = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonFiles, 80);
    lv_obj_set_height(buttonFiles, 96);
    lv_obj_set_x(buttonFiles, -22);
    lv_obj_set_y(buttonFiles, 170);
    lv_obj_add_flag(buttonFiles, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonFiles, &ui_img_shared_80x96_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonFiles, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonFiles, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonFiles, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonFiles, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonFiles, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, LV_SIZE_CONTENT);
    lv_obj_set_x(imageSettings, -22);
    lv_obj_set_y(imageSettings, 266);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    buttonService = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonService, 80);
    lv_obj_set_height(buttonService, 96);
    lv_obj_set_x(buttonService, -22);
    lv_obj_set_y(buttonService, 362);
    lv_obj_add_flag(buttonService, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonService, &ui_img_shared_80x96_7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonService, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonService, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonService, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonService, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    panelContent = lv_obj_create(ui_screen_DetectionAI);
    lv_obj_set_width(panelContent, 720);
    lv_obj_set_height(panelContent, 480);
    lv_obj_set_x(panelContent, 80);
    lv_obj_set_y(panelContent, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBox = lv_obj_create(panelContent);
    lv_obj_set_width(panelBox, 696);
    lv_obj_set_height(panelBox, 456);
    lv_obj_set_x(panelBox, -10);
    lv_obj_set_y(panelBox, -10);
    lv_obj_clear_flag(panelBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBox, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBox, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBox, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(panelBox);
    lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTitle, 25);
    lv_obj_set_y(labelTitle, 25);
    lv_label_set_text(labelTitle, textAIFunction[GetLanguage()]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTitleLine = lv_obj_create(panelBox);
    lv_obj_set_width(panelTitleLine, 665);
    lv_obj_set_height(panelTitleLine, 1);
    lv_obj_set_x(panelTitleLine, 15);
    lv_obj_set_y(panelTitleLine, 67);
    lv_obj_clear_flag(panelTitleLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTitleLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTitleLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTitleLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTitleLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelList = lv_obj_create(panelBox);
    lv_obj_set_width(panelList, 665);
    lv_obj_set_height(panelList, 280);
    lv_obj_align_to(panelList, panelTitleLine, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 16);
    lv_obj_set_style_radius(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelList, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelList, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelList, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelList, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    panelDetection = lv_obj_create(panelList);
    lv_obj_set_width(panelDetection, 634);
    lv_obj_set_height(panelDetection, 200);
    lv_obj_align_to(panelDetection, panelList, LV_ALIGN_TOP_LEFT, 10, 0);
    lv_obj_clear_flag(panelDetection, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelDetection, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelDetection, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelDetection, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelDetection, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelDetection, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelDetection, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDetection = lv_label_create(panelDetection);
    lv_obj_set_width(labelDetection, LV_SIZE_CONTENT);
    lv_obj_set_height(labelDetection, LV_SIZE_CONTENT);
    lv_obj_set_x(labelDetection, 0);
    lv_obj_set_y(labelDetection, 17);
    lv_label_set_recolor(labelDetection, 1);
    lv_label_set_text(labelDetection, textAIBasedDetection[GetLanguage()]);
    lv_obj_set_style_text_color(labelDetection, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDetection, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDetection, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    switchDetection = lv_switch_create(panelDetection);
    lv_obj_set_width(switchDetection, 74);
    lv_obj_set_height(switchDetection, 36);
    lv_obj_align(switchDetection, LV_ALIGN_TOP_RIGHT, 0, 5);
    lv_obj_add_flag(switchDetection, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchDetection, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchDetection, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchDetection, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchDetection, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchDetection, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchDetection, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchDetection, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchDetection, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchDetection, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchDetection, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    labelDetectionHint = lv_label_create(panelDetection);
    lv_obj_set_width(labelDetectionHint, 623);
    lv_obj_set_height(labelDetectionHint, LV_SIZE_CONTENT);
    lv_obj_set_x(labelDetectionHint, 25);
    lv_obj_set_y(labelDetectionHint, 60);
    lv_label_set_text(labelDetectionHint, "打印过程中可以通过AI检测打印中的异常情况.");
    lv_obj_set_style_text_color(labelDetectionHint, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDetectionHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDetectionHint, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSharing = lv_label_create(panelDetection);
    lv_obj_set_width(labelSharing, 623);
    lv_obj_set_height(labelSharing, LV_SIZE_CONTENT);
    lv_obj_align_to(labelSharing, labelDetectionHint, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_label_set_text(labelSharing, textPhotoSharingIsActive[GetLanguage()]);
    lv_obj_set_style_text_color(labelSharing, lv_color_hex(0xCAA850), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSharing, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSharing, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSensitivity = lv_obj_create(panelDetection);
    lv_obj_set_width(panelSensitivity, 609);
    lv_obj_set_height(panelSensitivity, 39);
    lv_obj_align_to(panelSensitivity, labelSharing, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_clear_flag(panelSensitivity, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelSensitivity, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSensitivity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSensitivity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelSensitivity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSensitivity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelSensitivity, LV_OBJ_FLAG_CLICKABLE);
    labelSensitivity = lv_label_create(panelSensitivity);
    lv_obj_set_width(labelSensitivity, 500);
    lv_obj_set_height(labelSensitivity, 24);
    lv_obj_set_x(labelSensitivity, 0);
    lv_obj_set_y(labelSensitivity, 0);
    lv_obj_set_align(labelSensitivity, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelSensitivity, textSensitivity[GetLanguage()]);
    lv_obj_set_style_text_color(labelSensitivity, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSensitivity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSensitivity, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelSensitivity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSensitivityArrow = lv_img_create(panelSensitivity);
    lv_img_set_src(imageSensitivityArrow, &ui_img_shared_14x28);
    lv_obj_set_width(imageSensitivityArrow, 14);
    lv_obj_set_height(imageSensitivityArrow, 28);
    lv_obj_set_x(imageSensitivityArrow, 0);
    lv_obj_set_y(imageSensitivityArrow, 0);
    lv_obj_set_align(imageSensitivityArrow, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageSensitivityArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSensitivityArrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageSensitivityArrow, LV_OBJ_FLAG_CLICKABLE);
    labelSensitivityNow = lv_label_create(panelSensitivity);
    lv_obj_set_width(labelSensitivityNow, 500);
    lv_obj_set_height(labelSensitivityNow, 24);
    lv_obj_align_to(labelSensitivityNow, imageSensitivityArrow, LV_ALIGN_OUT_LEFT_MID, -10, -3);
    lv_label_set_text(labelSensitivityNow, textNormal_1[GetLanguage()]);
    lv_obj_set_style_text_color(labelSensitivityNow, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSensitivityNow, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSensitivityNow, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelSensitivityNow, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSensitivityNow, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    checkboxPause = lv_checkbox_create(panelDetection);
    lv_checkbox_set_text(checkboxPause, textPausePrintingUponErrors[GetLanguage()]);
    lv_obj_set_width(checkboxPause, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxPause, LV_SIZE_CONTENT);
    lv_obj_align_to(checkboxPause, panelSensitivity, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_add_flag(checkboxPause, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxPause, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxPause, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxPause, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxPause, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxPause, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxPause, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkboxPause, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxPause, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxPause, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxPause, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxPause, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxPause, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxPause, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxPause, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(checkboxPause, 10);
    panelFirstLayer = lv_obj_create(panelList);
    lv_obj_set_width(panelFirstLayer, 634);
    lv_obj_set_height(panelFirstLayer, 80);
    lv_obj_align_to(panelFirstLayer, panelSensitivity, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
    lv_obj_clear_flag(panelFirstLayer, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFirstLayer, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelFirstLayer, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelFirstLayer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelFirstLayer, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFirstLayer, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFirstLayer, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFirstLayer, LV_OBJ_FLAG_HIDDEN);
    labelFirstLayer = lv_label_create(panelFirstLayer);
    lv_obj_set_width(labelFirstLayer, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFirstLayer, LV_SIZE_CONTENT);
    lv_obj_align_to(labelFirstLayer, panelFirstLayer, LV_ALIGN_TOP_LEFT, 0, 5);
    lv_label_set_text(labelFirstLayer, textFirstLayerDetection[GetLanguage()]);
    lv_obj_set_style_text_color(labelFirstLayer, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFirstLayer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFirstLayer, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    switchFirstLayer = lv_switch_create(panelFirstLayer);
    lv_obj_set_width(switchFirstLayer, 74);
    lv_obj_set_height(switchFirstLayer, 36);
    lv_obj_align_to(switchFirstLayer, panelFirstLayer, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(switchFirstLayer, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchFirstLayer, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchFirstLayer, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchFirstLayer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchFirstLayer, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchFirstLayer, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchFirstLayer, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchFirstLayer, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchFirstLayer, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchFirstLayer, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchFirstLayer, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    if (deviceModel != 1014 && deviceModel != 1015 && deviceModel != 1017) {
        panelPressureAdvance = lv_obj_create(panelList);
        lv_obj_set_width(panelPressureAdvance, 634);
        lv_obj_set_height(panelPressureAdvance, 80);
        lv_obj_align_to(panelPressureAdvance, panelFirstLayer, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
        lv_obj_clear_flag(panelPressureAdvance, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panelPressureAdvance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panelPressureAdvance, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(panelPressureAdvance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panelPressureAdvance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panelPressureAdvance, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panelPressureAdvance, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        labelPressureAdvance = lv_label_create(panelPressureAdvance);
        lv_obj_set_width(labelPressureAdvance, LV_SIZE_CONTENT);
        lv_obj_set_height(labelPressureAdvance, LV_SIZE_CONTENT);
        lv_obj_align_to(labelPressureAdvance, panelPressureAdvance, LV_ALIGN_TOP_LEFT, 0, 5);
        lv_label_set_text(labelPressureAdvance, textAutoPressureAdvance[GetLanguage()]);
        lv_obj_set_style_text_color(labelPressureAdvance, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelPressureAdvance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelPressureAdvance, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelPressureAdvanceHint = lv_label_create(panelPressureAdvance);
        lv_obj_set_width(labelPressureAdvanceHint, LV_SIZE_CONTENT);
        lv_obj_set_height(labelPressureAdvanceHint, LV_SIZE_CONTENT);
        lv_obj_align_to(labelPressureAdvanceHint, labelPressureAdvance, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);
        lv_label_set_text(labelPressureAdvanceHint, "");
        lv_obj_set_style_text_color(labelPressureAdvanceHint, lv_color_hex(0xFFD158), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelPressureAdvanceHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelPressureAdvanceHint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(labelPressureAdvanceHint, LV_OBJ_FLAG_HIDDEN);
        switchPressureAdvance = lv_switch_create(panelPressureAdvance);
        lv_obj_set_width(switchPressureAdvance, 76);
        lv_obj_set_height(switchPressureAdvance, 36);
        lv_obj_align(switchPressureAdvance, LV_ALIGN_TOP_RIGHT, 0, 5);
        lv_obj_add_flag(switchPressureAdvance, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(switchPressureAdvance, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchPressureAdvance, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(switchPressureAdvance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchPressureAdvance, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(switchPressureAdvance, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(switchPressureAdvance, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(switchPressureAdvance, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_radius(switchPressureAdvance, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchPressureAdvance, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(switchPressureAdvance, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchPressureAdvance, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(switchPressureAdvance, 255, LV_PART_KNOB | LV_STATE_CHECKED);
        panelFlowRatio = lv_obj_create(panelList);
        lv_obj_set_width(panelFlowRatio, 634);
        lv_obj_set_height(panelFlowRatio, 80);
        lv_obj_align_to(panelFlowRatio, panelPressureAdvance, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
        lv_obj_clear_flag(panelFlowRatio, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panelFlowRatio, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panelFlowRatio, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(panelFlowRatio, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panelFlowRatio, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panelFlowRatio, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panelFlowRatio, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        labelFlowRatio = lv_label_create(panelFlowRatio);
        lv_obj_set_width(labelFlowRatio, LV_SIZE_CONTENT);
        lv_obj_set_height(labelFlowRatio, LV_SIZE_CONTENT);
        lv_obj_align_to(labelFlowRatio, panelFlowRatio, LV_ALIGN_TOP_LEFT, 0, 5);
        lv_label_set_text(labelFlowRatio, textFlowRatioCalibration[GetLanguage()]);
        lv_obj_set_style_text_color(labelFlowRatio, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelFlowRatio, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelFlowRatio, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        switchFlowRatio = lv_switch_create(panelFlowRatio);
        lv_obj_set_width(switchFlowRatio, 76);
        lv_obj_set_height(switchFlowRatio, 36);
        lv_obj_align(switchFlowRatio, LV_ALIGN_TOP_RIGHT, 0, 5);
        lv_obj_add_flag(switchFlowRatio, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(switchFlowRatio, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchFlowRatio, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(switchFlowRatio, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchFlowRatio, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(switchFlowRatio, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(switchFlowRatio, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(switchFlowRatio, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_radius(switchFlowRatio, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchFlowRatio, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(switchFlowRatio, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(switchFlowRatio, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(switchFlowRatio, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    }
    buttonBack = lv_btn_create(panelBox);
    lv_obj_set_width(buttonBack, 116);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_set_x(buttonBack, 560);
    lv_obj_set_y(buttonBack, 381);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBack = lv_label_create(buttonBack);
    lv_obj_set_width(labelBack, 116);
    lv_obj_set_height(labelBack, 30);
    lv_obj_set_align(labelBack, LV_ALIGN_CENTER);
    lv_label_set_text(labelBack, textBack[GetLanguage()]);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchDetection, ui_event_switchDetection, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchFirstLayer, ui_event_switchFirstLayer, LV_EVENT_ALL, NULL);
    if (switchPressureAdvance != NULL) {
        lv_obj_add_event_cb(switchPressureAdvance, ui_event_switchPressureAdvance, LV_EVENT_ALL, NULL);
    }
    if (switchFlowRatio != NULL) {
        lv_obj_add_event_cb(switchFlowRatio, ui_event_switchFlowRatio, LV_EVENT_ALL, NULL);
    }
    lv_obj_add_event_cb(checkboxPause, ui_event_checkboxPause, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_DetectionAI, ui_event_screen_DetectionAI, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelSensitivity, ui_event_panelSensitivity, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonHome, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonMove, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFiles, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageSettings, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_navigation, LV_EVENT_ALL, NULL);
}

void DetectionAILoad(void)
{
    if (ui_screen_DetectionAI == NULL) {
        return;
    }
    lv_disp_load_scr(ui_screen_DetectionAI);
}

static void BackPressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_CAMERA_SETTINGS);
}

void DetectionAIShowSwitch(bool on)
{
    if (ui_screen_DetectionAI == NULL) {
        return;
    }
    if (on) {
        if (!lv_obj_has_state(switchFirstLayer, LV_STATE_CHECKED)) {
            lv_obj_add_state(switchFirstLayer, LV_STATE_CHECKED);
        }
    } else if (lv_obj_has_state(switchFirstLayer, LV_STATE_CHECKED)) {
        lv_obj_clear_state(switchFirstLayer, LV_STATE_CHECKED);
    }
}

void DetectionAIShowPausePrint(bool on)
{
    (void)on;
    if (ui_screen_DetectionAI == NULL) {
        return;
    }
}

void DetectionAIShowDetection(char on)
{
    (void)on;
}

static void PlaceDetection(void)
{
    if (labelDetectionHint != NULL) {
        lv_obj_update_layout(labelDetectionHint);
    }
    if (labelSharing != NULL) {
        lv_obj_update_layout(labelSharing);
    }
    if (panelSensitivity != NULL) {
        lv_obj_update_layout(panelSensitivity);
    }
    if (checkboxPause != NULL) {
        lv_obj_update_layout(checkboxPause);
    }
    int gap = 10;
    lv_obj_align_to(labelSharing, labelDetectionHint, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    if (lv_obj_has_flag(labelSharing, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_align_to(panelSensitivity, labelDetectionHint, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    } else {
        lv_obj_align_to(panelSensitivity, labelSharing, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    }
    lv_obj_align_to(checkboxPause, panelSensitivity, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    int y = 0;
    int height = 0;
    y = lv_obj_get_y(labelDetectionHint);
    height = lv_obj_get_height(labelDetectionHint);
    int bottom = gap + (y + height);
    if (labelSharing != NULL && !lv_obj_has_flag(labelSharing, LV_OBJ_FLAG_HIDDEN)) {
        bottom += lv_obj_get_height(labelSharing) + gap;
    }
    bottom += lv_obj_get_height(panelSensitivity) + gap;
    bottom += lv_obj_get_height(checkboxPause) + gap;
    lv_obj_set_height(panelDetection, bottom);
}

static void PlacePressureAdvance(void)
{
    if (labelPressureAdvance == NULL || panelPressureAdvance == NULL) {
        return;
    }
    if (labelPressureAdvance != NULL) {
        lv_obj_update_layout(labelPressureAdvance);
    }
    if (labelSharing != NULL) {
        lv_obj_update_layout(labelSharing);
    }
    int gap = 10;
    int y = 0;
    int height = 0;
    y = lv_obj_get_y(labelPressureAdvance);
    height = lv_obj_get_height(labelPressureAdvance);
    int bottom = gap + (y + height);
    if (labelPressureAdvanceHint != NULL && !lv_obj_has_flag(labelPressureAdvanceHint, LV_OBJ_FLAG_HIDDEN)) {
        bottom += lv_obj_get_height(labelPressureAdvanceHint) + gap;
    }
    lv_obj_set_height(panelPressureAdvance, bottom);
}

static void PlaceFlowRatio(void)
{
    if (labelFlowRatio == NULL || panelFlowRatio == NULL) {
        return;
    }
    if (labelFlowRatio != NULL) {
        lv_obj_update_layout(labelFlowRatio);
    }
    int gap = 10;
    int y = 0;
    int height = 0;
    y = lv_obj_get_y(labelFlowRatio);
    height = lv_obj_get_height(labelFlowRatio);
    int bottom = gap + (y + height);
    lv_obj_set_height(panelFlowRatio, bottom);
}

static void PlaceList(void)
{
    if (panelPressureAdvance == NULL || panelFlowRatio == NULL || panelDetection == NULL) {
        return;
    }
    if (panelDetection != NULL) {
        lv_obj_update_layout(panelDetection);
    }
    if (panelPressureAdvance != NULL) {
        lv_obj_update_layout(panelPressureAdvance);
    }
    lv_obj_align_to(panelPressureAdvance, panelDetection, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 15);
    lv_obj_align_to(panelFlowRatio, panelPressureAdvance, LV_ALIGN_OUT_BOTTOM_MID, 0, 15);
}

void DetectionAIShowLanguage(void)
{
    if (ui_screen_DetectionAI == NULL) {
        return;
    }
    unsigned char language = GetLanguage();
    if (labelTitle != NULL) {
        lv_label_set_text(labelTitle, textAIFunction[language]);
    }
    if (labelDetection != NULL) {
        lv_label_set_text(labelDetection, textAIBasedDetection[language]);
    }
    if (labelDetectionHint != NULL) {
        lv_label_set_text(labelDetectionHint, textAIBasedFailureDetectionDuringPrinting[language]);
    }
    if (labelSharing != NULL) {
        lv_label_set_text(labelSharing, textPhotoSharingIsActive[language]);
    }
    if (labelFirstLayer != NULL) {
        lv_label_set_text(labelFirstLayer, textFirstLayerDetection[language]);
    }
    if (labelBack != NULL) {
        lv_label_set_text(labelBack, textBack[language]);
    }
    if (checkboxPause != NULL) {
        lv_checkbox_set_text(checkboxPause, textPausePrintingUponErrors[language]);
    }
    if (labelPressureAdvance != NULL) {
        lv_label_set_text(labelPressureAdvance, textAutoPressureAdvance[language]);
    }
    if (labelSensitivity != NULL) {
        lv_label_set_text(labelSensitivity, textSensitivity[language]);
    }
    if (labelFlowRatio != NULL) {
        lv_label_set_text(labelFlowRatio, textFlowRatioCalibration[language]);
    }
    PlaceDetection();
    PlacePressureAdvance();
    PlaceFlowRatio();
    PlaceList();
}

static void ui_event_sensitivity(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    void *choice = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *panel = lv_obj_get_parent(target);
        logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:1035", "----- aiModeChangeHandle");
        ShowSideBar();
        if (strcmp(choice, "1") == 0) {
            lv_obj_set_style_border_color(target, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(lv_obj_get_child(panel, 3), lv_color_hex(0x646768),
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
            SetPrinterItem(UI_SET_AI_CONTROL_PARA, 3, "61");
        } else if (strcmp(choice, "2") == 0) {
            lv_obj_set_style_border_color(target, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(lv_obj_get_child(panel, 1), lv_color_hex(0x646768),
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
            SetPrinterItem(UI_SET_AI_CONTROL_PARA, 3, "62");
        } else {
            lv_obj_del(target);
            return;
        }
        lv_obj_del(lv_obj_get_parent(panel));
    }
}

void DetectionAIShowHelp(int what)
{
    unsigned char language = GetLanguage();
    lv_obj_t *back = lv_obj_create(lv_scr_act());
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *box = lv_obj_create(back);
    lv_obj_set_width(box, 418);
    lv_obj_set_height(box, 420);
    lv_obj_align(box, LV_ALIGN_TOP_MID, 0, 20);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(box, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(box, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(box);
    lv_obj_set_width(title, LV_SIZE_CONTENT);
    lv_obj_set_height(title, 38);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 11);
    lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL);
    lv_label_set_text(title, textSensitivity[language]);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *buttonNormal = lv_btn_create(box);
    lv_obj_set_width(buttonNormal, 340);
    lv_obj_set_height(buttonNormal, 67);
    lv_obj_align(buttonNormal, LV_ALIGN_TOP_MID, 0, 67);
    lv_obj_add_flag(buttonNormal, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonNormal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonNormal, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNormal, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNormal, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonNormal, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonNormal, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonNormal, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonNormal, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelNormal = lv_label_create(buttonNormal);
    lv_obj_set_width(labelNormal, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNormal, LV_SIZE_CONTENT);
    lv_obj_set_align(labelNormal, LV_ALIGN_CENTER);
    lv_label_set_text(labelNormal, textNormal_1[language]);
    lv_obj_set_style_text_color(labelNormal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNormal, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNormal, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *hintNormal = lv_label_create(box);
    lv_obj_align(hintNormal, LV_ALIGN_TOP_MID, 0, 143);
    lv_obj_set_width(hintNormal, 344);
    lv_obj_set_height(hintNormal, LV_SIZE_CONTENT);
    lv_label_set_text(hintNormal, textToDetectMajorIssues[language]);
    lv_obj_set_style_text_color(hintNormal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(hintNormal, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(hintNormal, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(hintNormal, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *buttonPro = lv_btn_create(box);
    lv_obj_set_width(buttonPro, 340);
    lv_obj_set_height(buttonPro, 67);
    lv_obj_align(buttonPro, LV_ALIGN_TOP_MID, 0, 240);
    lv_obj_add_flag(buttonPro, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPro, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPro, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPro, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPro, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPro, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPro, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonPro, lv_color_hex(0x646768), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonPro, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelPro = lv_label_create(buttonPro);
    lv_obj_set_width(labelPro, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPro, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPro, LV_ALIGN_CENTER);
    lv_label_set_text(labelPro, textPro[language]);
    lv_obj_set_style_text_color(labelPro, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPro, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPro, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *hintPro = lv_label_create(box);
    lv_obj_align(hintPro, LV_ALIGN_TOP_MID, 0, 319);
    lv_obj_set_width(hintPro, 400);
    lv_obj_set_height(hintPro, LV_SIZE_CONTENT);
    lv_label_set_text(hintPro, textToDetectMinorIssues[language]);
    lv_obj_set_style_text_color(hintPro, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(hintPro, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(hintPro, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(hintPro, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonNormal, ui_event_sensitivity, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(buttonPro, ui_event_sensitivity, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(back, ui_event_sensitivity, LV_EVENT_ALL, "3");
    if (what == 1) {
        lv_obj_set_style_border_color(buttonNormal, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(buttonPro, lv_color_hex(0x646768), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (what == 2) {
        lv_obj_set_style_border_color(buttonNormal, lv_color_hex(0x646768), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(buttonPro, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:1183", "create AImode change msgbox success");
}

static void AskAboutSharing(lv_obj_t *parent, const char *text, const char *buttonText)
{
    unsigned char language = GetLanguage();
    lv_obj_t *back = lv_obj_create(parent);
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *box = lv_obj_create(back);
    lv_obj_set_width(box, 418);
    lv_obj_set_height(box, 300);
    lv_obj_set_x(box, 191);
    lv_obj_set_y(box, 79);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(box, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(box, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(box);
    lv_obj_set_width(title, 300);
    lv_obj_set_height(title, LV_SIZE_CONTENT);
    lv_obj_set_x(title, 0);
    lv_obj_set_y(title, 20);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(title, LV_LABEL_LONG_SCROLL);
    lv_label_set_text(title, textTips[language]);
    lv_obj_set_style_text_color(title, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *line = lv_obj_create(box);
    lv_obj_set_width(line, 400);
    lv_obj_set_height(line, LV_SIZE_CONTENT);
    lv_obj_set_x(line, 10);
    lv_obj_set_y(line, 60);
    lv_obj_set_align(line, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(line, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(line, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(line, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *checkbox = lv_checkbox_create(line);
    lv_obj_set_width(checkbox, LV_SIZE_CONTENT);
    lv_obj_set_height(checkbox, LV_SIZE_CONTENT);
    lv_checkbox_set_text(checkbox, "");
    lv_obj_set_x(checkbox, 10);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(checkbox, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkbox, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkbox, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(checkbox, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_t *labelLine = lv_label_create(line);
    lv_label_set_recolor(labelLine, 1);
    lv_obj_set_width(labelLine, 337);
    lv_obj_set_height(labelLine, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelLine, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelLine, text);
    lv_obj_set_style_text_color(labelLine, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLine, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLine, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelLine, checkbox, LV_ALIGN_OUT_RIGHT_TOP, 6, 0);
    lv_obj_t *button = lv_btn_create(box);
    lv_obj_set_width(button, 146);
    lv_obj_set_height(button, 60);
    lv_obj_set_y(button, 220);
    lv_obj_set_align(button, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelButton = lv_label_create(button);
    lv_obj_set_width(labelButton, LV_SIZE_CONTENT);
    lv_obj_set_height(labelButton, LV_SIZE_CONTENT);
    lv_obj_set_align(labelButton, LV_ALIGN_CENTER);
    lv_label_set_text(labelButton, buttonText);
    lv_obj_set_style_text_color(labelButton, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelButton, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(button, ui_event_sharingQuestion, LV_EVENT_ALL, back);
    lv_obj_add_event_cb(line, ui_event_sharingQuestion, LV_EVENT_ALL, back);
    logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:1299", "msgbox create success");
}

static void ui_event_sharingQuestion(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *back = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        int children = lv_obj_get_child_cnt(back);
        lv_obj_t *box = lv_obj_get_child(back, children - 1);
        if (target == lv_obj_get_child(box, 1)) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:1312", "enter the share content page");
            OpenSharing();
            HideSideBar();
        } else if (target == lv_obj_get_child(box, 2)) {
            if (lv_obj_has_state(lv_obj_get_child(lv_obj_get_child(box, 1), 0), LV_STATE_CHECKED)) {
                CmdSetDataCollect(1);
            } else {
                CmdSetDataCollect(0);
            }
            logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:1323", "close the msgbox,the state:%d",
                     lv_obj_has_state(lv_obj_get_child(box, 1), LV_STATE_CHECKED));
            lv_obj_del(back);
            logcImpl(1, "k1_horizontal_ui/ui_screen_DetectionAI.c:1325", "----- Msgbox_event_handler");
            ShowSideBar();
        }
    }
}

static void ui_event_sharing(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *choice = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (strcmp(choice, "1") == 0) {
            if (panelSharing != NULL) {
                lv_obj_add_flag(panelSharing, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelSharingText != NULL) {
                lv_label_set_text(labelSharingText, "");
            }
        }
    }
}

static void CreateSharing(void)
{
    unsigned char language = GetLanguage();
    panelSharing = lv_obj_create(lv_scr_act());
    if (panelSharing == NULL) {
        return;
    }
    lv_obj_set_width(panelSharing, 800);
    lv_obj_set_height(panelSharing, 480);
    lv_obj_clear_flag(panelSharing, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSharing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSharing, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSharing, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSharing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSharing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(panelSharing);
    if (title == NULL) {
        lv_obj_del(panelSharing);
        panelSharing = NULL;
        return;
    }
    lv_obj_set_width(title, LV_SIZE_CONTENT);
    lv_obj_set_height(title, 34);
    lv_obj_set_x(title, 10);
    lv_obj_set_y(title, 20);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID);
    lv_label_set_text(title, textWarning[language]);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *warning = lv_img_create(panelSharing);
    if (warning == NULL) {
        lv_obj_del(panelSharing);
        panelSharing = NULL;
        return;
    }
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_warn.png");
    lv_img_set_src(warning, path);
    lv_obj_set_width(warning, LV_SIZE_CONTENT);
    lv_obj_set_height(warning, LV_SIZE_CONTENT);
    lv_obj_align_to(warning, title, LV_ALIGN_OUT_LEFT_MID, 0, 5);
    lv_obj_add_flag(warning, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(warning, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *button = lv_btn_create(panelSharing);
    if (button == NULL) {
        lv_obj_del(panelSharing);
        panelSharing = NULL;
        return;
    }
    lv_obj_set_width(button, 146);
    lv_obj_set_height(button, 60);
    lv_obj_align(button, LV_ALIGN_TOP_MID, 0, 400);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelOK = lv_label_create(button);
    if (labelOK == NULL) {
        lv_obj_del(panelSharing);
        panelSharing = NULL;
        return;
    }
    lv_obj_set_width(labelOK, LV_SIZE_CONTENT);
    lv_obj_set_height(labelOK, LV_SIZE_CONTENT);
    lv_obj_set_align(labelOK, LV_ALIGN_CENTER);
    lv_label_set_text(labelOK, textOK_2[language]);
    lv_obj_set_style_text_color(labelOK, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOK, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *box = lv_obj_create(panelSharing);
    if (box == NULL) {
        lv_obj_del(panelSharing);
        panelSharing = NULL;
        return;
    }
    lv_obj_set_width(box, 687);
    lv_obj_set_height(box, 289);
    lv_obj_set_x(box, 0);
    lv_obj_set_y(box, 96);
    lv_obj_set_align(box, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(box, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(box, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *textLabel = lv_label_create(box);
    if (textLabel == NULL) {
        lv_obj_del(panelSharing);
        panelSharing = NULL;
        return;
    }
    lv_obj_add_flag(textLabel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_width(textLabel, 687);
    lv_obj_set_height(textLabel, LV_SIZE_CONTENT);
    lv_label_set_long_mode(textLabel, LV_LABEL_LONG_WRAP);
    lv_label_set_text(textLabel, "");
    lv_obj_set_style_text_color(textLabel, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(textLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(textLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(textLabel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *shade = lv_img_create(panelSharing);
    if (shade == NULL) {
        lv_obj_del(panelSharing);
        panelSharing = NULL;
        return;
    }
    lv_img_set_src(shade, &ui_img_shared_800x126);
    lv_obj_set_width(shade, LV_SIZE_CONTENT);
    lv_obj_set_height(shade, LV_SIZE_CONTENT);
    lv_obj_set_x(shade, 0);
    lv_obj_set_y(shade, 270);
    lv_obj_set_align(shade, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(shade, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(shade, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(button, ui_event_sharing, LV_EVENT_ALL, "1");
    labelSharingTitle = title;
    imageWarning = warning;
    labelSharingOK = labelOK;
    labelSharingText = textLabel;
    lv_obj_add_flag(panelSharing, LV_OBJ_FLAG_HIDDEN);
}

static void ShowSharingText(lv_timer_t *timer)
{
    (void)timer;
    if (labelSharingText != NULL) {
        lv_label_set_text(labelSharingText, textUserExperienceImprovementProgramShenzhenCreality[GetLanguage()]);
    }
}

static void OpenSharing(void)
{
    if (panelSharing == NULL) {
        CreateSharing();
    }
    lv_obj_clear_flag(panelSharing, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_parent(panelSharing, lv_scr_act());
    unsigned char language = GetLanguage();
    if (labelSharingTitle != NULL) {
        lv_label_set_text(labelSharingTitle, textWarning[language]);
        if (imageWarning != NULL) {
            lv_obj_align_to(imageWarning, labelSharingTitle, LV_ALIGN_OUT_LEFT_MID, 0, 5);
        }
    }
    if (labelSharingOK != NULL) {
        lv_label_set_text(labelSharingOK, textOK_2[language]);
    }
    if (labelSharingText != NULL) {
        char text[640] = {0};
        memcpy(text, textUserExperienceImprovementProgramShenzhenCreality[language], 639);
        lv_label_set_text(labelSharingText, text);
        lv_timer_t *timer = lv_timer_create(ShowSharingText, 60, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}
