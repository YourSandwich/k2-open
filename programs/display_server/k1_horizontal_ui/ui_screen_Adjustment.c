/* An older page for Z offset, speed and flow; nobody opens it. Its buttons would MOVE THE NOZZLE (Z offset) and change the speed of a running print.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_Adjustment.c (0x129c2c-0x12d26c), 1:1 reference. GPLv3. */
#include "ui_screen_Adjustment.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_numbers_keys.h"
#include "ui_screen_PrintHome.h"

static bool smallZStep = 1;
static int printFlow = 100;
static int printSpeed = 100;
static lv_obj_t *ui_screen_Adjustment;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *imageMove;
static lv_obj_t *buttonFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonService;
static lv_obj_t *panelTabs;
static lv_obj_t *panelAxisTemp;
static lv_obj_t *labelAxisTemp;
static lv_obj_t *panelFilament;
static lv_obj_t *labelFilament;
static lv_obj_t *panelCooling;
static lv_obj_t *labelCooling;
static lv_obj_t *panelCalibration;
static lv_obj_t *labelCalibration;
static lv_obj_t *panelContent;
static lv_obj_t *panelSpeed;
static void *unused1[4] __attribute__((unused));
static lv_obj_t *labelZOffset;
static void *unused2 __attribute__((unused));
static lv_obj_t *labelSpeed;
static void *unused3[2] __attribute__((unused));
static lv_obj_t *labelPrintSpeed;
static void *unused4[5] __attribute__((unused));
static lv_obj_t *labelPrintFlow;
static void *unused5[2] __attribute__((unused));
static lv_obj_t *panelModes;
static void *unused6 __attribute__((unused));
static lv_obj_t *switchSilent;
static lv_obj_t *checkboxSilent;
static lv_obj_t *checkboxNormal;
static float zOffset;
static char stepChoice;
static bool zOffsetKnown;
static bool printFlowKnown;
static bool printSpeedKnown;
static lv_timer_t *timerSave;

static void HomePressed(lv_event_t *e);
static void FilesPressed(lv_event_t *e);
static void SettingsPressed(lv_event_t *e);
static void ServicePressed(lv_event_t *e);
static void AxisTempPressed(lv_event_t *e);
static void FilamentPressed(lv_event_t *e);
static void CoolingPressed(lv_event_t *e);
static void SmallZStepPressed(lv_event_t *e);
static void LargeZStepPressed(lv_event_t *e);
static void ZUpPressed(lv_event_t *e);
static void ZDownPressed(lv_event_t *e);
static void Step1Pressed(lv_event_t *e);
static void Step5Pressed(lv_event_t *e);
static void Step10Pressed(lv_event_t *e);
static void Step25Pressed(lv_event_t *e);
static void ZOffsetPressed(lv_event_t *e);
static void PrintSpeedPressed(lv_event_t *e);
static void PrintFlowPressed(lv_event_t *e);
static void ShowZStep(void);
static void ShowStep(void);

static void ui_event_buttonHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        HomePressed(e);
    }
}

static void ui_event_buttonFiles(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        FilesPressed(e);
    }
}

static void ui_event_buttonSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        SettingsPressed(e);
    }
}

static void ui_event_buttonService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ServicePressed(e);
    }
}

void ui_event_smallZStep(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        SmallZStepPressed(e);
    }
}

void ui_event_largeZStep(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        LargeZStepPressed(e);
    }
}

static void ui_event_panelAxisTemp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AxisTempPressed(e);
    }
}

static void ui_event_panelFilament(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        FilamentPressed(e);
    }
}

static void ui_event_panelCooling(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        CoolingPressed(e);
    }
}

void ui_event_zUp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ZUpPressed(e);
    }
}

void ui_event_zDown(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ZDownPressed(e);
    }
}

void ui_event_step1(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        Step1Pressed(e);
    }
}

void ui_event_step5(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        Step5Pressed(e);
    }
}

void ui_event_step10(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        Step10Pressed(e);
    }
}

void ui_event_step25(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        Step25Pressed(e);
    }
}

void ui_event_zOffset(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ZOffsetPressed(e);
    }
}

void ui_event_printSpeed(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PrintSpeedPressed(e);
    }
}

void ui_event_printFlow(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PrintFlowPressed(e);
    }
}

void ui_event_switchSilent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (lv_obj_has_state(switchSilent, LV_STATE_CHECKED)) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_Adjustment.c:350", "open the silent mode");
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "l1");
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_screen_Adjustment.c:355", "close the silent mode");
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "l0");
        }
    }
}

static void ui_event_mode(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (target == checkboxSilent) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_Adjustment.c:369", "open the silent mode");
            lv_obj_add_state(checkboxSilent, LV_STATE_CHECKED);
            lv_obj_clear_state(checkboxNormal, LV_STATE_CHECKED);
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "l1");
        }
        if (target == checkboxNormal) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_Adjustment.c:376", "close the silent mode");
            lv_obj_clear_state(checkboxSilent, LV_STATE_CHECKED);
            lv_obj_add_state(checkboxNormal, LV_STATE_CHECKED);
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "l0");
        }
    }
}

void ui_screen_Adjustment_screen_init(void)
{
    unsigned char language = GetLanguage();
    LV_UNUSED(language);
    ui_screen_Adjustment = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_Adjustment, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_screen_Adjustment, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_screen_Adjustment, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_blend_mode(ui_screen_Adjustment, LV_BLEND_MODE_NORMAL, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNavigation = lv_obj_create(ui_screen_Adjustment);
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
    imageMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageMove, &ui_img_shared_80x96_6);
    lv_obj_set_width(imageMove, 80);
    lv_obj_set_height(imageMove, LV_SIZE_CONTENT);
    lv_obj_set_x(imageMove, -22);
    lv_obj_set_y(imageMove, 74);
    lv_obj_add_flag(imageMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageMove, LV_OBJ_FLAG_SCROLLABLE);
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
    buttonSettings = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonSettings, 80);
    lv_obj_set_height(buttonSettings, 96);
    lv_obj_set_x(buttonSettings, -22);
    lv_obj_set_y(buttonSettings, 266);
    lv_obj_add_flag(buttonSettings, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonSettings, &ui_img_shared_80x96_9, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonSettings, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonSettings, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonSettings, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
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
    panelTabs = lv_obj_create(ui_screen_Adjustment);
    lv_obj_set_width(panelTabs, 720);
    lv_obj_set_height(panelTabs, 52);
    lv_obj_set_x(panelTabs, 80);
    lv_obj_set_y(panelTabs, 0);
    lv_obj_clear_flag(panelTabs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTabs, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTabs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTabs, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelAxisTemp = lv_obj_create(panelTabs);
    lv_obj_set_width(panelAxisTemp, 240);
    lv_obj_set_height(panelAxisTemp, 46);
    lv_obj_set_x(panelAxisTemp, 1);
    lv_obj_set_y(panelAxisTemp, -18);
    lv_obj_clear_flag(panelAxisTemp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(panelAxisTemp, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelAxisTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelAxisTemp, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAxisTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelAxisTemp, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_side(panelAxisTemp, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelAxisTemp, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelAxisTemp, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelAxisTemp, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelAxisTemp, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(panelAxisTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelAxisTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelAxisTemp = lv_label_create(panelAxisTemp);
    lv_obj_set_width(labelAxisTemp, 240);
    lv_obj_set_height(labelAxisTemp, LV_SIZE_CONTENT);
    lv_obj_set_align(labelAxisTemp, LV_ALIGN_CENTER);
    lv_label_set_text(labelAxisTemp, textAxisTemp[GetLanguage()]);
    lv_obj_set_style_text_color(labelAxisTemp, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAxisTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelAxisTemp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAxisTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFilament = lv_obj_create(panelTabs);
    lv_obj_set_width(panelFilament, 200);
    lv_obj_set_height(panelFilament, 46);
    lv_obj_set_x(panelFilament, 242);
    lv_obj_set_y(panelFilament, -18);
    lv_obj_clear_flag(panelFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panelFilament, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(panelFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilament, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilament, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilament, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelFilament, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelFilament, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelFilament, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(panelFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFilament = lv_label_create(panelFilament);
    lv_obj_set_width(labelFilament, 200);
    lv_obj_set_height(labelFilament, LV_SIZE_CONTENT);
    lv_obj_set_align(labelFilament, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelFilament, LV_LABEL_LONG_SCROLL_CIRCULAR);
    if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
        deviceModel == 1017 || deviceModel == 1018) {
        lv_label_set_text(labelFilament, textFilament_1[GetLanguage()]);
    } else {
        lv_label_set_text(labelFilament, textExtrudeRetract[GetLanguage()]);
    }
    lv_obj_set_style_text_color(labelFilament, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFilament, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFilament, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCooling = lv_obj_create(panelTabs);
    lv_obj_set_width(panelCooling, 100);
    lv_obj_set_height(panelCooling, 46);
    lv_obj_set_x(panelCooling, 444);
    lv_obj_set_y(panelCooling, -18);
    lv_obj_clear_flag(panelCooling, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panelCooling, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(panelCooling, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelCooling, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCooling, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCooling, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCooling, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelCooling, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelCooling, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelCooling, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(panelCooling, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelCooling, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCooling = lv_label_create(panelCooling);
    lv_obj_set_width(labelCooling, 100);
    lv_obj_set_height(labelCooling, LV_SIZE_CONTENT);
    lv_obj_set_align(labelCooling, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelCooling, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelCooling, "冷却");
    lv_obj_set_style_text_color(labelCooling, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCooling, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCooling, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCooling, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCalibration = lv_obj_create(panelTabs);
    lv_obj_set_width(panelCalibration, 152);
    lv_obj_set_height(panelCalibration, 46);
    lv_obj_set_x(panelCalibration, 546);
    lv_obj_set_y(panelCalibration, -18);
    lv_obj_clear_flag(panelCalibration, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelCalibration, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelCalibration, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCalibration, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCalibration, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelCalibration, LV_OBJ_FLAG_HIDDEN);
    labelCalibration = lv_label_create(panelCalibration);
    lv_obj_set_width(labelCalibration, 152);
    lv_obj_set_height(labelCalibration, LV_SIZE_CONTENT);
    lv_obj_set_align(labelCalibration, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelCalibration, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelCalibration, textCalibration_2[GetLanguage()]);
    lv_obj_set_style_text_color(labelCalibration, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCalibration, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCalibration, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCalibration, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(ui_screen_Adjustment);
    lv_obj_set_width(panelContent, 720);
    lv_obj_set_height(panelContent, 430);
    lv_obj_set_x(panelContent, 80);
    lv_obj_set_y(panelContent, 50);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSpeed = lv_obj_create(panelContent);
    lv_obj_set_width(panelSpeed, 696);
    lv_obj_set_height(panelSpeed, 406);
    lv_obj_set_x(panelSpeed, -10);
    lv_obj_set_y(panelSpeed, -10);
    lv_obj_clear_flag(panelSpeed, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelSpeed, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSpeed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSpeed, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSpeed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelSpeed, LV_OBJ_FLAG_HIDDEN);
    labelSpeed = lv_label_create(panelSpeed);
    lv_obj_set_width(labelSpeed, 100);
    lv_obj_set_height(labelSpeed, 38);
    lv_obj_set_x(labelSpeed, 38);
    lv_obj_set_y(labelSpeed, 38);
    lv_label_set_text(labelSpeed, "打印速度");
    lv_obj_set_style_text_color(labelSpeed, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSpeed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSpeed, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelModes = lv_obj_create(panelSpeed);
    lv_obj_set_width(panelModes, 696);
    lv_obj_set_height(panelModes, 38);
    lv_obj_set_x(panelModes, 0);
    lv_obj_set_y(panelModes, 108);
    lv_obj_clear_flag(panelModes, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelModes, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelModes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelModes, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelModes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    checkboxSilent = lv_checkbox_create(panelModes);
    lv_checkbox_set_text(checkboxSilent, "静音模式");
    lv_obj_add_flag(checkboxSilent, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_width(checkboxSilent, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxSilent, LV_SIZE_CONTENT);
    lv_obj_set_x(checkboxSilent, 387);
    lv_obj_set_y(checkboxSilent, 0);
    lv_obj_add_flag(checkboxSilent, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxSilent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxSilent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxSilent, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_width(checkboxSilent, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxSilent, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxSilent, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxSilent, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxSilent, lv_color_hex(0x484D56), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxSilent, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxSilent, 32767, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxSilent, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxSilent, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxSilent, lv_color_hex(0x484D56), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkboxSilent, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxSilent, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_img_src(checkboxSilent, NULL, LV_PART_INDICATOR | LV_STATE_CHECKED);
    checkboxNormal = lv_checkbox_create(panelModes);
    lv_checkbox_set_text(checkboxNormal, "常规模式");
    lv_obj_add_flag(checkboxNormal, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_width(checkboxNormal, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxNormal, LV_SIZE_CONTENT);
    lv_obj_set_x(checkboxNormal, 38);
    lv_obj_set_y(checkboxNormal, 0);
    lv_obj_add_flag(checkboxNormal, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_add_state(checkboxNormal, LV_STATE_CHECKED);
    lv_obj_set_style_text_color(checkboxNormal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxNormal, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxNormal, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_width(checkboxNormal, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxNormal, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxNormal, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxNormal, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxNormal, lv_color_hex(0x484D56), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxNormal, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxNormal, 32767, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxNormal, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxNormal, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxNormal, lv_color_hex(0x50555F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkboxNormal, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxNormal, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxNormal, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(checkboxNormal, NULL, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(buttonHome, ui_event_buttonHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFiles, ui_event_buttonFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_buttonService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelAxisTemp, ui_event_panelAxisTemp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelFilament, ui_event_panelFilament, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelCooling, ui_event_panelCooling, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(checkboxNormal, ui_event_mode, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(checkboxSilent, ui_event_mode, LV_EVENT_ALL, NULL);
}

void AdjustmentLoad(void)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    lv_disp_load_scr(ui_screen_Adjustment);
    zOffsetKnown = 0;
    printFlowKnown = 0;
    printSpeedKnown = 0;
}

static void HomePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_PRINT_HOME);
}

static void FilesPressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_FILE_MANAGE);
}

static void SettingsPressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_SETTINGS);
}

static void ServicePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_CUSTOMER_SERVICE);
}

static void AxisTempPressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_AXIS_MOVE);
}

static void FilamentPressed(lv_event_t *e)
{
    (void)e;
}

static void CoolingPressed(lv_event_t *e)
{
    (void)e;
}

static void SmallZStepPressed(lv_event_t *e)
{
    (void)e;
    smallZStep = 1;
    ShowZStep();
}

static void LargeZStepPressed(lv_event_t *e)
{
    (void)e;
    smallZStep = 0;
    ShowZStep();
}

float AdjustmentGetZStep(void)
{
    float step = 0;
    if (smallZStep) {
        step = 0.01f;
    } else {
        step = 0.05f;
    }
    return step;
}

static void SaveParameters(lv_timer_t *timer)
{
    (void)timer;
    timerSave = NULL;
    CmdSaveParameters();
    logcImpl(1, "k1_horizontal_ui/ui_screen_Adjustment.c:1622", "send save param--------------------");
}

static void ZUpPressed(lv_event_t *e)
{
    (void)e;
    if (timerSave == NULL) {
        timerSave = lv_timer_create(SaveParameters, 30000, NULL);
        lv_timer_set_repeat_count(timerSave, 1);
    }
    float step = 0.05f;
    CmdSetZOffset(step);
}

static void ZDownPressed(lv_event_t *e)
{
    (void)e;
    if (timerSave == NULL) {
        timerSave = lv_timer_create(SaveParameters, 30000, NULL);
        lv_timer_set_repeat_count(timerSave, 1);
    }
    float step = -0.05f;
    CmdSetZOffset(step);
}

static void Step1Pressed(lv_event_t *e)
{
    (void)e;
    stepChoice = 0;
    ShowStep();
}

static void Step5Pressed(lv_event_t *e)
{
    (void)e;
    stepChoice = 1;
    ShowStep();
}

static void Step10Pressed(lv_event_t *e)
{
    (void)e;
    stepChoice = 2;
    ShowStep();
}

static void Step25Pressed(lv_event_t *e)
{
    (void)e;
    stepChoice = 3;
    ShowStep();
}

int AdjustmentGetStep(void)
{
    int step = 1;
    switch (stepChoice) {
    case 0:
        step = 1;
        break;
    case 1:
        step = 5;
        break;
    case 2:
        step = 10;
        break;
    case 3:
        step = 25;
        break;
    default:
        break;
    }
    return step;
}

static void ZOffsetEntered(void *digits)
{
    char *text = digits;
    if (text != NULL) {
        CmdSetZOffset((float)atof(text));
    }
}

static void PrintSpeedEntered(void *digits)
{
    char *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = 0;
        }
        CmdSetPrintSpeed(atoi(text));
    }
}

static void PrintFlowEntered(void *digits)
{
    char *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = 0;
        }
        CmdSetPrintFlow(atoi(text));
    }
}

static void ZOffsetPressed(lv_event_t *e)
{
    (void)e;
    char title[50] = {0};
    sprintf(title, "%s #%x %d-%d#", "Z轴相对补偿输入范围", 1559647, -1, -1);
    ShowNumberKeys(title, 1, -1, ZOffsetEntered, PrintHomeTouchTone, 0, 0, 0);
}

static void PrintSpeedPressed(lv_event_t *e)
{
    (void)e;
    char title[50] = {0};
    sprintf(title, "%s #%x %d~%d#", "速度百分比输入范围", 1559647, 0, 1000);
    ShowNumberKeys(title, 1000, 0, PrintSpeedEntered, PrintHomeTouchTone, 0, 0, 0);
}

static void PrintFlowPressed(lv_event_t *e)
{
    (void)e;
    char title[50] = {0};
    sprintf(title, "%s #%x %d~%d#", "流量百分比输入范围", 1559647, 0, 150);
    ShowNumberKeys(title, 150, 0, PrintFlowEntered, PrintHomeTouchTone, 0, 0, 0);
}

static void ShowZOffset(void)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    char text[10] = {0};
    sprintf(text, "%.2f", zOffset);
    if (labelZOffset != NULL) {
        lv_label_set_text(labelZOffset, text);
    }
}

static void ShowPrintSpeed(void)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    char text[10] = {0};
    sprintf(text, "%d", printSpeed);
    if (labelPrintSpeed != NULL) {
        lv_label_set_text(labelPrintSpeed, text);
    }
}

static void ShowPrintFlow(void)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    char text[10] = {0};
    sprintf(text, "%d", printFlow);
    if (labelPrintFlow != NULL) {
        lv_label_set_text(labelPrintFlow, text);
    }
}

static void ShowZStep(void)
{
}

static void ShowStep(void)
{
}

void AdjustmentShowZOffset(float offset)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    zOffset = offset;
    zOffsetKnown = 1;
    ShowZOffset();
}

void AdjustmentShowPrintSpeed(int percent)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    printSpeed = percent;
    printSpeedKnown = 1;
    ShowPrintSpeed();
}

void AdjustmentShowPrintFlow(int percent)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    printFlow = percent;
    printFlowKnown = 1;
    ShowPrintFlow();
}

void AdjustmentShowLanguage(void)
{
    if (ui_screen_Adjustment == NULL) {
        return;
    }
    unsigned char language = GetLanguage();
    if (labelCalibration != NULL) {
        lv_label_set_text(labelCalibration, textCalibration_2[language]);
    }
    if (labelFilament != NULL) {
        if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
            deviceModel == 1017 || deviceModel == 1018) {
            lv_label_set_text(labelFilament, textFilament_1[language]);
        } else {
            lv_label_set_text(labelFilament, textExtrudeRetract[language]);
        }
    }
    if (labelCooling != NULL) {
        lv_label_set_text(labelCooling, textCooling_1[language]);
    }
    if (labelAxisTemp != NULL) {
        lv_label_set_text(labelAxisTemp, textAxisTemp[language]);
    }
    if (checkboxNormal != NULL) {
        lv_checkbox_set_text(checkboxNormal, textNormalMode[language]);
    }
    if (checkboxSilent != NULL) {
        lv_checkbox_set_text(checkboxSilent, textSilent[language]);
    }
    if (labelSpeed != NULL) {
        lv_checkbox_set_text(labelSpeed, textSpeed[language]);
    }
}
