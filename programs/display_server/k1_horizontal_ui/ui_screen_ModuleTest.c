/* The extruder test: load and unload, the cutter, the strain gauge. Its buttons HEAT THE NOZZLE and MOVE FILAMENT AND HEAD on the printer at once.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ModuleTest.c (0x163900-0x169a48), 1:1 reference. GPLv3. */
#include "ui_screen_ModuleTest.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_numbers_keys.h"
#include "ui_screen_AxisMove.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_ModuleTest = NULL;
static char notTestedYet = 1;
static char cutterBefore = 1;
static lv_obj_t *panelTitle;
static lv_obj_t *panelTabs;
static lv_obj_t *imageExtrudeLeft;
static lv_obj_t *imageExtrudeRight;
static lv_obj_t *panelExtrudeTab;
static lv_obj_t *labelExtrudeTab;
static lv_obj_t *imageCutterLeft;
static lv_obj_t *imageCutterRight;
static lv_obj_t *panelCutterTab;
static lv_obj_t *labelCutterTab;
static lv_obj_t *imageStrainLeft;
static lv_obj_t *imageStrainRight;
static lv_obj_t *buttonStrainTab;
static lv_obj_t *labelStrainTab;
static lv_obj_t *panelContent;
static lv_obj_t *panelExtrude;
static lv_obj_t *labelExtrudeTitle;
static lv_obj_t *labelExtrudeHint;
static lv_obj_t *labelStepTitle;
static lv_obj_t *labelStep;
static lv_obj_t *panelFilament;
static lv_obj_t *buttonLoad;
static lv_obj_t *labelLoad;
static lv_obj_t *buttonUnload;
static lv_obj_t *labelUnload;
static lv_obj_t *panelNozzle;
static lv_obj_t *imageNozzle;
static lv_obj_t *panelTemp;
static lv_obj_t *imageTemp;
static lv_obj_t *labelTemp;
static lv_obj_t *labelTempUnit;
static lv_obj_t *panelHeating;
static lv_obj_t *imageHeating;
static lv_obj_t *labelHeatingTemp;
static lv_obj_t *labelHeatingUnit;
static lv_obj_t *labelTarget;
static lv_obj_t *imageArrow;
static lv_obj_t *panelNozzleFilament;
static lv_obj_t *imageNozzleFilament;
static lv_obj_t *imageNozzleEmpty;
static lv_obj_t *labelBrand;
static lv_obj_t *labelType;
static lv_obj_t *labelName;
static lv_obj_t *labelRange;
static lv_obj_t *panelCutter;
static lv_obj_t *labelTestTitle;
static lv_obj_t *labelCutterState;
static lv_obj_t *labelCutterHint;
static lv_obj_t *buttonCutter;
static lv_obj_t *labelCutter;
static lv_obj_t *labelCutterResultTitle;
static lv_obj_t *labelCutterResult;
static lv_obj_t *panelStrain;
static lv_obj_t *labelStrainResultTitle;
static lv_obj_t *labelStrainResult;
static lv_obj_t *labelStrainTitle;
static lv_obj_t *labelsStrain[20];
static lv_obj_t *buttonStrain;
static lv_obj_t *labelStrain;
static char showsHeating;
static bool strainTestRuns;
static int strains[20];
static bool cutterTestRuns;
static unsigned char cutterSeconds;

static void ShowTab(int tab);
static void AskCutterState(void);
static void LoadFilament(void);
static void UnloadFilament(void);
static void LockFilamentButtons(char lock);
static void PlaceTemp(void);
static void PlaceHeatingTemps(void);
static void ShowHeating(bool heating);
static bool IsModuleTestShown(void);
static void SetFilamentNow(void);
static void FilamentQuestionClosed(void);

static lv_obj_t *AddLabel(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                          const lv_obj_t *base, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(label, base, align, x, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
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

static void ui_event_imageNozzle(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_PRINT_HOME);
    }
}

static void NozzleTempEntered(void *digits)
{
    char *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = 0;
        }
        CmdSetHeaterTemp(atoi(text), 1);
    }
}

static void KeyTouched(int off)
{
    if (off == 0) {
        CmdTouchTone();
    }
}

static void ui_event_temp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        char title[300] = {0};
        int maximum = GetUpdataPara().nozzleTemp;
        snprintf(title, sizeof(title), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 1559647, 0, maximum);
        ShowNumberKeys(title, maximum, 0, NozzleTempEntered, KeyTouched, 92, 0, 0);
    }
}

static void ui_event_buttonStrain(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        SendGcode("TEST_PRES_AMPLITUDE\nM400");
        lv_label_set_text(labelStrainResult, " ");
        strainTestRuns = 1;
        int n = 20;
        for (int i = 0; i < n; i++) {
            if (labelsStrain[i] != NULL) {
                lv_label_set_text(labelsStrain[i], " ");
            }
        }
        if (buttonStrain != NULL) {
            lv_obj_add_state(buttonStrain, LV_STATE_DISABLED);
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_ModuleTest.c:203",
                 "----------------ui_TwistPres_test_btn_event_handler moduleTwistPresFlag %d", strainTestRuns);
        if (notTestedYet != 0) {
            notTestedYet = 0;
        }
    }
}

static void SetFilamentNow(void)
{
    AxisMoveSelectTab(2);
    ChangePage(PAGE_AXIS_MOVE);
    CloseSelftestMsgbox();
}

static void FilamentQuestionClosed(void)
{
    CloseSelftestMsgbox();
}

static void ui_event_filament(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (hasCfs) {
            if (target == buttonLoad) {
                CfsSlot *slot = GetRackSlot();
                if (slot->state == 1 && slot->editState != 1) {
                    unsigned char language = GetLanguage();
                    MsgboxAction actions[2] = {FilamentQuestionClosed, SetFilamentNow};
                    ShowSelftestMsgbox("温馨提示", "外挂料架耗材是未知耗材类型，进/退料前请先设置耗材信息。",
                                       textCancel_3[language], textSetNow[language], actions);
                } else {
                    LoadFilament();
                }
            } else {
                UnloadFilament();
            }
        } else {
            char text[30] = {0};
            if (target == buttonLoad) {
                snprintf(text, sizeof(text), "1%d", 240);
            } else {
                snprintf(text, sizeof(text), "2%d", 240);
            }
            SetPrinterItem(UI_SET_IN_AND_OUT_MATERIAL, strlen(text), text);
        }
        LockFilamentButtons(1);
    }
}

static void ui_event_tab(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *tab = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (strcmp(tab, "1") == 0) {
            ShowTab(0);
        } else if (strcmp(tab, "2") == 0) {
            ShowTab(1);
        } else {
            ShowTab(2);
        }
    }
}

static void ui_event_screen_ModuleTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
}

static void CutterSecondOver(lv_timer_t *last)
{
    (void)last;
    cutterSeconds++;
    lv_obj_add_flag(labelCutterHint, LV_OBJ_FLAG_HIDDEN);
    if (cutterSeconds == 20 && cutterTestRuns) {
        lv_obj_clear_state(buttonCutter, LV_STATE_DISABLED);
        lv_label_set_text_fmt(labelCutterResult, "#BD1F30 %s #", "未通过");
        cutterTestRuns = 0;
        system("/usr/bin/beep.sh 0.2");
    }
    if (!cutterTestRuns) {
        return;
    }
    lv_timer_t *timer = lv_timer_create(CutterSecondOver, 1000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

static void ui_event_buttonCutter(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        DeviceState state = GetDeviceState();
        if (state.cutState != 0) {
            lv_label_set_text(labelCutterHint, "请在20秒内拔除切刀");
        } else {
            lv_label_set_text(labelCutterHint, "请在20秒内插入切刀");
        }
        lv_obj_clear_flag(labelCutterHint, LV_OBJ_FLAG_HIDDEN);
        cutterSeconds = 0;
        cutterTestRuns = 1;
        lv_obj_add_state(buttonCutter, LV_STATE_DISABLED);
        lv_label_set_text(labelCutterResult, "");
        lv_timer_t *timer = lv_timer_create(CutterSecondOver, 1000, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

void ui_screen_ModuleTest_screen_init(void)
{
    ui_screen_ModuleTest = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_ModuleTest, LV_OBJ_FLAG_SCROLLABLE);
    panelTitle = lv_obj_create(ui_screen_ModuleTest);
    lv_obj_set_width(panelTitle, 80);
    lv_obj_set_height(panelTitle, 480);
    lv_obj_clear_flag(panelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTitle, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTitle, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelTitle = lv_label_create(panelTitle);
    lv_obj_set_width(labelTitle, 30);
    lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
    lv_obj_align(labelTitle, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelTitle, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelTitle, "挤出机组件测试");
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelTitle, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTabs = lv_obj_create(ui_screen_ModuleTest);
    lv_obj_set_width(panelTabs, 720);
    lv_obj_set_height(panelTabs, 50);
    lv_obj_set_x(panelTabs, 80);
    lv_obj_set_y(panelTabs, 0);
    lv_obj_clear_flag(panelTabs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTabs, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTabs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTabs, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelTabs, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_pad_all(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelTabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelTabs, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[256] = {0};
    imageStrainLeft = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageStrainLeft, text);
    lv_obj_set_width(imageStrainLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageStrainLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageStrainLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageStrainLeft, LV_OBJ_FLAG_SCROLLABLE);
    buttonStrainTab = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonStrainTab, 161);
    lv_obj_set_height(buttonStrainTab, 46);
    lv_obj_set_style_radius(buttonStrainTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStrainTab, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStrainTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonStrainTab, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStrainTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonStrainTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStrainTab = lv_label_create(buttonStrainTab);
    lv_obj_set_width(labelStrainTab, LV_SIZE_CONTENT);
    lv_obj_set_height(labelStrainTab, 35);
    lv_obj_align(labelStrainTab, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(labelStrainTab, "应变片");
    imageStrainRight = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageStrainRight, text);
    lv_obj_set_width(imageStrainRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageStrainRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageStrainRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageStrainRight, LV_OBJ_FLAG_SCROLLABLE);
    imageCutterLeft = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageCutterLeft, text);
    lv_obj_set_width(imageCutterLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageCutterLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageCutterLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCutterLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelCutterTab = lv_obj_create(panelTabs);
    lv_obj_set_width(panelCutterTab, 161);
    lv_obj_set_height(panelCutterTab, 46);
    lv_obj_add_flag(panelCutterTab, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelCutterTab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelCutterTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelCutterTab, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(panelCutterTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(panelCutterTab, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelCutterTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCutterTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCutterTab, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCutterTab = lv_label_create(panelCutterTab);
    lv_obj_set_width(labelCutterTab, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCutterTab, 35);
    lv_obj_align(labelCutterTab, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelCutterTab, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelCutterTab, "切刀");
    imageCutterRight = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageCutterRight, text);
    lv_obj_set_width(imageCutterRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageCutterRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageCutterRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCutterRight, LV_OBJ_FLAG_SCROLLABLE);
    imageExtrudeLeft = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageExtrudeLeft, text);
    lv_obj_set_width(imageExtrudeLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageExtrudeLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageExtrudeLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageExtrudeLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelExtrudeTab = lv_obj_create(panelTabs);
    lv_obj_set_width(panelExtrudeTab, 161);
    lv_obj_set_height(panelExtrudeTab, 46);
    lv_obj_add_flag(panelExtrudeTab, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelExtrudeTab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelExtrudeTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelExtrudeTab, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(panelExtrudeTab, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(panelExtrudeTab, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelExtrudeTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelExtrudeTab, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelExtrudeTab = lv_label_create(panelExtrudeTab);
    lv_obj_set_width(labelExtrudeTab, LV_SIZE_CONTENT);
    lv_obj_set_height(labelExtrudeTab, 35);
    lv_obj_align(labelExtrudeTab, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelExtrudeTab, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelExtrudeTab, "挤出");
    imageExtrudeRight = lv_img_create(panelTabs);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageExtrudeRight, text);
    lv_obj_set_width(imageExtrudeRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageExtrudeRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageExtrudeRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageExtrudeRight, LV_OBJ_FLAG_SCROLLABLE);
    panelContent = lv_obj_create(ui_screen_ModuleTest);
    lv_obj_set_width(panelContent, 720);
    lv_obj_set_height(panelContent, 430);
    lv_obj_set_x(panelContent, 80);
    lv_obj_set_y(panelContent, 50);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelExtrude = lv_obj_create(panelContent);
    lv_obj_set_width(panelExtrude, 696);
    lv_obj_set_height(panelExtrude, 406);
    lv_obj_align(panelExtrude, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelExtrude, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelExtrude, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelExtrude, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelExtrude, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelExtrude, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelExtrudeTitle = AddLabel(panelExtrude, "挤出测试", lv_font25.font, lv_color_hex(0x1BBACB), LV_ALIGN_TOP_LEFT,
                                 panelExtrude, 37, 20);
    lv_obj_set_size(labelExtrudeTitle, LV_SIZE_CONTENT, 50);
    labelExtrudeHint = AddLabel(panelExtrude, "操作进料、退料前请设置温度和检查是否有耗材", lv_font25.font,
                                lv_color_hex(0xFFFFFF), LV_ALIGN_TOP_LEFT, panelExtrude, 47, 80);
    lv_obj_set_size(labelExtrudeHint, 400, 60);
    labelStepTitle = AddLabel(panelExtrude, "过程：", lv_font25.font, lv_color_hex(0x1BBACB), LV_ALIGN_TOP_LEFT,
                              panelExtrude, 47, 200);
    lv_obj_set_size(labelStepTitle, LV_SIZE_CONTENT, 50);
    labelStep = AddLabel(panelExtrude, "", lv_font25.font, lv_color_hex(0xFFFFFF), LV_ALIGN_TOP_LEFT, panelExtrude, 47,
                         20);
    lv_obj_set_size(labelStep, 200, 50);
    lv_obj_align_to(labelStep, labelStepTitle, LV_ALIGN_OUT_RIGHT_MID, 2, 0);
    panelFilament = lv_obj_create(panelExtrude);
    lv_obj_set_width(panelFilament, 490);
    lv_obj_set_height(panelFilament, 64);
    lv_obj_set_x(panelFilament, -2);
    lv_obj_set_y(panelFilament, -20);
    lv_obj_set_align(panelFilament, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_clear_flag(panelFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilament, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilament, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonLoad = lv_btn_create(panelFilament);
    lv_obj_set_width(buttonLoad, 116);
    lv_obj_set_height(buttonLoad, 60);
    lv_obj_set_x(buttonLoad, 50);
    lv_obj_set_align(buttonLoad, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(buttonLoad, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonLoad, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonLoad, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLoad, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLoad, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonLoad, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonLoad, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLoad, 178, LV_PART_MAIN | LV_STATE_DISABLED);
    labelLoad = lv_label_create(buttonLoad);
    lv_obj_set_width(labelLoad, 116);
    lv_obj_set_height(labelLoad, 30);
    lv_obj_set_align(labelLoad, LV_ALIGN_CENTER);
    lv_label_set_text(labelLoad, "进料");
    lv_obj_set_style_text_align(labelLoad, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLoad, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLoad, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLoad, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLoad, 178, LV_PART_MAIN | LV_STATE_DISABLED);
    buttonUnload = lv_btn_create(panelFilament);
    lv_obj_set_width(buttonUnload, 116);
    lv_obj_set_height(buttonUnload, 60);
    lv_obj_set_x(buttonUnload, -50);
    lv_obj_set_align(buttonUnload, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(buttonUnload, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonUnload, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonUnload, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonUnload, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonUnload, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonUnload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonUnload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonUnload, 178, LV_PART_MAIN | LV_STATE_DISABLED);
    labelUnload = lv_label_create(buttonUnload);
    lv_obj_set_width(labelUnload, 116);
    lv_obj_set_height(labelUnload, 30);
    lv_obj_set_align(labelUnload, LV_ALIGN_CENTER);
    lv_label_set_text(labelUnload, "退料");
    lv_obj_set_style_text_align(labelUnload, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUnload, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUnload, 178, LV_PART_MAIN | LV_STATE_DISABLED);
    panelNozzle = lv_obj_create(panelExtrude);
    lv_obj_set_width(panelNozzle, 206);
    lv_obj_set_height(panelNozzle, 406);
    lv_obj_set_x(panelNozzle, 2);
    lv_obj_set_y(panelNozzle, 0);
    lv_obj_set_align(panelNozzle, LV_ALIGN_RIGHT_MID);
    lv_obj_clear_flag(panelNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNozzle, lv_color_hex(0x1B1B1B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzle, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageNozzle = lv_img_create(panelNozzle);
    lv_img_set_src(imageNozzle, &ui_img_ModuleTest_156x20);
    lv_obj_set_width(imageNozzle, 155);
    lv_obj_set_height(imageNozzle, 20);
    lv_obj_align(imageNozzle, LV_ALIGN_TOP_MID, 0, 15);
    lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(imageNozzle, lv_color_hex(0x1B1B1B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(imageNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_CLICKABLE);
    panelTemp = lv_obj_create(panelNozzle);
    lv_obj_set_width(panelTemp, 170);
    lv_obj_set_height(panelTemp, 50);
    lv_obj_align(panelTemp, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_clear_flag(panelTemp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTemp, 35, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTemp, lv_color_hex(0x0D0D0D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTemp, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTemp, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelTemp, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelTemp, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelTemp, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    imageTemp = lv_img_create(panelTemp);
    lv_img_set_src(imageTemp, &ui_img_shared_33x33);
    lv_obj_set_width(imageTemp, 33);
    lv_obj_set_height(imageTemp, 33);
    lv_obj_set_x(imageTemp, 3);
    lv_obj_set_y(imageTemp, -14);
    lv_obj_add_flag(imageTemp, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageTemp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageTemp, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageTemp, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageTemp, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageTemp, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageTemp, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelTemp = lv_label_create(panelTemp);
    lv_obj_set_width(labelTemp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTemp, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTemp, 43);
    lv_obj_set_y(labelTemp, -16);
    lv_label_set_text(labelTemp, "");
    lv_obj_set_style_text_color(labelTemp, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTemp, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTempUnit = lv_label_create(panelTemp);
    lv_obj_set_width(labelTempUnit, 25);
    lv_obj_set_height(labelTempUnit, 30);
    lv_label_set_text(labelTempUnit, "°C");
    lv_obj_set_style_text_color(labelTempUnit, lv_color_hex(0x515459), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTempUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTempUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTempUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    PlaceTemp();
    panelHeating = lv_obj_create(panelNozzle);
    lv_obj_set_width(panelHeating, 170);
    lv_obj_set_height(panelHeating, 50);
    lv_obj_align(panelHeating, LV_ALIGN_TOP_MID, 0, 50);
    lv_obj_clear_flag(panelHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelHeating, 35, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelHeating, lv_color_hex(0x0D0D0D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelHeating, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelHeating, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelHeating, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(panelHeating, LV_OBJ_FLAG_HIDDEN);
    imageHeating = lv_img_create(panelHeating);
    lv_img_set_src(imageHeating, &ui_img_shared_28x29);
    lv_obj_set_width(imageHeating, 28);
    lv_obj_set_height(imageHeating, 28);
    lv_obj_set_x(imageHeating, -15);
    lv_obj_set_y(imageHeating, -11);
    lv_obj_add_flag(imageHeating, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageHeating, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageHeating, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageHeating, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageHeating, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelHeatingTemp = lv_label_create(panelHeating);
    lv_obj_set_width(labelHeatingTemp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelHeatingTemp, LV_SIZE_CONTENT);
    lv_label_set_text(labelHeatingTemp, "");
    lv_obj_set_style_text_color(labelHeatingTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHeatingTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHeatingTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHeatingTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelHeatingUnit = lv_label_create(panelHeating);
    lv_obj_set_width(labelHeatingUnit, 30);
    lv_obj_set_height(labelHeatingUnit, 30);
    lv_label_set_text(labelHeatingUnit, "°C");
    lv_obj_set_style_text_color(labelHeatingUnit, lv_color_hex(0x515459), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHeatingUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHeatingUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHeatingUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTarget = lv_label_create(panelHeating);
    lv_obj_set_width(labelTarget, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTarget, LV_SIZE_CONTENT);
    lv_label_set_text(labelTarget, "");
    lv_obj_set_style_text_color(labelTarget, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTarget, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTarget, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageArrow = lv_img_create(panelHeating);
    lv_img_set_src(imageArrow, &ui_img_shared_16x15);
    lv_obj_set_width(imageArrow, 16);
    lv_obj_set_height(imageArrow, 15);
    lv_obj_set_x(imageArrow, 53);
    lv_obj_set_y(imageArrow, -2);
    lv_obj_add_flag(imageArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageArrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageArrow, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageArrow, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageArrow, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageArrow, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageArrow, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    PlaceHeatingTemps();
    panelNozzleFilament = lv_obj_create(panelNozzle);
    lv_obj_set_width(panelNozzleFilament, 170);
    lv_obj_set_height(panelNozzleFilament, 50);
    lv_obj_align(panelNozzleFilament, LV_ALIGN_TOP_MID, 0, 113);
    lv_obj_clear_flag(panelNozzleFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNozzleFilament, 35, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNozzleFilament, lv_color_hex(0x0D0D0D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNozzleFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzleFilament, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNozzleFilament, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelNozzleFilament, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelNozzleFilament, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelNozzleFilament, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    char pathNozzle[256] = {0};
    snprintf(pathNozzle, sizeof(pathNozzle), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "nozzle_fila_empty.png");
    imageNozzleFilament = lv_img_create(panelNozzleFilament);
    lv_img_set_src(imageNozzleFilament, pathNozzle);
    lv_obj_set_width(imageNozzleFilament, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNozzleFilament, LV_SIZE_CONTENT);
    lv_obj_set_x(imageNozzleFilament, 3);
    lv_obj_set_y(imageNozzleFilament, -14);
    lv_obj_add_flag(imageNozzleFilament, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzleFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageNozzleFilament, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageNozzleFilament, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageNozzleFilament, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    memset(pathNozzle, 0, sizeof(pathNozzle));
    snprintf(pathNozzle, sizeof(pathNozzle), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "filamentTip.png");
    imageNozzleEmpty = lv_img_create(panelNozzleFilament);
    lv_img_set_src(imageNozzleEmpty, pathNozzle);
    lv_obj_set_width(imageNozzleEmpty, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNozzleEmpty, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageNozzleEmpty, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzleEmpty, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageNozzleEmpty, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageNozzleEmpty, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageNozzleEmpty, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_align_to(imageNozzleEmpty, imageNozzleFilament, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    labelBrand = lv_label_create(panelNozzle);
    lv_obj_set_width(labelBrand, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBrand, LV_SIZE_CONTENT);
    lv_label_set_text(labelBrand, "品牌: Creality");
    lv_obj_set_style_text_color(labelBrand, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBrand, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBrand, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBrand, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelBrand, panelNozzleFilament, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    labelType = lv_label_create(panelNozzle);
    lv_obj_set_width(labelType, LV_SIZE_CONTENT);
    lv_obj_set_height(labelType, LV_SIZE_CONTENT);
    lv_label_set_text(labelType, "类型: PLA");
    lv_obj_set_style_text_color(labelType, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelType, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelType, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelType, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelType, labelBrand, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    labelName = lv_label_create(panelNozzle);
    lv_obj_set_width(labelName, LV_SIZE_CONTENT);
    lv_obj_set_height(labelName, LV_SIZE_CONTENT);
    lv_label_set_text(labelName, "名称: Hyper PLA");
    lv_obj_set_style_text_color(labelName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelName, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelName, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelName, labelType, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    labelRange = lv_label_create(panelNozzle);
    lv_obj_set_width(labelRange, LV_SIZE_CONTENT);
    lv_obj_set_height(labelRange, LV_SIZE_CONTENT);
    lv_label_set_text(labelRange, "温度: 190-240℃");
    lv_obj_set_style_text_color(labelRange, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRange, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRange, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRange, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelRange, labelName, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    panelCutter = lv_obj_create(panelContent);
    lv_obj_set_width(panelCutter, 696);
    lv_obj_set_height(panelCutter, 406);
    lv_obj_align(panelCutter, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelCutter, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCutter, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCutter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCutter, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTestTitle = AddLabel(panelCutter, "切刀状态测试", lv_font25.font, lv_color_hex(0x1BBACB), LV_ALIGN_TOP_LEFT,
                              panelCutter, 17, 0);
    lv_obj_set_size(labelTestTitle, LV_SIZE_CONTENT, 50);
    labelCutterState = AddLabel(panelCutter, "切刀状态:", lv_font25.font, lv_color_hex(0x1BBACB), LV_ALIGN_TOP_LEFT,
                                panelCutter, 40, 70);
    lv_obj_set_size(labelCutterState, LV_SIZE_CONTENT, 50);
    labelCutterHint = AddLabel(panelCutter, "", lv_font25.font, lv_color_hex(0x17CC5F), LV_ALIGN_TOP_LEFT, panelCutter,
                               200, 150);
    lv_obj_set_size(labelCutterHint, LV_SIZE_CONTENT, 50);
    buttonCutter = lv_btn_create(panelCutter);
    lv_obj_set_size(buttonCutter, 140, 50);
    lv_obj_align_to(buttonCutter, panelCutter, LV_ALIGN_BOTTOM_MID, 0, -21);
    StyleButton(buttonCutter);
    labelCutter = AddLabel(buttonCutter, "切刀测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonCutter, 0,
                           0);
    labelCutterResultTitle = AddLabel(panelCutter, "结果:", lv_font25.font, lv_color_white(), LV_ALIGN_TOP_LEFT,
                                      panelCutter, 90, 210);
    labelCutterResult = AddLabel(panelCutter, " ", lv_font25.font, lv_color_white(), LV_ALIGN_OUT_RIGHT_MID,
                                 labelCutterResultTitle, 10, 0);
    lv_label_set_recolor(labelCutterResult, 1);
    panelStrain = lv_obj_create(panelContent);
    lv_obj_set_width(panelStrain, 696);
    lv_obj_set_height(panelStrain, 406);
    lv_obj_align(panelStrain, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelStrain, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelStrain, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelStrain, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelStrain, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTestTitle = AddLabel(panelStrain, "应变片测试", lv_font25.font, lv_color_hex(0x1BBACB), LV_ALIGN_TOP_LEFT,
                              panelStrain, 17, 0);
    lv_obj_set_size(labelTestTitle, LV_SIZE_CONTENT, 50);
    labelStrainTitle = AddLabel(panelStrain, "应变片波动值:", lv_font25.font, lv_color_hex(0x1BBACB), LV_ALIGN_TOP_LEFT,
                                panelStrain, 27, 40);
    lv_obj_set_size(labelStrainTitle, 160, 50);
    logcImpl(1, "k1_horizontal_ui/ui_screen_ModuleTest.c:888", "axiswist_press value title real text %s",
             lv_label_get_text(labelStrainTitle));
    char n = 20;
    for (int i = 0; i < n; i++) {
        labelsStrain[i] = AddLabel(panelStrain, "", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, panelStrain, 0,
                                   0);
        lv_obj_set_size(labelsStrain[i], 90, 50);
        lv_obj_set_style_text_align(labelsStrain[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align_to(labelsStrain[i], labelStrainTitle, LV_ALIGN_OUT_RIGHT_BOTTOM, i % 5 * 100 + 5, i / 5 * 58);
    }
    buttonStrain = lv_btn_create(panelStrain);
    lv_obj_set_size(buttonStrain, 140, 50);
    lv_obj_align_to(buttonStrain, panelStrain, LV_ALIGN_BOTTOM_MID, 0, 0);
    StyleButton(buttonStrain);
    labelStrain = AddLabel(buttonStrain, "应变片测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonStrain,
                           0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_screen_ModuleTest.c:906", "axiswist_press test btn real text %s",
             lv_label_get_text(labelStrain));
    labelStrainResultTitle = AddLabel(panelStrain, "结果:", lv_font25.font, lv_color_white(), LV_ALIGN_OUT_BOTTOM_MID,
                                      panelStrain, -170, -110);
    logcImpl(1, "k1_horizontal_ui/ui_screen_ModuleTest.c:909", "axiswist_press result label real text %s",
             lv_label_get_text(labelStrainResultTitle));
    labelStrainResult = AddLabel(panelStrain, " ", lv_font25.font, lv_color_white(), LV_ALIGN_OUT_RIGHT_MID,
                                 labelStrainResultTitle, 10, 0);
    lv_label_set_recolor(labelStrainResult, 1);
    lv_obj_add_event_cb(panelExtrudeTab, ui_event_tab, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(panelCutterTab, ui_event_tab, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(buttonStrainTab, ui_event_tab, LV_EVENT_ALL, "3");
    lv_obj_add_event_cb(ui_screen_ModuleTest, ui_event_screen_ModuleTest, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStrain, ui_event_buttonStrain, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonCutter, ui_event_buttonCutter, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelTemp, ui_event_temp, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(panelHeating, ui_event_temp, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonLoad, ui_event_filament, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonUnload, ui_event_filament, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageNozzle, ui_event_imageNozzle, LV_EVENT_ALL, NULL);
    ShowTab(2);
}

void ModuleTestLoad(void)
{
    lv_disp_load_scr(ui_screen_ModuleTest);
    AskCutterState();
}

static void ShowTab(int tab)
{
    lv_obj_set_style_img_recolor(imageExtrudeLeft, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageExtrudeLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageExtrudeRight, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageExtrudeRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageCutterLeft, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageCutterLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageCutterRight, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageCutterRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageStrainLeft, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageStrainLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor(imageStrainRight, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageStrainRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelExtrude, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelCutter, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelStrain, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_opa(panelExtrudeTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCutterTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStrainTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelExtrudeTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelCutterTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelStrainTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    switch (tab) {
    case 2:
        lv_obj_set_style_text_color(labelStrainTab, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(buttonStrainTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor(imageStrainLeft, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageStrainLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor(imageStrainRight, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageStrainRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(panelStrain, LV_OBJ_FLAG_HIDDEN);
        break;
    case 1:
        lv_obj_set_style_text_color(labelCutterTab, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelCutterTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor(imageCutterLeft, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageCutterLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor(imageCutterRight, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageCutterRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(panelCutter, LV_OBJ_FLAG_HIDDEN);
        break;
    default:
        lv_obj_set_style_text_color(labelExtrudeTab, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelExtrudeTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor(imageExtrudeLeft, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageExtrudeLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor(imageExtrudeRight, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageExtrudeRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_clear_flag(panelExtrude, LV_OBJ_FLAG_HIDDEN);
        break;
    }
}

void ModuleTestShowAxisTwist(char state)
{
    if (!IsModuleTestShown()) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_ModuleTest.c:1012",
             "---axis twist pres state %d, state label %p, twist pres flag %d\n", state, labelStrainResult,
             strainTestRuns);
    if (labelStrainResult != NULL && strainTestRuns) {
        if (state != 0) {
            signed char silent = 0;
            char n = 20;
            for (int i = 0; i < n; i++) {
                if (strains[i] <= 0) {
                    silent++;
                }
            }
            if (silent >= n * 3 / 4) {
                return;
            }
            char text[8] = {0};
            int labels = 20;
            if (labels < n) {
                n = labels;
            }
            for (int i = 0; i < n; i++) {
                snprintf(text, 7, "%d", strains[i]);
                if (labelsStrain[i] != NULL) {
                    lv_label_set_text(labelsStrain[i], text);
                }
            }
            if (labelStrainResult != NULL) {
                lv_label_set_text_fmt(labelStrainResult, "#17cc5f %s #", "通过");
            }
        } else {
            char n = 20;
            int labels = 20;
            if (labels < n) {
                n = labels;
            }
            char text[8] = {0};
            for (int i = 0; i < n; i++) {
                snprintf(text, 7, "%d", strains[i]);
                if (labelsStrain[i] != NULL) {
                    lv_label_set_text(labelsStrain[i], text);
                }
            }
            if (labelStrainResult != NULL) {
                lv_label_set_text_fmt(labelStrainResult, "#BD1F30 %s #", "未通过");
            }
        }
        strainTestRuns = 0;
        if (buttonStrain != NULL) {
            lv_obj_clear_state(buttonStrain, LV_STATE_DISABLED);
        }
    }
}

void ModuleTestShowCutter(char state)
{
    if (!IsModuleTestShown()) {
        return;
    }
    if (state != 0) {
        if (labelCutterState != NULL) {
            lv_label_set_text(labelCutterState, "切刀状态： # 已安装切刀#");
        }
    } else if (labelCutterState != NULL) {
        lv_label_set_text(labelCutterState, "切刀状态： 未安装切刀");
    }
    if (cutterTestRuns && state != cutterBefore) {
        if (labelCutterResult != NULL) {
            lv_label_set_text_fmt(labelCutterResult, "#17cc5f %s #", "通过");
        }
        cutterTestRuns = 0;
        system("/usr/bin/beep.sh 0.2");
        if (buttonCutter != NULL) {
            lv_obj_clear_state(buttonCutter, LV_STATE_DISABLED);
        }
    }
    cutterBefore = state;
}

static void AskCutterState(void)
{
    char text[2] = "k";
    CmdSend(27, text, strlen(text) + 1, 0);
}

void ModuleTestShowPressure(const char *json)
{
    if (!IsModuleTestShown()) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_ModuleTest.c:1117", "press_date : %s\n", json);
    if (json != NULL) {
        struct json_object *root = json_tokener_parse(json);
        signed char count = 0;
        memset(strains, 0, 80);
        if (root != NULL && json_object_is_type(root, json_type_array)) {
            count = json_object_array_length(root);
            int most = 20;
            if (most < count) {
                count = most;
            }
            for (int i = 0; i < count; i++) {
                struct json_object *item = json_object_array_get_idx(root, i);
                strains[i] = json_object_get_int(item);
            }
            json_object_put(root);
        }
        GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 1, "l");
    }
}

void ModuleTestShowNozzleFilament(bool empty)
{
    if (imageNozzleFilament == NULL) {
        return;
    }
    char text[256] = {0};
    if (!empty) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "nozzle_fila_full.png");
        if (imageNozzleEmpty != NULL) {
            lv_obj_add_flag(imageNozzleEmpty, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "nozzle_fila_empty.png");
        if (imageNozzleEmpty != NULL) {
            lv_obj_clear_flag(imageNozzleEmpty, LV_OBJ_FLAG_HIDDEN);
        }
    }
    lv_img_set_src(imageNozzleFilament, text);
}

static void LoadFilament(void)
{
    CfsSlot *slot = GetRackSlot();
    char text[20] = {0};
    snprintf(text, sizeof(text), "1%d", slot->minTemp + 10);
    SetPrinterItem(UI_SET_IN_AND_OUT_MATERIAL, strlen(text), text);
}

static void UnloadFilament(void)
{
    CfsSlot *slot = GetRackSlot();
    char text[20] = {0};
    snprintf(text, sizeof(text), "2%d", slot->minTemp + 10);
    SetPrinterItem(UI_SET_IN_AND_OUT_MATERIAL, strlen(text), text);
}

static void LockFilamentButtons(char lock)
{
    if (lock != 0) {
        if (buttonUnload != NULL) {
            lv_obj_add_state(buttonUnload, LV_STATE_DISABLED);
        }
        if (buttonLoad != NULL) {
            lv_obj_add_state(buttonLoad, LV_STATE_DISABLED);
        }
    } else {
        if (buttonUnload != NULL) {
            lv_obj_clear_state(buttonUnload, LV_STATE_DISABLED);
        }
        if (buttonLoad != NULL) {
            lv_obj_clear_state(buttonLoad, LV_STATE_DISABLED);
        }
        if (labelStep != NULL) {
            lv_label_set_text(labelStep, "");
        }
    }
}

static void ShowStep(const char *text)
{
    if (text == NULL) {
        return;
    }
    if (labelStep != NULL) {
        lv_label_set_text(labelStep, text);
    }
}

static void FilamentStepsOver(lv_timer_t *timer)
{
    (void)timer;
    LockFilamentButtons(0);
}

void ModuleTestShowFilamentStep(unsigned char action, unsigned char step)
{
    if (!IsPrintOver() && !IsPrintInPause()) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_ModuleTest.c:1217",
             "--------module test recv proccess flag : %d, proccess : %d", action, step);
    if (hasCfs) {
        if (action == 1) {
            switch (step) {
            case 11:
                LockFilamentButtons(1);
                ShowStep("喷嘴加热");
                break;
            case 12:
                ShowStep("进料中");
                break;
            case 100: {
                ShowStep("进料完成");
                lv_timer_t *timer = lv_timer_create(FilamentStepsOver, 2000, NULL);
                lv_timer_set_repeat_count(timer, 1);
                break;
            }
            default:
                break;
            }
        }
        if (action == 2) {
            switch (step) {
            case 11:
                LockFilamentButtons(1);
                ShowStep("喷嘴加热");
                break;
            case 12:
                ShowStep("切断耗材");
                break;
            case 13:
                ShowStep("请手动抽出料架耗材");
                break;
            case 100: {
                ShowStep("退料完成");
                lv_timer_t *timer = lv_timer_create(FilamentStepsOver, 2000, NULL);
                lv_timer_set_repeat_count(timer, 1);
                break;
            }
            default:
                break;
            }
        }
    } else {
        if (action == 1) {
            switch (step) {
            case 2:
                ShowStep("喷嘴加热");
                break;
            case 4:
                ShowStep("进料中");
                break;
            case 100: {
                ShowStep("进料完成");
                lv_timer_t *timer = lv_timer_create(FilamentStepsOver, 2000, NULL);
                lv_timer_set_repeat_count(timer, 1);
                break;
            }
            default:
                break;
            }
        }
        if (action == 2) {
            switch (step) {
            case 2:
                ShowStep("喷嘴加热");
                break;
            case 4:
                ShowStep("退料准备");
                break;
            case 5:
                ShowStep("退料中");
                break;
            case 100: {
                ShowStep("退料完成");
                lv_timer_t *timer = lv_timer_create(FilamentStepsOver, 2000, NULL);
                lv_timer_set_repeat_count(timer, 1);
                break;
            }
            default:
                break;
            }
        }
    }
}

void ModuleTestShowNozzleTemp(short current, short target)
{
    if (!IsModuleTestShown()) {
        return;
    }
    if (labelTemp == NULL || labelTarget == NULL) {
        return;
    }
    ShowHeating(IsNozzleHeating() != 0);
    char *shownTemp = lv_label_get_text(labelTemp);
    char *shownTarget = lv_label_get_text(labelTarget);
    if (atoi(shownTemp) == current && atoi(shownTarget) == target) {
        return;
    }
    char text[10] = {0};
    sprintf(text, "%d", current);
    char tempMoves = 0;
    char targetMoves = 0;
    if (strlen(shownTemp) != strlen(text)) {
        tempMoves = 1;
    }
    lv_label_set_text(labelTemp, text);
    if (labelHeatingTemp != NULL) {
        lv_label_set_text(labelHeatingTemp, text);
    }
    memset(text, 0, sizeof(text));
    sprintf(text, "%d", target);
    if (strlen(shownTarget) != strlen(text)) {
        targetMoves = 1;
    }
    lv_label_set_text(labelTarget, text);
    if (tempMoves || targetMoves) {
        PlaceHeatingTemps();
        PlaceTemp();
    }
}

static void PlaceTemp(void)
{
    if (labelTemp != NULL && imageTemp != NULL) {
        lv_obj_align_to(labelTemp, imageTemp, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
    }
    if (labelTempUnit != NULL && labelTemp != NULL) {
        lv_obj_align_to(labelTempUnit, labelTemp, LV_ALIGN_OUT_RIGHT_MID, 3, 5);
    }
}

static void PlaceHeatingTemps(void)
{
    if (labelTarget != NULL && imageArrow != NULL) {
        lv_obj_align_to(labelTarget, imageArrow, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    }
    if (labelHeatingUnit != NULL && labelTarget != NULL) {
        lv_obj_align_to(labelHeatingUnit, labelTarget, LV_ALIGN_OUT_RIGHT_MID, 3, 3);
    }
    if (labelHeatingTemp != NULL && imageArrow != NULL) {
        lv_obj_align_to(labelHeatingTemp, imageArrow, LV_ALIGN_OUT_LEFT_MID, -3, 0);
    }
}

static void ShowHeating(bool heating)
{
    if (heating == showsHeating) {
        return;
    }
    showsHeating = heating;
    if (showsHeating != 0) {
        if (panelTemp != NULL) {
            lv_obj_add_flag(panelTemp, LV_OBJ_FLAG_HIDDEN);
        }
        if (panelHeating != NULL) {
            lv_obj_clear_flag(panelHeating, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        if (panelHeating != NULL) {
            lv_obj_add_flag(panelHeating, LV_OBJ_FLAG_HIDDEN);
        }
        if (panelTemp != NULL) {
            lv_obj_clear_flag(panelTemp, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static bool IsModuleTestShown(void)
{
    return lv_scr_act() == ui_screen_ModuleTest;
}
