/* PID test of the nozzle. It heats: Start sends the target to the printer, which then heats the nozzle by itself.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertHotPid.c (0x156aa4-0x159278), 1:1 reference. GPLv3. */
#include "ui_screen_ExpertHotPid.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui_Screen_ExpertMode.h"
#include "ui_Screen_Widgets.h"

typedef enum { PID_SETUP, PID_RUNNING, PID_DONE, PID_CLOSED } PidStage;
lv_obj_t *ui_screen_ExpertHotPid;
static int targetTemp = 240;
static int shownStage;
static lv_obj_t *labelNozzlePIDDetection;
static void *unused1 __attribute__((unused));
static lv_obj_t *panelLine;
static lv_obj_t *imageNozzle;
static lv_obj_t *imageMore;
static lv_obj_t *imageLess;
static lv_obj_t *panelSetup;
static lv_obj_t *labelNozzlePIDCalibrationIs;
static lv_obj_t *buttonStart;
static lv_obj_t *labelStart;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *panelTarget;
static lv_obj_t *labelTarget;
static lv_obj_t *labelUnit;
static lv_obj_t *labelNow;
static lv_obj_t *panelRunning;
static lv_obj_t *labelNozzlePIDCheckAnd;
static lv_obj_t *labelItIsExpectedTo;
static lv_obj_t *imageArrow;
static lv_obj_t *labelRunningTarget;
static lv_obj_t *labelRunningNow;
static void *unused2 __attribute__((unused));
static lv_obj_t *labelBack2;
static lv_obj_t *buttonBack2;
static lv_obj_t *labelBack3;
static lv_obj_t *imageWait;
static lv_obj_t *panelDone;
static lv_obj_t *labelNozzlePIDCheckAnd2;
static lv_obj_t *labelNoAbnormalityDetected;
static lv_obj_t *labelResult;
static lv_obj_t *buttonBack3;
static lv_obj_t *imageDone;
static bool running;

static void ShowStage(PidStage stage);
static bool IsNotRunning(void);

static lv_obj_t *CreateLine(lv_obj_t *parent, unsigned short x, unsigned short y, unsigned short width,
                            unsigned short height, lv_color_t color)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, width);
    lv_obj_set_height(panel, height);
    lv_obj_set_x(panel, x);
    lv_obj_set_y(panel, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    return panel;
}

static lv_obj_t *CreateLabel(lv_obj_t *parent, lv_align_t align, unsigned short width, unsigned short height,
                             unsigned short x, unsigned short y, const char *text, lv_font_t *font, lv_color_t color,
                             lv_opa_t opacity)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_width(label, width);
    lv_obj_set_height(label, height);
    lv_obj_align(label, align, x, y);
    if (text != NULL) {
        lv_label_set_text(label, text);
    }
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, opacity, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
}

static lv_obj_t *CreateFrame(lv_obj_t *parent, unsigned short width, unsigned short height, unsigned short x,
                             unsigned short y, lv_color_t color, lv_opa_t opacity, lv_color_t borderColor,
                             lv_opa_t borderOpacity, lv_coord_t borderWidth)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_size(panel, width, height);
    lv_obj_set_pos(panel, x, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, opacity, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, borderColor, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, borderOpacity, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, borderWidth, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    return panel;
}

static lv_obj_t *CreateButton(lv_obj_t *parent, lv_align_t align, unsigned short width, unsigned short height,
                              unsigned short x, unsigned short y, lv_opa_t opacity, lv_color_t color)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, width, height);
    lv_obj_align(button, align, x, y);
    lv_obj_set_pos(button, x, y);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, opacity, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    return button;
}

static void ui_event_imageMore(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:179", "item_hot_temp_up_event_cb ");
        int most = GetUpdataPara().nozzleTemp;
        if (most <= 179) {
            most = 200;
        }
        if (most <= targetTemp + 9) {
            ShowMsgbox(textMaxTemperatureReached[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        targetTemp += 10;
        char text[32];
        sprintf(text, "%d", targetTemp);
        lv_label_set_text(labelTarget, text);
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:192", "curTargetTempVal = %d", targetTemp);
    }
}

static void ui_event_imageLess(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:208", "item_hot_temp_down_event_cb ");
        if (targetTemp <= 189) {
            ShowMsgbox(textAlreadyMinimumTemperature[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        targetTemp -= 10;
        char text[32];
        sprintf(text, "%d", targetTemp);
        lv_label_set_text(labelTarget, text);
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:217", "curTargetTempVal = %d", targetTemp);
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        ShowStage(3);
        ExpertModeCloseParts();
    }
}

static void ui_event_buttonStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:250", "the print_state:%d ,unable to hotend pid",
                     systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char text[64] = {0};
        snprintf(text, sizeof(text), "1%d", targetTemp);
        SetPrinterItem(UI_SET_AUTO_PID_PARA, strlen(text), text);
        lv_label_set_text_fmt(labelRunningTarget, "%s℃", text);
        ShowStage(1);
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:262", "start the HotPIDtest.");
        SetPrinterItem(UI_SET_AUTO_PID_PARA, 2, "5");
        running = 1;
        lv_obj_add_state(buttonBack2, LV_STATE_DISABLED);
    }
}

static void ui_event_screen_ExpertHotPid(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    char text[32] = {0};
    if (code == LV_EVENT_SCREEN_LOADED) {
        sprintf(text, "%d", targetTemp);
        lv_label_set_text(labelTarget, text);
    }
}

void ui_screen_ExpertHotPid_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_screen_ExpertHotPid = lv_obj_create(ui_Screen_ExpertModeParts);
    lv_obj_clear_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(ui_screen_ExpertHotPid, 720, 480);
    lv_obj_set_style_bg_color(ui_screen_ExpertHotPid, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_screen_ExpertHotPid, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_blend_mode(ui_screen_ExpertHotPid, LV_BLEND_MODE_NORMAL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_screen_ExpertHotPid, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(ui_screen_ExpertHotPid, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_border_width(ui_screen_ExpertHotPid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(ui_screen_ExpertHotPid);
    lv_obj_set_size(panel, 696, 456);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSetup = lv_obj_create(ui_screen_ExpertHotPid);
    lv_obj_set_size(panelSetup, 696, 456);
    lv_obj_clear_flag(panelSetup, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSetup, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSetup, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSetup, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSetup, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelSetup, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panelSetup, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelRunning = lv_obj_create(ui_screen_ExpertHotPid);
    lv_obj_set_size(panelRunning, 696, 456);
    lv_obj_clear_flag(panelRunning, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelRunning, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelRunning, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRunning, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRunning, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelRunning, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panelRunning, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelDone = lv_obj_create(ui_screen_ExpertHotPid);
    lv_obj_set_size(panelDone, 696, 456);
    lv_obj_clear_flag(panelDone, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelDone, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelDone, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelDone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelDone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelDone, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panelDone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzlePIDDetection = CreateLabel(panel, LV_ALIGN_TOP_LEFT, 2001, 33, 25, 20,
                                          textNozzlePIDDetection[GetLanguage()], lv_font28.font, lv_color_hex(0xFFFFFF),
                                          255);
    lv_obj_set_style_text_align(labelNozzlePIDDetection, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelLine = CreateLine(panel, 18, 66, 660, 1, lv_color_hex(0x17CC5F));
    imageNozzle = lv_img_create(panel);
    char text2[64];
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "nuzzle.png");
    lv_img_set_src(imageNozzle, text);
    lv_obj_set_size(imageNozzle, 48, 48);
    lv_obj_align(imageNozzle, LV_ALIGN_TOP_MID, 0, 258);
    lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzle, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    labelNozzlePIDCalibrationIs = CreateLabel(panelSetup, LV_ALIGN_TOP_LEFT, 660, 2001, 32, 90,
                                              textNozzlePIDCalibrationIsExpectedTo[GetLanguage()], lv_font25.font,
                                              lv_color_hex(0xFFFFFF), 255);
    imageMore = lv_img_create(panelSetup);
    lv_img_set_src(imageMore, &ui_img_shared_52x52_1);
    lv_obj_set_size(imageMore, 52, 52);
    lv_obj_set_pos(imageMore, 448, 189);
    lv_obj_add_flag(imageMore, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageMore, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(imageMore, ui_event_imageMore, LV_EVENT_CLICKED, imageMore);
    imageLess = lv_img_create(panelSetup);
    lv_img_set_src(imageLess, &ui_img_shared_52x52_2);
    lv_obj_set_size(imageLess, 52, 52);
    lv_obj_set_pos(imageLess, 196, 189);
    lv_obj_add_flag(imageLess, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLess, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(imageLess, ui_event_imageLess, LV_EVENT_CLICKED, imageMore);
    panelTarget = CreateFrame(panelSetup, 146, 54, 275, 188, lv_color_hex(0x3A3D42), 128, lv_color_hex(0x5E6166), 0, 2);
    sprintf(text2, "%d", targetTemp);
    labelTarget = CreateLabel(panelTarget, LV_ALIGN_TOP_LEFT, 62, 30, 34, 4, text2, lv_font28.font,
                              lv_color_hex(0xFFFFFF), 255);
    labelUnit = CreateLabel(panelTarget, LV_ALIGN_TOP_LEFT, 24, 22, 98, 11, "°C", lv_font22.font,
                            lv_color_hex(0xFFFFFF), 255);
    sprintf(text2, "%d%s", 121, "°C");
    labelNow = CreateLabel(ui_screen_ExpertHotPid, LV_ALIGN_CENTER, 80, 22, 0, 100, text2, lv_font22.font,
                           lv_color_hex(0xFFFFFF), 255);
    buttonStart = CreateButton(panelSetup, LV_ALIGN_TOP_LEFT, 116, 60, 566, 381, 255, lv_color_hex(0x17CC5F));
    labelStart = CreateLabel(buttonStart, LV_ALIGN_CENTER, 116, 30, 0, 0, textStart_1[language], lv_font25.font,
                             lv_color_hex(0xFFFFFF), 255);
    buttonBack = CreateButton(panelSetup, LV_ALIGN_TOP_LEFT, 116, 60, 426, 381, 255, lv_color_hex(0x17CC5F));
    labelBack = CreateLabel(buttonBack, LV_ALIGN_CENTER, 116, 30, 0, 0, textBack[language], lv_font25.font,
                            lv_color_hex(0xFFFFFF), 255);
    labelNozzlePIDCheckAnd = CreateLabel(panelRunning, LV_ALIGN_TOP_MID, 660, 2001, 0, 130,
                                         textNozzlePIDCheckAndCalibrationIn[GetLanguage()], lv_font25.font,
                                         lv_color_hex(0xFFFFFF), 255);
    labelItIsExpectedTo = CreateLabel(panelRunning, LV_ALIGN_TOP_MID, 660, 2001, 0, 190,
                                      textItIsExpectedToTakeA_1[GetLanguage()], lv_font22.font, lv_color_hex(0xFFFFFF),
                                      255);
    imageArrow = lv_img_create(panelRunning);
    lv_img_set_src(imageArrow, &ui_img_shared_16x15);
    lv_obj_set_size(imageArrow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(imageArrow, LV_ALIGN_TOP_MID, 0, 324);
    lv_obj_add_flag(imageArrow, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageArrow, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_ADV_HITTEST);
    labelRunningNow = CreateLabel(panelRunning, LV_ALIGN_TOP_MID, 2001, 30, 0, 0, text2, lv_font22.font,
                                  lv_color_hex(0xFFFFFF), 255);
    lv_obj_align_to(labelRunningNow, imageArrow, LV_ALIGN_OUT_BOTTOM_MID, -50, -20);
    labelRunningTarget = CreateLabel(panelRunning, LV_ALIGN_TOP_MID, 2001, 30, 0, 0, text2, lv_font22.font,
                                     lv_color_hex(0xFFFFFF), 255);
    lv_obj_align_to(labelRunningTarget, imageArrow, LV_ALIGN_OUT_BOTTOM_MID, 50, -20);
    buttonBack2 = CreateButton(panelRunning, LV_ALIGN_TOP_LEFT, 116, 60, 566, 381, 100, lv_color_hex(0x17CC5F));
    labelBack2 = CreateLabel(buttonBack2, LV_ALIGN_CENTER, 116, 30, 0, 0, textBack[language], lv_font25.font,
                             lv_color_hex(0xFFFFFF), 100);
    imageWait = lv_img_create(panelRunning);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "wait.png");
    lv_img_set_src(imageWait, text);
    lv_obj_set_size(imageWait, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(imageWait, LV_ALIGN_TOP_MID, 0, 92);
    lv_obj_add_flag(imageWait, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageWait, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_ADV_HITTEST);
    imageDone = lv_img_create(panelDone);
    lv_img_set_src(imageDone, &ui_img_shared_30x30_2);
    lv_obj_set_size(imageDone, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(imageDone, LV_ALIGN_TOP_MID, 0, 92);
    lv_obj_add_flag(imageDone, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageDone, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_set_style_img_recolor(imageDone, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageDone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzlePIDCheckAnd2 = CreateLabel(panelDone, LV_ALIGN_TOP_MID, 660, 2001, 0, 130,
                                          textNozzlePIDCheckAndCalibrationCompleted[GetLanguage()], lv_font25.font,
                                          lv_color_hex(0xFFFFFF), 255);
    labelNoAbnormalityDetected = CreateLabel(panelDone, LV_ALIGN_TOP_MID, 660, 2001, 0, 190,
                                             textNoAbnormalityDetected_1[GetLanguage()], lv_font22.font,
                                             lv_color_hex(0xFFFFFF), 255);
    labelResult = CreateLabel(panelDone, LV_ALIGN_TOP_MID, 660, 2001, 0, 293, "", lv_font22.font,
                              lv_color_hex(0xFFFFFF), 255);
    lv_obj_align_to(labelResult, imageNozzle, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
    buttonBack3 = CreateButton(panelDone, LV_ALIGN_TOP_LEFT, 116, 60, 566, 381, 255, lv_color_hex(0x17CC5F));
    labelBack3 = CreateLabel(buttonBack3, LV_ALIGN_CENTER, 116, 30, 0, 0, textBack[language], lv_font25.font,
                             lv_color_hex(0xFFFFFF), 255);
    lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(buttonStart, ui_event_buttonStart, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBack3, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_ExpertHotPid, ui_event_screen_ExpertHotPid, LV_EVENT_ALL, NULL);
}

static void ShowStage(PidStage stage)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:498", "--------hot pid cur state %d, proccess %d",
             shownStage, stage);
    if (shownStage != (int)stage) {
        shownStage = stage;
    }
    switch (stage) {
    case 0:
        lv_obj_clear_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_HIDDEN);
        break;
    case 1:
        lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_HIDDEN);
        break;
    case 2:
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertHotPid.c:518", "-----------hot pid finish");
        lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_HIDDEN);
        break;
    default:
        lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_HIDDEN);
        break;
    }
}

void ExpertHotPidRefreshButton(void)
{
    if (!IsPrintIdle()) {
        lv_obj_set_style_bg_color(buttonStart, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_obj_set_style_bg_color(buttonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (IsNotRunning()) {
        ShowStage(0);
    } else {
        ShowStage(shownStage);
    }
}

void ExpertHotPidShowTemp(short current, short target)
{
    if (lv_obj_has_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_HIDDEN)) {
        return;
    }
    lv_label_set_text_fmt(labelNow, "%d℃", current);
    lv_label_set_text_fmt(labelRunningNow, "%d℃", current);
    lv_label_set_text_fmt(labelResult, "%d℃", current);
    lv_label_set_text_fmt(labelRunningTarget, "%d℃", target);
}

void ExpertHotPidShowProgress(void)
{
    if (running) {
        unsigned char language = GetLanguage();
        LV_UNUSED(language);
        if (nozzleTempText[0] != 0) {
            char text[10] = {0};
            snprintf(text, sizeof(text), "%s℃", nozzleTempText);
            lv_label_set_text(labelRunningNow, text);
        }
        if (nozzleTargetText[0] != 0) {
            char text[10] = {0};
            snprintf(text, sizeof(text), "%s℃", nozzleTargetText);
            lv_label_set_text(labelRunningTarget, text);
        }
        if (pidPercent > 99) {
            running = 0;
            lv_obj_clear_state(buttonBack2, LV_STATE_DISABLED);
            ShowStage(2);
        }
    }
}

void ExpertHotPidShowLanguage(void)
{
    if (labelNozzlePIDDetection != NULL) {
        lv_label_set_text(labelNozzlePIDDetection, textNozzlePIDDetection[GetLanguage()]);
    }
    if (labelNozzlePIDCalibrationIs != NULL) {
        lv_label_set_text(labelNozzlePIDCalibrationIs, textNozzlePIDCalibrationIsExpectedTo[GetLanguage()]);
    }
    if (labelStart != NULL) {
        lv_label_set_text(labelStart, textStart_1[GetLanguage()]);
    }
    if (labelBack2 != NULL) {
        lv_label_set_text(labelBack2, textBack[GetLanguage()]);
    }
    if (labelBack != NULL) {
        lv_label_set_text(labelBack, textBack[GetLanguage()]);
    }
    if (labelBack3 != NULL) {
        lv_label_set_text(labelBack3, textBack[GetLanguage()]);
    }
    if (labelNozzlePIDCheckAnd != NULL) {
        lv_label_set_text(labelNozzlePIDCheckAnd, textNozzlePIDCheckAndCalibrationIn[GetLanguage()]);
    }
    if (labelItIsExpectedTo != NULL) {
        lv_label_set_text(labelItIsExpectedTo, textItIsExpectedToTakeA_1[GetLanguage()]);
    }
    if (labelNozzlePIDCheckAnd2 != NULL) {
        lv_label_set_text(labelNozzlePIDCheckAnd2, textNozzlePIDCheckAndCalibrationCompleted[GetLanguage()]);
    }
    if (labelNoAbnormalityDetected != NULL) {
        lv_label_set_text(labelNoAbnormalityDetected, textNoAbnormalityDetected_1[GetLanguage()]);
    }
}

static bool IsNotRunning(void)
{
    return !running;
}
