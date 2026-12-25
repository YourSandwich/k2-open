/* PID test of the bed. It heats: Start sends the target to the printer, which then heats the bed by itself.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertBedPid.c (0x1544e4-0x156aa4), 1:1 reference. GPLv3. */
#include "ui_screen_ExpertBedPid.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_ExpertMode.h"
#include "ui_Screen_Widgets.h"

void *expertBedPidUnused1 = NULL;
lv_obj_t *ui_screen_ExpertBedPid = NULL;
static int target = 60;
static lv_obj_t *labelHotbedpidCalibration;
static void *unused2 __attribute__((unused));
static lv_obj_t *panelLine;
static lv_obj_t *imageBed;
static lv_obj_t *imageMore;
static lv_obj_t *imageLess;
static lv_obj_t *panelSetup;
static lv_obj_t *labelHotbedpidCalibrationIsExpected;
static lv_obj_t *buttonStart;
static lv_obj_t *labelStart;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *panelTarget;
static lv_obj_t *labelTarget;
static lv_obj_t *labelUnit;
static lv_obj_t *labelNow;
static lv_obj_t *panelRunning;
static lv_obj_t *labelHotBedPIDCheck;
static lv_obj_t *labelItIsExpectedTo;
static lv_obj_t *imageArrow;
static lv_obj_t *labelRunningTarget;
static lv_obj_t *labelRunningNow;
static void *unused3 __attribute__((unused));
static lv_obj_t *labelBack2;
static lv_obj_t *buttonBackRunning;
static lv_obj_t *imageWait;
static lv_obj_t *panelDone;
static lv_obj_t *labelHotBedPIDCheck2;
static lv_obj_t *labelNoAbnormalityDetected;
static lv_obj_t *buttonBack2;
static lv_obj_t *imageDone;
static bool running;
static unsigned int shownStage;

static void ShowStage(unsigned int which);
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
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertBedPid.c:172", "item_hot_temp_up_event_cb ");
        if (target > 110) {
            ShowMsgbox(textMaxTemperatureReached[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        target += 10;
        char text[32];
        sprintf(text, "%d", target);
        lv_label_set_text(labelTarget, text);
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertBedPid.c:181", "curBedTargetTempVal = %d", target);
    }
}

static void ui_event_imageLess(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertBedPid.c:196", "item_hot_temp_down_event_cb ");
        if (target <= 29) {
            ShowMsgbox(textAlreadyMinimumTemperature[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        target -= 10;
        char text[32];
        sprintf(text, "%d", target);
        lv_label_set_text(labelTarget, text);
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertBedPid.c:205", "curBedTargetTempVal = %d", target);
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowStage(3);
        ExpertModeCloseParts();
    }
}

static void ui_event_buttonStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        char text[64] = {0};
        snprintf(text, sizeof(text), "3%d", target);
        SetPrinterItem(UI_SET_AUTO_PID_PARA, strlen(text), text);
        lv_label_set_text_fmt(labelRunningTarget, "%s℃", text);
        ShowStage(1);
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertBedPid.c:237", "start the HotPIDtest.");
        SetPrinterItem(UI_SET_AUTO_PID_PARA, 2, "7");
        running = 1;
        lv_obj_add_state(buttonBackRunning, LV_STATE_DISABLED);
    }
}

static void ui_event_screen_ExpertBedPid(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    char text[32] = {0};
    if (code == LV_EVENT_SCREEN_LOADED) {
        sprintf(text, "%d", target);
        lv_label_set_text(labelTarget, text);
    }
}

void ui_screen_ExpertBedPid_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_screen_ExpertBedPid = lv_obj_create(ui_Screen_ExpertModeParts);
    lv_obj_clear_flag(ui_screen_ExpertBedPid, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(ui_screen_ExpertBedPid, 720, 480);
    lv_obj_set_style_bg_color(ui_screen_ExpertBedPid, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_screen_ExpertBedPid, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_blend_mode(ui_screen_ExpertBedPid, LV_BLEND_MODE_NORMAL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_screen_ExpertBedPid, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(ui_screen_ExpertBedPid, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_border_width(ui_screen_ExpertBedPid, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(ui_screen_ExpertBedPid);
    lv_obj_set_size(panel, 696, 456);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSetup = lv_obj_create(ui_screen_ExpertBedPid);
    lv_obj_set_size(panelSetup, 696, 456);
    lv_obj_clear_flag(panelSetup, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSetup, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSetup, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSetup, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSetup, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelSetup, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panelSetup, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelRunning = lv_obj_create(ui_screen_ExpertBedPid);
    lv_obj_set_size(panelRunning, 696, 456);
    lv_obj_clear_flag(panelRunning, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelRunning, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelRunning, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRunning, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRunning, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelRunning, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panelRunning, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelDone = lv_obj_create(ui_screen_ExpertBedPid);
    lv_obj_set_size(panelDone, 696, 456);
    lv_obj_clear_flag(panelDone, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelDone, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelDone, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelDone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelDone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelDone, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_pad_all(panelDone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelHotbedpidCalibration = CreateLabel(panel, LV_ALIGN_TOP_LEFT, 2001, 2001, 25, 20,
                                            textHOTBEDPIDCalibration[GetLanguage()], lv_font22.font,
                                            lv_color_hex(0xFFFFFF), 255);
    panelLine = CreateLine(panel, 18, 66, 660, 1, lv_color_hex(0x17CC5F));
    imageBed = lv_img_create(panel);
    char text2[64];
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "bed.png");
    lv_img_set_src(imageBed, text);
    lv_obj_set_size(imageBed, 48, 48);
    lv_obj_align(imageBed, LV_ALIGN_TOP_MID, 0, 258);
    lv_obj_add_flag(imageBed, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBed, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    labelHotbedpidCalibrationIsExpected = CreateLabel(panelSetup, LV_ALIGN_TOP_LEFT, 660, 2001, 32, 90,
                                                      textHOTBEDPIDCalibrationIsExpectedTo[GetLanguage()],
                                                      lv_font25.font, lv_color_hex(0xFFFFFF), 255);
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
    sprintf(text2, "%d", target);
    labelTarget = CreateLabel(panelTarget, LV_ALIGN_TOP_LEFT, 62, 30, 34, 4, text2, lv_font28.font,
                              lv_color_hex(0xFFFFFF), 255);
    labelUnit = CreateLabel(panelTarget, LV_ALIGN_TOP_LEFT, 24, 22, 98, 11, "°C", lv_font22.font,
                            lv_color_hex(0xFFFFFF), 255);
    sprintf(text2, "%d%s", 121, "°C");
    labelNow = CreateLabel(ui_screen_ExpertBedPid, LV_ALIGN_CENTER, 80, 22, 0, 100, text2, lv_font22.font,
                           lv_color_hex(0xFFFFFF), 255);
    buttonStart = CreateButton(panelSetup, LV_ALIGN_TOP_LEFT, 116, 60, 566, 381, 255, lv_color_hex(0x17CC5F));
    labelStart = CreateLabel(buttonStart, LV_ALIGN_CENTER, 116, 30, 0, 0, textStart_1[language], lv_font25.font,
                             lv_color_hex(0xFFFFFF), 255);
    buttonBack = CreateButton(panelSetup, LV_ALIGN_TOP_LEFT, 116, 60, 426, 381, 255, lv_color_hex(0x17CC5F));
    labelBack = CreateLabel(buttonBack, LV_ALIGN_CENTER, 116, 30, 0, 0, textBack[language], lv_font25.font,
                            lv_color_hex(0xFFFFFF), 255);
    labelHotBedPIDCheck = CreateLabel(panelRunning, LV_ALIGN_TOP_MID, 331, 2001, 0, 130,
                                      textHotBedPIDCheckAndCalibration_1[GetLanguage()], lv_font25.font,
                                      lv_color_hex(0xFFFFFF), 255);
    labelItIsExpectedTo = CreateLabel(panelRunning, LV_ALIGN_TOP_MID, 331, 2001, 0, 180,
                                      textItIsExpectedToTakeA_2[GetLanguage()], lv_font22.font, lv_color_hex(0xFFFFFF),
                                      255);
    imageArrow = lv_img_create(panelRunning);
    lv_img_set_src(imageArrow, &ui_img_shared_16x15);
    lv_obj_set_size(imageArrow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(imageArrow, LV_ALIGN_TOP_MID, 0, 324);
    lv_obj_add_flag(imageArrow, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageArrow, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_ADV_HITTEST);
    sprintf(text2, "%d%s", 12, "°C");
    labelRunningNow = CreateLabel(panelRunning, LV_ALIGN_DEFAULT, 2001, 2001, 170, 244, text2, lv_font22.font,
                                  lv_color_hex(0xFFFFFF), 255);
    lv_obj_align_to(labelRunningNow, imageArrow, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    sprintf(text2, "%d%s", 12, "°C");
    labelRunningTarget = CreateLabel(panelRunning, LV_ALIGN_DEFAULT, 2001, 2001, 318, 244, text2, lv_font22.font,
                                     lv_color_hex(0xFFFFFF), 255);
    lv_obj_align_to(labelRunningTarget, imageArrow, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    buttonBackRunning = CreateButton(panelRunning, LV_ALIGN_TOP_LEFT, 116, 60, 566, 381, 100, lv_color_hex(0x17CC5F));
    buttonBackRunning = CreateLabel(buttonBackRunning, LV_ALIGN_CENTER, 116, 30, 0, 0, textBack[language],
                                    lv_font25.font, lv_color_hex(0xFFFFFF), 100);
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
    lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
    labelHotBedPIDCheck2 = CreateLabel(panelDone, LV_ALIGN_TOP_MID, 331, 2001, 0, 130,
                                       textHotBedPIDCheckAndCalibration_2[GetLanguage()], lv_font25.font,
                                       lv_color_hex(0xFFFFFF), 255);
    labelNoAbnormalityDetected = CreateLabel(panelDone, LV_ALIGN_TOP_MID, 211, 2001, 0, 180,
                                             textNoAbnormalityDetected_2[GetLanguage()], lv_font22.font,
                                             lv_color_hex(0xFFFFFF), 255);
    buttonBack2 = CreateButton(panelDone, LV_ALIGN_TOP_LEFT, 116, 60, 566, 381, 255, lv_color_hex(0x17CC5F));
    labelBack2 = CreateLabel(buttonBack2, LV_ALIGN_CENTER, 116, 30, 0, 0, textBack[language], lv_font25.font,
                             lv_color_hex(0xFFFFFF), 255);
    lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_screen_ExpertBedPid, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(buttonStart, ui_event_buttonStart, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBack2, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_ExpertBedPid, ui_event_screen_ExpertBedPid, LV_EVENT_ALL, NULL);
}

static void ShowStage(unsigned int stage)
{
    if (ui_screen_ExpertBedPid == NULL) {
        return;
    }
    if (stage != shownStage) {
        shownStage = stage;
    }
    switch (stage) {
    case 0:
        lv_obj_clear_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_screen_ExpertBedPid, LV_OBJ_FLAG_HIDDEN);
        break;
    case 1:
        lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_screen_ExpertBedPid, LV_OBJ_FLAG_HIDDEN);
        break;
    case 2:
        lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(ui_screen_ExpertBedPid, LV_OBJ_FLAG_HIDDEN);
        break;
    default:
        lv_obj_add_flag(panelSetup, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelRunning, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelDone, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(labelNow, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(ui_screen_ExpertBedPid, LV_OBJ_FLAG_HIDDEN);
        break;
    }
}

void ExpertBedPidRefreshButton(void)
{
    if (ui_screen_ExpertBedPid == NULL) {
        return;
    }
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

void ExpertBedPidShowTemp(short temp, unsigned short target)
{
    (void)target;
    if (ui_screen_ExpertBedPid == NULL) {
        return;
    }
    lv_label_set_text_fmt(labelNow, "%d℃", temp);
    lv_label_set_text_fmt(labelRunningNow, "%d", temp);
}

void ExpertBedPidShowProgress(void)
{
    if (ui_screen_ExpertBedPid == NULL) {
        return;
    }
    if (running) {
        if (bedTempText[0] != 0) {
            char text[10] = {0};
            snprintf(text, sizeof(text), "%s℃", bedTempText);
            lv_label_set_text(labelRunningNow, text);
        }
        if (bedTargetText[0] != 0) {
            char text[10] = {0};
            snprintf(text, sizeof(text), "%s℃", bedTargetText);
            lv_label_set_text(labelRunningTarget, text);
        }
        if (pidPercent > 99) {
            running = 0;
            lv_obj_clear_state(buttonBackRunning, LV_STATE_DISABLED);
            ShowStage(2);
        }
    }
}

void ExpertBedPidShowLanguage(void)
{
    if (ui_screen_ExpertBedPid == NULL) {
        return;
    }
    if (labelHotbedpidCalibration != NULL) {
        lv_label_set_text(labelHotbedpidCalibration, textHOTBEDPIDCalibration[GetLanguage()]);
    }
    if (labelHotbedpidCalibrationIsExpected != NULL) {
        lv_label_set_text(labelHotbedpidCalibrationIsExpected, textHOTBEDPIDCalibrationIsExpectedTo[GetLanguage()]);
    }
    if (labelStart != NULL) {
        lv_label_set_text(labelStart, textStart_1[GetLanguage()]);
    }
    if (labelBack != NULL) {
        lv_label_set_text(labelBack, textBack[GetLanguage()]);
    }
    if (buttonBackRunning != NULL) {
        lv_label_set_text(buttonBackRunning, textBack[GetLanguage()]);
    }
    if (labelHotBedPIDCheck != NULL) {
        lv_label_set_text(labelHotBedPIDCheck, textHotBedPIDCheckAndCalibration_1[GetLanguage()]);
    }
    if (labelItIsExpectedTo != NULL) {
        lv_label_set_text(labelItIsExpectedTo, textItIsExpectedToTakeA_2[GetLanguage()]);
    }
    if (labelHotBedPIDCheck2 != NULL) {
        lv_label_set_text(labelHotBedPIDCheck2, textHotBedPIDCheckAndCalibration_2[GetLanguage()]);
    }
    if (labelNoAbnormalityDetected != NULL) {
        lv_label_set_text(labelNoAbnormalityDetected, textNoAbnormalityDetected_2[GetLanguage()]);
    }
    if (labelBack2 != NULL) {
        lv_label_set_text(labelBack2, textBack[GetLanguage()]);
    }
}

static bool IsNotRunning(void)
{
    return !running;
}
