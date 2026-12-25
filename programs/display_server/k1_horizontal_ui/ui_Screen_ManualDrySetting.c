/* Dry filament in a CFS 2: temperature, time, start and stop. The page heats a chamber of the box.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_ManualDrySetting.c (0xbc608-0xcbcf4), 1:1 reference. GPLv3. */
#include "ui_Screen_ManualDrySetting.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_numbers_keys.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

/* Stock calls ColorBoxGetBox here without a prototype, so its result is an int. */
int ColorBoxGetBoxAsInt(void) __asm__("ColorBoxGetBox");

typedef struct DryLimits {
    char type[32];
    unsigned char maxTemp;
    unsigned char minTemp;
    unsigned char maxTime;
    unsigned char minTime;
    unsigned char temp;
    unsigned char time;
} DryLimits;
lv_obj_t *ui_Screen_ManualDrySetting;
static unsigned char isLeft = 1;
static unsigned short lowestTemp = 45;
static unsigned short highestTemp = 85;
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonAboutTheHumidity;
static lv_obj_t *labelAboutTheHumidity;
static lv_obj_t *labelCurrent;
static lv_obj_t *imageHumidity;
static lv_obj_t *labelHumidity;
static lv_obj_t *labelHumidityUnit;
static lv_obj_t *labelTemp;
static lv_obj_t *labelTempUnit;
static lv_obj_t *labelPleaseExtractTheFilament;
static lv_obj_t *panelPutAwayHelp;
static lv_obj_t *labelPleaseSetTheRight;
static lv_obj_t *panelSecondDot;
static lv_obj_t *panelTemperatureHelp;
static lv_obj_t *labelInChamberFilamentStatus;
static lv_obj_t *panelChamber;
static lv_obj_t *panelChamberName;
static lv_obj_t *labelChamberName;
static lv_obj_t *panelFirstFilament;
static lv_obj_t *labelFirstFilament;
static lv_obj_t *imageFirstFilament;
static lv_obj_t *panelSecondFilament;
static lv_obj_t *labelSecondFilament;
static lv_obj_t *imageSecondFilament;
static lv_obj_t *panelRight;
static lv_obj_t *panelDryingSettings;
static lv_obj_t *labelFilamentDryingSettings;
static lv_obj_t *dropdownFirst;
static lv_obj_t *dropdownSecond;
static lv_obj_t *panelTemp;
static lv_obj_t *labelSetTemp;
static lv_obj_t *panelHours;
static lv_obj_t *labelSetHours;
static lv_obj_t *panelNoPower;
static lv_obj_t *imageNoPower;
static lv_obj_t *labelInsufficientPowerPleaseConnect;
static lv_obj_t *imagePower;
static lv_obj_t *labelBox;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *buttonStartDrying;
static lv_obj_t *labelStartDrying;
static lv_obj_t *panelProgress;
static lv_obj_t *panelProgressHead;
static lv_obj_t *labelDrying2;
static lv_obj_t *buttonSettings;
static lv_obj_t *labelSettings;
static lv_obj_t *panelChamberPicture;
static lv_obj_t *imageChamber;
static lv_obj_t *imageProgressHumidity;
static lv_obj_t *labelProgressHumidity;
static lv_obj_t *labelProgressHumidityUnit;
static lv_obj_t *imageProgressTemp;
static lv_obj_t *labelProgressTemp;
static lv_obj_t *labelProgressTempUnit;
static lv_obj_t *labelProgressChamber;
static lv_obj_t *labelProgress;
static lv_obj_t *barProgress;
static lv_obj_t *imageTimeLeft;
static lv_obj_t *labelTimeLeft;
static lv_obj_t *buttonStop;
static lv_obj_t *labelStop;
static lv_obj_t *buttonProgressBack;
static lv_obj_t *labelProgressBack;
static lv_obj_t *buttonStartDrying2;
static lv_obj_t *labelStartDrying2;
static lv_obj_t *labelRunningTemp;
static lv_obj_t *buttonChange;
static lv_obj_t *dropdownRunningFirst;
static lv_obj_t *dropdownRunningSecond;
static bool isDrying;
static bool isLeftDrying;
static bool isRightDrying;
static unsigned char shownBox;
static DryLimits *dryLimits;
static unsigned short limitCount;
static DryLimits firstLimits;
static DryLimits secondLimits;
static unsigned char isFromSecond;
static unsigned char styledRunningFirst;
static unsigned char styledRunningSecond;
static unsigned int timeLeft;
static unsigned char progress;
static unsigned short setTemp;
static unsigned char setHours;
static bool hasPower;
static char shownPicture;
static unsigned char styledFirst;
static lv_style_t firstSelectedStyle;
static lv_style_t firstListStyle;
static lv_style_t firstScrollbarStyle;
static unsigned char styledSecond;
static lv_style_t secondSelectedStyle;
static lv_style_t secondListStyle;
static lv_style_t secondScrollbarStyle;
static lv_style_t runningFirstSelectedStyle;
static lv_style_t runningFirstListStyle;
static lv_style_t runningFirstScrollbarStyle;
static lv_style_t runningSecondSelectedStyle;
static lv_style_t runningSecondListStyle;
static lv_style_t runningSecondScrollbarStyle;

static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_buttonAboutTheHumidity(lv_event_t *e);
static void ui_event_buttonStartDrying(lv_event_t *e);
static void ui_event_Screen_ManualDrySetting(lv_event_t *e);
static void ui_event_buttonStartDrying2(lv_event_t *e);
static void ui_event_buttonStop(lv_event_t *e);
static void ui_event_buttonSettings(lv_event_t *e);
static void ShowProgress(bool drying);
static lv_color_t HumidityColor(unsigned char humidity);
static bool GetHumidityPicture(unsigned char humidity, char *path, unsigned short size);
static void EnableStart(bool canStart);
static void ShowPowerHint(bool isMissing);
static bool ReadLimits(char *options, int size);
static void ShowTempAndTime(void);
static unsigned char CheckTemp(void);
static void UpdateStartButton(lv_obj_t *button);
static void ShowClimate(void);
static void ShowTimeLeft(void);
static void ShowRunningSettings(void);
static void ShowPutAwayHelp(void);
static void ShowTemperatureHelp(void);
static void ShowRunningTemp(void);
static void ShowDryingPicture(bool drying, bool isLeftDrying, bool isRightDrying, bool leftFan, bool rightFan);
static void CheckDryingEnd(bool left, bool right, unsigned char leftReason, unsigned char rightReason);
static bool IsTempRangeValid(void);
static int ShowChamberPicture(void);
static void SelectFirstLimits(void);
static bool CombineLimits(DryLimits *first, DryLimits *second);
static void StopDrying(void);
static void CancelStop(void);

static void SetTemp(void *digits)
{
    char *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL)
            *point = '\0';
        setTemp = atoi(text);
        if (labelSetTemp != NULL)
            lv_label_set_text_fmt(labelSetTemp, "%d ℃", setTemp);
        UpdateStartButton(buttonStartDrying);
    }
}

static void SetHours(void *digits)
{
    char *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL)
            *point = '\0';
        setHours = atoi(text);
        if (labelSetHours != NULL)
            lv_label_set_text_fmt(labelSetHours, "%d h", setHours);
    }
}

static void SetRunningTemp(void *digits)
{
    char *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL)
            *point = '\0';
        setTemp = atoi(text);
        if (labelRunningTemp != NULL)
            lv_label_set_text_fmt(labelRunningTemp, "%d ℃", setTemp);
        UpdateStartButton(buttonChange);
    }
}

static void ui_event_temp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (!IsTempRangeValid()) {
            ShowMsgbox(textFilamentTemperatureRangesDoNotOverlap[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s #%x %d~%d# ℃", textInputRange_1[GetLanguage()], 0x17CC5F, lowestTemp,
                 highestTemp);
        ShowNumberKeys(text, highestTemp, lowestTemp, SetTemp, PrintHomeTouchTone, 320, 0, 0);
    }
}

static void ui_event_hours(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s #%x %d~%d# h", textInputRange_1[GetLanguage()], 0x17CC5F, 1, 24);
        ShowNumberKeys(text, 24, 1, SetHours, PrintHomeTouchTone, 320, 0, 0);
    }
}

static void ui_event_putAwayHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ShowPutAwayHelp();
}

static void ui_event_temperatureHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ShowTemperatureHelp();
}

static void ui_event_firstFilament(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        int selected = lv_dropdown_get_selected(dropdownFirst);
        if (selected >= 0 && selected < limitCount && dryLimits != NULL) {
            firstLimits = dryLimits[selected];
            CombineLimits(&firstLimits, &secondLimits);
            ShowTempAndTime();
            UpdateStartButton(buttonStartDrying);
        }
    } else if (code == LV_EVENT_READY) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:306", "----------------------ready");
        isFromSecond = 0;
        if (styledFirst != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        styledFirst++;
        if (firstSelectedStyle.prop_cnt > 1) {
            lv_style_reset(&firstSelectedStyle);
        } else {
            lv_style_init(&firstSelectedStyle);
        }
        lv_style_set_radius(&firstSelectedStyle, 0);
        lv_style_set_bg_color(&firstSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_bg_grad_dir(&firstSelectedStyle, LV_GRAD_DIR_NONE);
        lv_style_set_bg_opa(&firstSelectedStyle, 255);
        lv_style_set_border_color(&firstSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_border_width(&firstSelectedStyle, 0);
        lv_style_set_text_color(&firstSelectedStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&firstSelectedStyle, lv_font25.font);
        lv_obj_add_style(list, &firstSelectedStyle, LV_PART_SELECTED | LV_STATE_FOCUSED);
        lv_obj_add_style(list, &firstSelectedStyle, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_add_style(list, &firstSelectedStyle, LV_PART_SELECTED | LV_STATE_CHECKED);
        if (firstListStyle.prop_cnt > 1) {
            lv_style_reset(&firstListStyle);
        } else {
            lv_style_init(&firstListStyle);
        }
        lv_style_set_radius(&firstListStyle, 0);
        lv_style_set_bg_color(&firstListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&firstListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&firstListStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&firstListStyle, 255);
        lv_style_set_border_color(&firstListStyle, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&firstListStyle, 0);
        lv_style_set_text_color(&firstListStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&firstListStyle, lv_font25.font);
        lv_style_set_max_height(&firstListStyle, 150);
        lv_obj_add_style(list, &firstListStyle, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (firstScrollbarStyle.prop_cnt > 1) {
            lv_style_reset(&firstScrollbarStyle);
        } else {
            lv_style_init(&firstScrollbarStyle);
        }
        lv_style_set_radius(&firstScrollbarStyle, 3);
        lv_style_set_bg_grad_color(&firstScrollbarStyle, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&firstScrollbarStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&firstScrollbarStyle, 0);
        lv_obj_add_style(list, &firstScrollbarStyle, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

static void ui_event_secondFilament(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        int selected = lv_dropdown_get_selected(dropdownSecond);
        if (selected >= 0 && selected < limitCount && dryLimits != NULL) {
            secondLimits = dryLimits[selected];
            CombineLimits(&firstLimits, &secondLimits);
            ShowTempAndTime();
            UpdateStartButton(buttonStartDrying);
        }
    } else if (code == LV_EVENT_READY) {
        isFromSecond = 1;
        if (styledSecond != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        styledSecond++;
        if (secondSelectedStyle.prop_cnt > 1) {
            lv_style_reset(&secondSelectedStyle);
        } else {
            lv_style_init(&secondSelectedStyle);
        }
        lv_style_set_radius(&secondSelectedStyle, 0);
        lv_style_set_bg_color(&secondSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_bg_grad_dir(&secondSelectedStyle, LV_GRAD_DIR_NONE);
        lv_style_set_bg_opa(&secondSelectedStyle, 255);
        lv_style_set_border_color(&secondSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_border_width(&secondSelectedStyle, 0);
        lv_style_set_text_color(&secondSelectedStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&secondSelectedStyle, lv_font25.font);
        lv_obj_add_style(list, &secondSelectedStyle, LV_PART_SELECTED | LV_STATE_FOCUSED);
        lv_obj_add_style(list, &secondSelectedStyle, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_add_style(list, &secondSelectedStyle, LV_PART_SELECTED | LV_STATE_CHECKED);
        if (secondListStyle.prop_cnt > 1) {
            lv_style_reset(&secondListStyle);
        } else {
            lv_style_init(&secondListStyle);
        }
        lv_style_set_radius(&secondListStyle, 0);
        lv_style_set_bg_color(&secondListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&secondListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&secondListStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&secondListStyle, 255);
        lv_style_set_border_color(&secondListStyle, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&secondListStyle, 0);
        lv_style_set_text_color(&secondListStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&secondListStyle, lv_font25.font);
        lv_style_set_max_height(&secondListStyle, 150);
        lv_obj_add_style(list, &secondListStyle, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (secondScrollbarStyle.prop_cnt > 1) {
            lv_style_reset(&secondScrollbarStyle);
        } else {
            lv_style_init(&secondScrollbarStyle);
        }
        lv_style_set_radius(&secondScrollbarStyle, 3);
        lv_style_set_bg_grad_color(&secondScrollbarStyle, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&secondScrollbarStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&secondScrollbarStyle, 0);
        lv_obj_add_style(list, &secondScrollbarStyle, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

void ui_Screen_ManualDrySetting_screen_init(void)
{
    ui_Screen_ManualDrySetting = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_ManualDrySetting, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    panelNavigation = lv_obj_create(ui_Screen_ManualDrySetting);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHome = lv_img_create(panelNavigation);
    lv_img_set_src(imageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(imageHome, 80);
    lv_obj_set_height(imageHome, 96);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageAxisMove, &ui_img_shared_80x96_6);
    lv_obj_set_width(imageAxisMove, 80);
    lv_obj_set_height(imageAxisMove, 96);
    lv_obj_set_x(imageAxisMove, 0);
    lv_obj_set_y(imageAxisMove, 96);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_set_x(imageFiles, 0);
    lv_obj_set_y(imageFiles, 192);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_9);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, 96);
    lv_obj_set_x(imageSettings, 0);
    lv_obj_set_y(imageSettings, 288);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, 96);
    lv_obj_set_x(imageService, 0);
    lv_obj_set_y(imageService, 384);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBody = lv_obj_create(ui_Screen_ManualDrySetting);
    lv_obj_set_width(panelBody, 720);
    lv_obj_set_height(panelBody, 480);
    lv_obj_set_x(panelBody, 80);
    lv_obj_set_y(panelBody, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_width(panelContent, 696);
    lv_obj_set_height(panelContent, 456);
    lv_obj_set_x(panelContent, -1);
    lv_obj_set_y(panelContent, 0);
    lv_obj_set_align(panelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_HIDDEN);
    panelTitle = lv_obj_create(panelContent);
    lv_obj_set_width(panelTitle, 665);
    lv_obj_set_height(panelTitle, 65);
    lv_obj_set_x(panelTitle, 18);
    lv_obj_set_y(panelTitle, 0);
    lv_obj_clear_flag(panelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(panelTitle);
    lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTitle, 7);
    lv_obj_set_y(labelTitle, -15);
    lv_obj_set_align(labelTitle, LV_ALIGN_BOTTOM_LEFT);
    lv_label_set_text(labelTitle, textDrying_2[language]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonAboutTheHumidity = lv_btn_create(panelTitle);
    lv_obj_set_width(buttonAboutTheHumidity, 144);
    lv_obj_set_height(buttonAboutTheHumidity, 56);
    lv_obj_add_flag(buttonAboutTheHumidity, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonAboutTheHumidity, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonAboutTheHumidity, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonAboutTheHumidity, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonAboutTheHumidity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonAboutTheHumidity, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonAboutTheHumidity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonAboutTheHumidity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonAboutTheHumidity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonAboutTheHumidity, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonAboutTheHumidity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonAboutTheHumidity, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonAboutTheHumidity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonAboutTheHumidity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonAboutTheHumidity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonAboutTheHumidity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(buttonAboutTheHumidity, LV_ALIGN_BOTTOM_RIGHT, -2, -4);
    lv_obj_set_style_border_color(buttonAboutTheHumidity, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonAboutTheHumidity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonAboutTheHumidity, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelAboutTheHumidity = lv_label_create(buttonAboutTheHumidity);
    lv_obj_set_width(labelAboutTheHumidity, lv_pct(100));
    lv_obj_set_height(labelAboutTheHumidity, LV_SIZE_CONTENT);
    lv_obj_set_align(labelAboutTheHumidity, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelAboutTheHumidity, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelAboutTheHumidity, textAboutTheHumidity[language]);
    lv_obj_set_style_text_align(labelAboutTheHumidity, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAboutTheHumidity, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelAboutTheHumidity, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCurrent = lv_label_create(panelTitle);
    lv_obj_set_width(labelCurrent, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCurrent, 30);
    lv_obj_set_align(labelCurrent, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(labelCurrent, -306);
    lv_obj_set_y(labelCurrent, 18);
    lv_label_set_long_mode(labelCurrent, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelCurrent, textCurrent[language]);
    lv_obj_set_style_text_align(labelCurrent, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCurrent, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelCurrent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCurrent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_normal.png");
    imageHumidity = CreateImage(panelTitle, path, 366, 22, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    labelHumidity = lv_label_create(panelTitle);
    lv_obj_set_width(labelHumidity, 50);
    lv_obj_set_height(labelHumidity, 36);
    lv_obj_set_align(labelHumidity, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelHumidity, 367);
    lv_obj_set_y(labelHumidity, 13);
    lv_label_set_long_mode(labelHumidity, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelHumidity, "56");
    lv_obj_set_style_text_align(labelHumidity, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHumidity, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelHumidity, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHumidity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelHumidityUnit = lv_label_create(panelTitle);
    lv_obj_set_width(labelHumidityUnit, LV_SIZE_CONTENT);
    lv_obj_set_height(labelHumidityUnit, 30);
    lv_obj_set_align(labelHumidityUnit, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelHumidityUnit, 420);
    lv_obj_set_y(labelHumidityUnit, 20);
    lv_label_set_long_mode(labelHumidityUnit, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelHumidityUnit, "%RH");
    lv_obj_set_style_text_align(labelHumidityUnit, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHumidityUnit, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelHumidityUnit, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHumidityUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTemp = lv_label_create(panelTitle);
    lv_obj_set_width(labelTemp, 30);
    lv_obj_set_height(labelTemp, 30);
    lv_obj_set_align(labelTemp, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelTemp, 463);
    lv_obj_set_y(labelTemp, 18);
    lv_label_set_long_mode(labelTemp, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelTemp, "56");
    lv_obj_set_style_text_align(labelTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTemp, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTempUnit = lv_label_create(panelTitle);
    lv_obj_set_width(labelTempUnit, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTempUnit, 30);
    lv_obj_set_align(labelTempUnit, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelTempUnit, 493);
    lv_obj_set_y(labelTempUnit, 20);
    lv_label_set_long_mode(labelTempUnit, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelTempUnit, "℃");
    lv_obj_set_style_text_align(labelTempUnit, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTempUnit, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTempUnit, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTempUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *firstDot = lv_obj_create(panelContent);
    lv_obj_set_width(firstDot, 6);
    lv_obj_set_height(firstDot, 6);
    lv_obj_set_x(firstDot, 19);
    lv_obj_set_y(firstDot, 98);
    lv_obj_clear_flag(firstDot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(firstDot, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(firstDot, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(firstDot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(firstDot, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(firstDot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPleaseExtractTheFilament = lv_label_create(panelContent);
    lv_obj_set_width(labelPleaseExtractTheFilament, 264);
    lv_obj_set_height(labelPleaseExtractTheFilament, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPleaseExtractTheFilament, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelPleaseExtractTheFilament, 31);
    lv_obj_set_y(labelPleaseExtractTheFilament, 88);
    lv_label_set_long_mode(labelPleaseExtractTheFilament, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelPleaseExtractTheFilament, textPleaseExtractTheFilamentIntoThe[language]);
    lv_obj_set_style_text_align(labelPleaseExtractTheFilament, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPleaseExtractTheFilament, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPleaseExtractTheFilament, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPleaseExtractTheFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelPleaseExtractTheFilament, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPutAwayHelp = lv_obj_create(panelContent);
    lv_obj_set_width(panelPutAwayHelp, 24);
    lv_obj_set_height(panelPutAwayHelp, 24);
    lv_obj_set_x(panelPutAwayHelp, 288);
    lv_obj_set_y(panelPutAwayHelp, 89);
    lv_obj_clear_flag(panelPutAwayHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPutAwayHelp, 24, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPutAwayHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPutAwayHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPutAwayHelp, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPutAwayHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelPutAwayHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPutAwayHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPutAwayHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(panelPutAwayHelp, 10);
    lv_obj_t *putAwayMark = lv_label_create(panelPutAwayHelp);
    lv_obj_set_width(putAwayMark, LV_SIZE_CONTENT);
    lv_obj_set_height(putAwayMark, LV_SIZE_CONTENT);
    lv_obj_set_align(putAwayMark, LV_ALIGN_CENTER);
    lv_label_set_long_mode(putAwayMark, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(putAwayMark, "?");
    lv_obj_set_style_text_align(putAwayMark, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(putAwayMark, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(putAwayMark, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(putAwayMark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSecondDot = lv_obj_create(panelContent);
    lv_obj_set_width(panelSecondDot, 6);
    lv_obj_set_height(panelSecondDot, 6);
    lv_obj_set_x(panelSecondDot, 19);
    lv_obj_set_y(panelSecondDot, 141);
    lv_obj_clear_flag(panelSecondDot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSecondDot, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSecondDot, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSecondDot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSecondDot, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSecondDot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPleaseSetTheRight = lv_label_create(panelContent);
    lv_obj_set_width(labelPleaseSetTheRight, 264);
    lv_obj_set_height(labelPleaseSetTheRight, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPleaseSetTheRight, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelPleaseSetTheRight, 31);
    lv_obj_set_y(labelPleaseSetTheRight, 129);
    lv_label_set_long_mode(labelPleaseSetTheRight, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelPleaseSetTheRight, textPleaseSetTheRightTemperatureFor[language]);
    lv_obj_set_style_text_align(labelPleaseSetTheRight, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPleaseSetTheRight, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPleaseSetTheRight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPleaseSetTheRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelPleaseSetTheRight, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTemperatureHelp = lv_obj_create(panelContent);
    lv_obj_set_width(panelTemperatureHelp, 24);
    lv_obj_set_height(panelTemperatureHelp, 24);
    lv_obj_set_x(panelTemperatureHelp, 288);
    lv_obj_set_y(panelTemperatureHelp, 130);
    lv_obj_clear_flag(panelTemperatureHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTemperatureHelp, 24, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTemperatureHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTemperatureHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTemperatureHelp, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTemperatureHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTemperatureHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTemperatureHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTemperatureHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(panelTemperatureHelp, 10);
    lv_obj_t *temperatureMark = lv_label_create(panelTemperatureHelp);
    lv_obj_set_width(temperatureMark, LV_SIZE_CONTENT);
    lv_obj_set_height(temperatureMark, LV_SIZE_CONTENT);
    lv_obj_set_align(temperatureMark, LV_ALIGN_CENTER);
    lv_label_set_long_mode(temperatureMark, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(temperatureMark, "?");
    lv_obj_set_style_text_align(temperatureMark, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(temperatureMark, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(temperatureMark, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(temperatureMark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelInChamberFilamentStatus = lv_label_create(panelContent);
    lv_obj_set_width(labelInChamberFilamentStatus, 360);
    lv_obj_set_height(labelInChamberFilamentStatus, LV_SIZE_CONTENT);
    lv_obj_set_align(labelInChamberFilamentStatus, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelInChamberFilamentStatus, 24);
    lv_obj_set_y(labelInChamberFilamentStatus, 267);
    lv_label_set_long_mode(labelInChamberFilamentStatus, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelInChamberFilamentStatus, textInChamberFilamentStatus[language]);
    lv_obj_set_style_text_align(labelInChamberFilamentStatus, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelInChamberFilamentStatus, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelInChamberFilamentStatus, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelInChamberFilamentStatus, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelInChamberFilamentStatus, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelChamber = lv_obj_create(panelContent);
    lv_obj_set_width(panelChamber, 178);
    lv_obj_set_height(panelChamber, 122);
    lv_obj_set_x(panelChamber, 24);
    lv_obj_set_y(panelChamber, 322);
    lv_obj_clear_flag(panelChamber, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelChamber, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelChamber, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelChamber, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelChamber, lv_color_hex(0x666666), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelChamber, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelChamberName = lv_obj_create(panelChamber);
    lv_obj_set_width(panelChamberName, 178);
    lv_obj_set_height(panelChamberName, 35);
    lv_obj_set_x(panelChamberName, 0);
    lv_obj_set_y(panelChamberName, -2);
    lv_obj_clear_flag(panelChamberName, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelChamberName, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelChamberName, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelChamberName, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelChamberName, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelChamberName, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(panelChamberName, &ui_img_ManualDrySetting_178x35, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelChamberName = lv_label_create(panelChamberName);
    lv_obj_set_width(labelChamberName, lv_pct(98));
    lv_obj_set_height(labelChamberName, LV_SIZE_CONTENT);
    lv_obj_set_align(labelChamberName, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelChamberName, LV_LABEL_LONG_WRAP);
    lv_label_set_text_fmt(labelChamberName, "CFS 2-1 L%s", textChamber[GetLanguage()]);
    lv_obj_set_style_text_align(labelChamberName, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChamberName, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelChamberName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChamberName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFirstFilament = lv_obj_create(panelChamber);
    lv_obj_set_width(panelFirstFilament, 52);
    lv_obj_set_height(panelFirstFilament, 70);
    lv_obj_set_align(panelFirstFilament, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_set_x(panelFirstFilament, 22);
    lv_obj_set_y(panelFirstFilament, -7);
    lv_obj_clear_flag(panelFirstFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFirstFilament, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFirstFilament, lv_color_hex(0x666666), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFirstFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFirstFilament, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFirstFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFirstFilament = lv_label_create(panelFirstFilament);
    lv_obj_set_width(labelFirstFilament, lv_pct(96));
    lv_obj_set_height(labelFirstFilament, LV_SIZE_CONTENT);
    lv_obj_set_align(labelFirstFilament, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(labelFirstFilament, LV_LABEL_LONG_WRAP);
    lv_obj_set_y(labelFirstFilament, 7);
    lv_label_set_text(labelFirstFilament, "PLA");
    lv_obj_set_style_text_align(labelFirstFilament, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFirstFilament, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelFirstFilament, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFirstFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cabin_mater_normal.png");
    imageFirstFilament = lv_img_create(panelFirstFilament);
    lv_img_set_src(imageFirstFilament, path);
    lv_obj_set_width(imageFirstFilament, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFirstFilament, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageFirstFilament, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFirstFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageFirstFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(imageFirstFilament, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_y(imageFirstFilament, -7);
    panelSecondFilament = lv_obj_create(panelChamber);
    lv_obj_set_width(panelSecondFilament, 52);
    lv_obj_set_height(panelSecondFilament, 70);
    lv_obj_set_align(panelSecondFilament, LV_ALIGN_BOTTOM_RIGHT);
    lv_obj_set_x(panelSecondFilament, -22);
    lv_obj_set_y(panelSecondFilament, -7);
    lv_obj_clear_flag(panelSecondFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSecondFilament, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSecondFilament, lv_color_hex(0x666666), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSecondFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSecondFilament, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSecondFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSecondFilament = lv_label_create(panelSecondFilament);
    lv_obj_set_width(labelSecondFilament, lv_pct(96));
    lv_obj_set_height(labelSecondFilament, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSecondFilament, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(labelSecondFilament, LV_LABEL_LONG_WRAP);
    lv_obj_set_y(labelSecondFilament, 7);
    lv_label_set_text(labelSecondFilament, "PLA");
    lv_obj_set_style_text_align(labelSecondFilament, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSecondFilament, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSecondFilament, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSecondFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cabin_mater_normal.png");
    imageSecondFilament = lv_img_create(panelSecondFilament);
    lv_img_set_src(imageSecondFilament, path);
    lv_obj_set_width(imageSecondFilament, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSecondFilament, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageSecondFilament, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSecondFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSecondFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(imageSecondFilament, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_y(imageSecondFilament, -7);
    lv_obj_t *line = lv_obj_create(panelContent);
    lv_obj_set_width(line, 1);
    lv_obj_set_height(line, 274);
    lv_obj_set_x(line, 396);
    lv_obj_set_y(line, 86);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(line, lv_color_hex(0x606060), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(line, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelRight = lv_obj_create(panelContent);
    lv_obj_set_width(panelRight, 300);
    lv_obj_set_height(panelRight, 278);
    lv_obj_set_x(panelRight, 398);
    lv_obj_set_y(panelRight, 86);
    lv_obj_clear_flag(panelRight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelRight, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRight, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelDryingSettings = lv_obj_create(panelRight);
    lv_obj_set_width(panelDryingSettings, 300);
    lv_obj_set_height(panelDryingSettings, 234);
    lv_obj_set_x(panelDryingSettings, 0);
    lv_obj_set_y(panelDryingSettings, 0);
    lv_obj_clear_flag(panelDryingSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelDryingSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelDryingSettings, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelDryingSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelDryingSettings, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelDryingSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFilamentDryingSettings = lv_label_create(panelDryingSettings);
    lv_obj_set_width(labelFilamentDryingSettings, lv_pct(100));
    lv_obj_set_height(labelFilamentDryingSettings, LV_SIZE_CONTENT);
    lv_obj_set_align(labelFilamentDryingSettings, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(labelFilamentDryingSettings, LV_LABEL_LONG_WRAP);
    lv_obj_set_y(labelFilamentDryingSettings, 0);
    lv_label_set_text(labelFilamentDryingSettings, textFilamentDryingSettings[language]);
    lv_obj_set_style_text_align(labelFilamentDryingSettings, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFilamentDryingSettings, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelFilamentDryingSettings, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFilamentDryingSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelFilamentDryingSettings, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *boxFilaments = lv_obj_create(panelDryingSettings);
    lv_obj_set_width(boxFilaments, 260);
    lv_obj_set_height(boxFilaments, 52);
    lv_obj_set_align(boxFilaments, LV_ALIGN_TOP_MID);
    lv_obj_set_y(boxFilaments, 51);
    lv_obj_clear_flag(boxFilaments, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(boxFilaments, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(boxFilaments, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(boxFilaments, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(boxFilaments, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(boxFilaments, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(boxFilaments, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(boxFilaments, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(boxFilaments, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(boxFilaments, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    dropdownFirst = lv_dropdown_create(boxFilaments);
    lv_obj_set_width(dropdownFirst, 127);
    lv_obj_set_height(dropdownFirst, 52);
    lv_obj_align(dropdownFirst, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(dropdownFirst, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownFirst, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownFirst, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownFirst, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownFirst, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownFirst, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownFirst, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownFirst, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownFirst, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownFirst, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownFirst, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownFirst, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownFirst, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownFirst, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_clear_flag(dropdownFirst, LV_OBJ_FLAG_SCROLLABLE);
    lv_dropdown_set_symbol(dropdownFirst, &ui_img_shared_21x18);
    lv_obj_set_style_pad_left(dropdownFirst, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownFirst, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *filamentLine = lv_obj_create(boxFilaments);
    lv_obj_set_width(filamentLine, 1);
    lv_obj_set_height(filamentLine, 28);
    lv_obj_set_align(filamentLine, LV_ALIGN_CENTER);
    lv_obj_clear_flag(filamentLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(filamentLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(filamentLine, lv_color_hex(0x606060), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(filamentLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(filamentLine, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(filamentLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(filamentLine, lv_color_hex(0x606060), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(filamentLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(filamentLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    dropdownSecond = lv_dropdown_create(boxFilaments);
    lv_obj_set_width(dropdownSecond, 127);
    lv_obj_set_height(dropdownSecond, 52);
    lv_obj_align(dropdownSecond, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(dropdownSecond, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownSecond, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownSecond, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownSecond, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownSecond, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownSecond, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownSecond, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownSecond, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownSecond, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownSecond, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownSecond, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownSecond, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownSecond, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownSecond, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_clear_flag(dropdownSecond, LV_OBJ_FLAG_SCROLLABLE);
    lv_dropdown_set_symbol(dropdownSecond, &ui_img_shared_21x18);
    lv_obj_set_style_pad_left(dropdownSecond, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownSecond, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTemp = lv_obj_create(panelDryingSettings);
    lv_obj_set_width(panelTemp, 260);
    lv_obj_set_height(panelTemp, 52);
    lv_obj_set_align(panelTemp, LV_ALIGN_TOP_MID);
    lv_obj_set_y(panelTemp, 117);
    lv_obj_clear_flag(panelTemp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTemp, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTemp, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTemp, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTemp, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelTemp, LV_OBJ_FLAG_CLICKABLE);
    labelSetTemp = lv_label_create(panelTemp);
    lv_obj_set_width(labelSetTemp, lv_pct(96));
    lv_obj_set_height(labelSetTemp, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSetTemp, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelSetTemp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelSetTemp, "80 ℃");
    lv_obj_set_style_text_align(labelSetTemp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSetTemp, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSetTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSetTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelHours = lv_obj_create(panelDryingSettings);
    lv_obj_set_width(panelHours, 260);
    lv_obj_set_height(panelHours, 52);
    lv_obj_set_align(panelHours, LV_ALIGN_TOP_MID);
    lv_obj_set_y(panelHours, 181);
    lv_obj_clear_flag(panelHours, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelHours, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelHours, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHours, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelHours, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelHours, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelHours, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelHours, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelHours, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelHours, LV_OBJ_FLAG_CLICKABLE);
    labelSetHours = lv_label_create(panelHours);
    lv_obj_set_width(labelSetHours, lv_pct(96));
    lv_obj_set_height(labelSetHours, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSetHours, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelSetHours, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelSetHours, "12 h");
    lv_obj_set_style_text_align(labelSetHours, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSetHours, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSetHours, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSetHours, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNoPower = lv_obj_create(panelRight);
    lv_obj_set_width(panelNoPower, 300);
    lv_obj_set_height(panelNoPower, 234);
    lv_obj_set_x(panelNoPower, 0);
    lv_obj_set_y(panelNoPower, 0);
    lv_obj_clear_flag(panelNoPower, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNoPower, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNoPower, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNoPower, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNoPower, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNoPower, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_insufficient_power_tips.png");
    imageNoPower = CreateImage(panelNoPower, path, 21, 0, 244, 150, 0);
    lv_obj_set_style_bg_opa(imageNoPower, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelInsufficientPowerPleaseConnect = lv_label_create(panelNoPower);
    lv_obj_set_width(labelInsufficientPowerPleaseConnect, 270);
    lv_obj_set_height(labelInsufficientPowerPleaseConnect, LV_SIZE_CONTENT);
    lv_obj_set_align(labelInsufficientPowerPleaseConnect, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelInsufficientPowerPleaseConnect, 22);
    lv_obj_set_y(labelInsufficientPowerPleaseConnect, 156);
    lv_label_set_long_mode(labelInsufficientPowerPleaseConnect, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelInsufficientPowerPleaseConnect, textInsufficientPowerPleaseConnectThePower[language]);
    lv_obj_set_style_text_align(labelInsufficientPowerPleaseConnect, LV_TEXT_ALIGN_LEFT,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelInsufficientPowerPleaseConnect, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelInsufficientPowerPleaseConnect, lv_color_hex(0xA4ADB3),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelInsufficientPowerPleaseConnect, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelInsufficientPowerPleaseConnect, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelInsufficientPowerPleaseConnect, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_connect_power.png");
    imagePower = CreateImage(panelRight, path, 25, 244, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    labelBox = lv_label_create(panelRight);
    lv_obj_set_width(labelBox, 180);
    lv_obj_set_height(labelBox, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBox, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelBox, 53);
    lv_obj_set_y(labelBox, 245);
    lv_label_set_long_mode(labelBox, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelBox, "CFS 2-1");
    lv_obj_set_style_text_align(labelBox, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBox, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBox, lv_color_hex(0xA4ADB3), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStartDrying = lv_btn_create(panelContent);
    lv_obj_set_width(buttonStartDrying, 146);
    lv_obj_set_height(buttonStartDrying, 60);
    lv_obj_set_x(buttonStartDrying, -14);
    lv_obj_set_y(buttonStartDrying, -14);
    lv_obj_set_align(buttonStartDrying, LV_ALIGN_BOTTOM_RIGHT);
    lv_obj_add_flag(buttonStartDrying, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStartDrying, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStartDrying, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStartDrying, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStartDrying, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStartDrying, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_bg_opa(buttonStartDrying, 77, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_shadow_color(buttonStartDrying, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonStartDrying, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStartDrying, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStartDrying, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStartDrying, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonStartDrying, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonStartDrying, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonStartDrying, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonStartDrying, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonStartDrying, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonStartDrying, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStartDrying = lv_label_create(buttonStartDrying);
    lv_obj_set_width(labelStartDrying, lv_pct(96));
    lv_obj_set_height(labelStartDrying, LV_SIZE_CONTENT);
    lv_obj_set_align(labelStartDrying, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelStartDrying, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelStartDrying, textStartDrying[language]);
    lv_obj_set_style_text_align(labelStartDrying, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStartDrying, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelStartDrying, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_width(buttonBack, 116);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(buttonBack, buttonStartDrying, LV_ALIGN_OUT_LEFT_MID, -14, 0);
    lv_obj_set_style_border_color(buttonBack, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonBack, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBack = lv_label_create(buttonBack);
    lv_obj_set_width(labelBack, lv_pct(100));
    lv_obj_set_height(labelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStartDrying, ui_event_buttonStartDrying, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_ManualDrySetting, ui_event_Screen_ManualDrySetting, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonAboutTheHumidity, ui_event_buttonAboutTheHumidity, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownFirst, ui_event_firstFilament, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownSecond, ui_event_secondFilament, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelTemp, ui_event_temp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelHours, ui_event_hours, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelPutAwayHelp, ui_event_putAwayHelp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelTemperatureHelp, ui_event_temperatureHelp, LV_EVENT_ALL, NULL);
    panelProgress = lv_obj_create(panelBody);
    lv_obj_set_width(panelProgress, 696);
    lv_obj_set_height(panelProgress, 456);
    lv_obj_set_x(panelProgress, -1);
    lv_obj_set_y(panelProgress, 0);
    lv_obj_set_align(panelProgress, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelProgress, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelProgress, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelProgress, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelProgressHead = lv_obj_create(panelProgress);
    lv_obj_set_width(panelProgressHead, 665);
    lv_obj_set_height(panelProgressHead, 65);
    lv_obj_set_x(panelProgressHead, 18);
    lv_obj_set_y(panelProgressHead, 0);
    lv_obj_clear_flag(panelProgressHead, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelProgressHead, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelProgressHead, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelProgressHead, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelProgressHead, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelProgressHead, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelProgressHead, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelProgressHead, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelProgressHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelProgressHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelProgressHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelProgressHead, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDrying2 = lv_label_create(panelProgressHead);
    lv_obj_set_width(labelDrying2, LV_SIZE_CONTENT);
    lv_obj_set_height(labelDrying2, LV_SIZE_CONTENT);
    lv_obj_set_x(labelDrying2, 7);
    lv_obj_set_y(labelDrying2, -15);
    lv_obj_set_align(labelDrying2, LV_ALIGN_BOTTOM_LEFT);
    lv_label_set_text(labelDrying2, textDrying_1[language]);
    lv_obj_set_style_text_color(labelDrying2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDrying2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDrying2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSettings = lv_btn_create(panelProgressHead);
    lv_obj_set_width(buttonSettings, 118);
    lv_obj_set_height(buttonSettings, 46);
    lv_obj_add_flag(buttonSettings, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonSettings, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonSettings, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonSettings, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonSettings, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonSettings, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(buttonSettings, LV_ALIGN_BOTTOM_RIGHT, -2, -10);
    lv_obj_set_style_border_color(buttonSettings, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonSettings, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSettings = lv_label_create(buttonSettings);
    lv_obj_set_width(labelSettings, lv_pct(100));
    lv_obj_set_height(labelSettings, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSettings, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelSettings, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelSettings, textSettings[language]);
    lv_obj_set_style_text_align(labelSettings, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSettings, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelChamberPicture = lv_obj_create(panelProgress);
    lv_obj_set_width(panelChamberPicture, 217);
    lv_obj_set_height(panelChamberPicture, 167);
    lv_obj_set_x(panelChamberPicture, 25);
    lv_obj_set_y(panelChamberPicture, 119);
    lv_obj_clear_flag(panelChamberPicture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelChamberPicture, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelChamberPicture, lv_color_hex(0x5E5E61), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelChamberPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelChamberPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelChamberPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_left_cabin_drying.png");
    imageChamber = lv_img_create(panelChamberPicture);
    lv_img_set_src(imageChamber, path);
    lv_obj_set_width(imageChamber, LV_SIZE_CONTENT);
    lv_obj_set_height(imageChamber, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageChamber, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageChamber, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(imageChamber, LV_ALIGN_CENTER);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_dry_proc_drying.png");
    imageProgressHumidity = lv_img_create(panelProgress);
    lv_img_set_src(imageProgressHumidity, path);
    lv_obj_set_width(imageProgressHumidity, LV_SIZE_CONTENT);
    lv_obj_set_height(imageProgressHumidity, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageProgressHumidity, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageProgressHumidity, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageProgressHumidity, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_x(imageProgressHumidity, 57);
    lv_obj_set_y(imageProgressHumidity, 312);
    labelProgressHumidity = lv_label_create(panelProgress);
    lv_obj_set_width(labelProgressHumidity, 24);
    lv_obj_set_height(labelProgressHumidity, 33);
    lv_obj_set_x(labelProgressHumidity, 81);
    lv_obj_set_y(labelProgressHumidity, 309);
    lv_label_set_long_mode(labelProgressHumidity, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelProgressHumidity, "30");
    lv_obj_set_style_text_align(labelProgressHumidity, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgressHumidity, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelProgressHumidity, lv_color_hex(0xFF8D24), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgressHumidity, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelProgressHumidityUnit = lv_label_create(panelProgress);
    lv_obj_set_width(labelProgressHumidityUnit, 40);
    lv_obj_set_height(labelProgressHumidityUnit, 33);
    lv_obj_set_x(labelProgressHumidityUnit, 81);
    lv_obj_set_y(labelProgressHumidityUnit, 313);
    lv_label_set_long_mode(labelProgressHumidityUnit, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelProgressHumidityUnit, "%");
    lv_obj_set_style_text_align(labelProgressHumidityUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgressHumidityUnit, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelProgressHumidityUnit, lv_color_hex(0xFF8D24), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgressHumidityUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelProgressHumidityUnit, labelProgressHumidity, LV_ALIGN_OUT_RIGHT_BOTTOM, 1, 2);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_dry_proc_temper.png");
    imageProgressTemp = lv_img_create(panelProgress);
    lv_img_set_src(imageProgressTemp, path);
    lv_obj_set_width(imageProgressTemp, LV_SIZE_CONTENT);
    lv_obj_set_height(imageProgressTemp, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageProgressTemp, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageProgressTemp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageProgressTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_x(imageProgressTemp, 146);
    lv_obj_set_y(imageProgressTemp, 310);
    labelProgressTemp = lv_label_create(panelProgress);
    lv_obj_set_width(labelProgressTemp, 24);
    lv_obj_set_height(labelProgressTemp, 33);
    lv_obj_set_x(labelProgressTemp, 170);
    lv_obj_set_y(labelProgressTemp, 309);
    lv_label_set_long_mode(labelProgressTemp, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelProgressTemp, "30");
    lv_obj_set_style_text_align(labelProgressTemp, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgressTemp, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelProgressTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgressTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelProgressTempUnit = lv_label_create(panelProgress);
    lv_obj_set_width(labelProgressTempUnit, 40);
    lv_obj_set_height(labelProgressTempUnit, 33);
    lv_obj_set_x(labelProgressTempUnit, 81);
    lv_obj_set_y(labelProgressTempUnit, 306);
    lv_label_set_long_mode(labelProgressTempUnit, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelProgressTempUnit, "℃");
    lv_obj_set_style_text_align(labelProgressTempUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgressTempUnit, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelProgressTempUnit, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgressTempUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelProgressTempUnit, labelProgressTemp, LV_ALIGN_OUT_RIGHT_BOTTOM, 1, 2);
    labelProgressChamber = lv_label_create(panelProgress);
    lv_obj_set_width(labelProgressChamber, 260);
    lv_obj_set_height(labelProgressChamber, 33);
    lv_obj_set_x(labelProgressChamber, 269);
    lv_obj_set_y(labelProgressChamber, 119);
    lv_label_set_long_mode(labelProgressChamber, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text_fmt(labelProgressChamber, "CFS 2-1 L%s", textChamber[GetLanguage()]);
    lv_obj_set_style_text_align(labelProgressChamber, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgressChamber, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelProgressChamber, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgressChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelProgress = lv_label_create(panelProgress);
    lv_obj_set_width(labelProgress, 80);
    lv_obj_set_height(labelProgress, 33);
    lv_obj_set_align(labelProgress, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(labelProgress, -59);
    lv_obj_set_y(labelProgress, 119);
    lv_label_set_long_mode(labelProgress, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelProgress, "100%");
    lv_obj_set_style_text_align(labelProgress, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgress, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelProgress, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    barProgress = lv_bar_create(panelProgress);
    lv_obj_set_width(barProgress, 368);
    lv_obj_set_height(barProgress, 12);
    lv_obj_align(barProgress, LV_ALIGN_TOP_RIGHT, -59, 162);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 6, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_bar_set_mode(barProgress, LV_BAR_MODE_RANGE);
    lv_bar_set_start_value(barProgress, 0, LV_ANIM_OFF);
    lv_obj_set_style_pad_all(barProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_bar_set_range(barProgress, 0, 100);
    lv_bar_set_value(barProgress, 50, LV_ANIM_OFF);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_dry_proc_remainer_time.png");
    imageTimeLeft = lv_img_create(panelProgress);
    lv_img_set_src(imageTimeLeft, path);
    lv_obj_set_width(imageTimeLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageTimeLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageTimeLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageTimeLeft, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageTimeLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_x(imageTimeLeft, 269);
    lv_obj_set_y(imageTimeLeft, 186);
    labelTimeLeft = lv_label_create(panelProgress);
    lv_obj_set_width(labelTimeLeft, 120);
    lv_obj_set_height(labelTimeLeft, 33);
    lv_obj_set_align(labelTimeLeft, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelTimeLeft, 297);
    lv_obj_set_y(labelTimeLeft, 183);
    lv_label_set_long_mode(labelTimeLeft, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelTimeLeft, "3h44m");
    lv_obj_set_style_text_align(labelTimeLeft, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTimeLeft, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTimeLeft, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTimeLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStop = lv_btn_create(panelProgress);
    lv_obj_set_width(buttonStop, 74);
    lv_obj_set_height(buttonStop, 74);
    lv_obj_set_x(buttonStop, 269);
    lv_obj_set_y(buttonStop, 254);
    lv_obj_add_flag(buttonStop, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStop, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStop, lv_color_hex(0xC8C8C8), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStop, 51, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonStop, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonStop, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonStop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStop = lv_label_create(buttonStop);
    lv_obj_set_width(labelStop, 23);
    lv_obj_set_height(labelStop, 23);
    lv_obj_set_align(labelStop, LV_ALIGN_CENTER);
    lv_label_set_text(labelStop, "");
    lv_obj_set_style_radius(labelStop, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelStop, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelStop, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStartDrying2 = lv_btn_create(panelProgress);
    lv_obj_set_width(buttonStartDrying2, 146);
    lv_obj_set_height(buttonStartDrying2, 60);
    lv_obj_set_x(buttonStartDrying2, -14);
    lv_obj_set_y(buttonStartDrying2, -14);
    lv_obj_set_align(buttonStartDrying2, LV_ALIGN_BOTTOM_RIGHT);
    lv_obj_add_flag(buttonStartDrying2, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStartDrying2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStartDrying2, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStartDrying2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStartDrying2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStartDrying2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_bg_opa(buttonStartDrying2, 77, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_shadow_color(buttonStartDrying2, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonStartDrying2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStartDrying2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStartDrying2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStartDrying2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonStartDrying2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonStartDrying2, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonStartDrying2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonStartDrying2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonStartDrying2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonStartDrying2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_state(buttonStartDrying2, LV_STATE_DISABLED);
    lv_obj_add_flag(buttonStartDrying2, LV_OBJ_FLAG_HIDDEN);
    labelStartDrying2 = lv_label_create(buttonStartDrying2);
    lv_obj_set_width(labelStartDrying2, lv_pct(100));
    lv_obj_set_height(labelStartDrying2, LV_SIZE_CONTENT);
    lv_obj_set_align(labelStartDrying2, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelStartDrying2, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelStartDrying2, textStartDrying[language]);
    lv_obj_set_style_text_align(labelStartDrying2, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStartDrying2, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonProgressBack = lv_btn_create(panelProgress);
    lv_obj_set_width(buttonProgressBack, 116);
    lv_obj_set_height(buttonProgressBack, 60);
    lv_obj_add_flag(buttonProgressBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonProgressBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonProgressBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonProgressBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonProgressBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonProgressBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonProgressBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonProgressBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonProgressBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonProgressBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonProgressBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonProgressBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonProgressBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonProgressBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonProgressBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonProgressBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_x(buttonProgressBack, -14);
    lv_obj_set_y(buttonProgressBack, -14);
    lv_obj_set_align(buttonProgressBack, LV_ALIGN_BOTTOM_RIGHT);
    lv_obj_set_style_border_color(buttonProgressBack, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonProgressBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonProgressBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelProgressBack = lv_label_create(buttonProgressBack);
    lv_obj_set_width(labelProgressBack, lv_pct(100));
    lv_obj_set_height(labelProgressBack, LV_SIZE_CONTENT);
    lv_obj_set_align(labelProgressBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelProgressBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelProgressBack, textBack[language]);
    lv_obj_set_style_text_align(labelProgressBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgressBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonProgressBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStartDrying2, ui_event_buttonStartDrying2, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStop, ui_event_buttonStop, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_ALL, NULL);
    ShowPowerHint(!hasPower & 1);
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_AXIS_MOVE);
}

static void ui_event_buttonAboutTheHumidity(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CfsBox *box = GetCfsBox(ColorBoxGetBoxAsInt());
        if (box != NULL) {
            ChangePage(PAGE_AXIS_MOVE);
            unsigned char humidity = box->humidity;
            if (box->isPro == 1) {
                if (isLeft)
                    humidity = box->humidityA;
                else
                    humidity = box->humidityB;
            }
            ShowHumidityDialog(humidity, 1);
        }
    }
}

static void ui_event_buttonStartDrying(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        int language __attribute__((unused)) = GetLanguage();
        CfsBox *box = GetCfsBox(shownBox - 1);
        if (box == NULL) {
            ShowMsgbox("无效的CFS", NULL, 1000, lv_scr_act());
            return;
        }
        if (box->isPro != 1) {
            ShowMsgbox("不是CFS 2", NULL, 1000, lv_scr_act());
            return;
        }
        bool isFirstEmpty = false;
        bool isSecondEmpty = false;
        if (isLeft) {
            if (box->slots[0].state == 0)
                isFirstEmpty = true;
            if (box->slots[1].state == 0)
                isSecondEmpty = true;
        } else {
            if (box->slots[2].state == 0)
                isFirstEmpty = true;
            if (box->slots[3].state == 0)
                isSecondEmpty = true;
        }
        if (!isFirstEmpty || !isSecondEmpty) {
            char text[256] = {0};
            snprintf(text, sizeof(text), textPleaseRemoveFilamentFromCFS2[GetLanguage()], isLeft ? "L" : "R");
            ShowMsgbox(text, NULL, 1000, lv_scr_act());
            return;
        }
        if (box->ac == 0) {
            ShowMsgbox(textCFS2ExternalPowerDisconnectedPlease[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        unsigned char result;
        result = CheckTemp();
        if ((result & 3) != 3) {
            if ((result & 3) == 1) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:1685", "temp range is invalid");
                ShowMsgbox(textFilamentTemperatureNotInTheValid[GetLanguage()], NULL, 1000, lv_scr_act());
            } else if ((result & 3) == 2) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:1690", "temp range is invalid");
                ShowMsgbox(textFilamentTemperatureNotInTheValid[GetLanguage()], NULL, 1000, lv_scr_act());
            } else {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:1695", "temp range is invalid");
                ShowMsgbox(textFilamentTemperatureRangesDoNotOverlap[GetLanguage()], NULL, 1000, lv_scr_act());
            }
            return;
        }
        CmdStartDry(shownBox, isLeft ? 1 : 2, setTemp, setHours * 60);
        timeLeft = 0;
        progress = 0;
        ShowClimate();
        ShowTimeLeft();
        ShowChamberPicture();
    }
}

static void ui_event_Screen_ManualDrySetting(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:1732", "load ManualDrySetting page.");
        if (dryLimits == NULL || limitCount == 0) {
            char options[1024] = {0};
            if (ReadLimits(options, sizeof(options))) {
                if (dropdownFirst != NULL) {
                    lv_dropdown_clear_options(dropdownFirst);
                    lv_dropdown_set_options(dropdownFirst, options);
                }
                if (dropdownSecond != NULL) {
                    lv_dropdown_clear_options(dropdownSecond);
                    lv_dropdown_set_options(dropdownSecond, options);
                }
            }
            SelectFirstLimits();
        }
        ShowClimate();
        ShowTimeLeft();
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        CfsBox *box = GetCfsBox(shownBox - 1);
        if (box == NULL)
            return;
        bool drying = IsDrying(box->modeA, box->progressA);
        drying = drying || IsDrying(box->modeB, box->progressB);
        if (!drying)
            shownBox = 0;
    }
}

static void ui_event_buttonStartDrying2(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        int language = GetLanguage();
        if (!IsPrintOver()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[language], NULL, 1000, lv_scr_act());
            return;
        }
        CfsBox *box = GetCfsBox(shownBox - 1);
        if (box == NULL) {
            ShowMsgbox("无效的CFS", NULL, 1000, lv_scr_act());
            return;
        }
        if (box->isPro != 1) {
            ShowMsgbox("不是CFS 2", NULL, 1000, lv_scr_act());
            return;
        }
        bool isFirstEmpty = false;
        bool isSecondEmpty = false;
        if (isLeft) {
            if (box->slots[0].state == 0)
                isFirstEmpty = true;
            if (box->slots[1].state == 0)
                isSecondEmpty = true;
        } else {
            if (box->slots[2].state == 0)
                isFirstEmpty = true;
            if (box->slots[3].state == 0)
                isSecondEmpty = true;
        }
        if (!isFirstEmpty || !isSecondEmpty) {
            char text[256] = {0};
            snprintf(text, sizeof(text), textPleaseRemoveFilamentFromCFS2[GetLanguage()], isLeft ? "L" : "R");
            ShowMsgbox(text, NULL, 1000, lv_scr_act());
            return;
        }
        if (box->ac == 0) {
            ShowMsgbox(textCFS2ExternalPowerDisconnectedPlease[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
    }
}

static void StopDrying(void)
{
    PlayTouchTone(1);
    CmdStopDry(shownBox, isLeft != 0 ? 1 : 2);
    CloseSelftestMsgbox();
}

static void CancelStop(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void ui_event_buttonStop(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        unsigned char language = GetLanguage();
        const char *buttons[2] __attribute__((unused)) = {0};
        buttons[0] = textCancel_1[language];
        buttons[1] = textStop[language];
        MsgboxAction actions[2] = {CancelStop, StopDrying};
        ShowSelftestMsgbox(textTips[language], textAreYouSureToStopDrying[language], textCancel_1[language],
                           textStop[language], actions);
    }
}

static void ui_event_buttonSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
        ShowRunningSettings();
}

static void ui_event_buttonChange(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    lv_obj_t *dialog = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        int language __attribute__((unused)) = GetLanguage();
        CfsBox *box = GetCfsBox(shownBox - 1);
        if (box == NULL) {
            ShowMsgbox("无效的CFS", NULL, 1000, lv_scr_act());
            return;
        }
        if (box->isPro != 1) {
            ShowMsgbox("不是CFS 2", NULL, 1000, lv_scr_act());
            return;
        }
        bool isFirstEmpty = false;
        bool isSecondEmpty = false;
        if (isLeft) {
            if (box->slots[0].state == 0)
                isFirstEmpty = true;
            if (box->slots[1].state == 0)
                isSecondEmpty = true;
        } else {
            if (box->slots[2].state == 0)
                isFirstEmpty = true;
            if (box->slots[3].state == 0)
                isSecondEmpty = true;
        }
        if (!isFirstEmpty || !isSecondEmpty) {
            char text[256] = {0};
            snprintf(text, sizeof(text), textPleaseRemoveFilamentFromCFS2[GetLanguage()], isLeft ? "L" : "R");
            ShowMsgbox(text, NULL, 1000, lv_scr_act());
            return;
        }
        if (box->ac == 0) {
            ShowMsgbox(textCFS2ExternalPowerDisconnectedPlease[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        unsigned char result;
        result = CheckTemp();
        if ((result & 3) != 3) {
            if ((result & 3) == 1) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:1954", "temp range is invalid");
                ShowMsgbox(textFilamentTemperatureNotInTheValid[GetLanguage()], NULL, 1000, lv_scr_act());
            } else if ((result & 3) == 2) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:1959", "temp range is invalid");
                ShowMsgbox(textFilamentTemperatureNotInTheValid[GetLanguage()], NULL, 1000, lv_scr_act());
            } else {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:1964", "temp range is invalid");
                ShowMsgbox(textFilamentTemperatureRangesDoNotOverlap[GetLanguage()], NULL, 1000, lv_scr_act());
            }
            return;
        }
        CmdChangeDry(shownBox, isLeft ? 1 : 2, setTemp, timeLeft);
        BlockSideBarByDialog(0);
        ShowSideBar();
        buttonChange = NULL;
        labelRunningTemp = NULL;
        dropdownRunningFirst = NULL;
        dropdownRunningSecond = NULL;
        lv_obj_del(dialog);
        styledRunningFirst = 0;
        styledRunningSecond = 0;
    }
}

static void ui_event_closeSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    lv_obj_t *dialog = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        BlockSideBarByDialog(0);
        ShowSideBar();
        buttonChange = NULL;
        labelRunningTemp = NULL;
        dropdownRunningFirst = NULL;
        dropdownRunningSecond = NULL;
        lv_obj_del(dialog);
        styledRunningFirst = 0;
        styledRunningSecond = 0;
    }
}

static void ui_event_closeDialog(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    void *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        BlockSideBarByDialog(0);
        ShowSideBar();
        lv_obj_del(userData);
    }
}

static void ui_event_runningTemp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (!IsTempRangeValid()) {
            ShowMsgbox(textFilamentTemperatureRangesDoNotOverlap[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s #%x %d~%d# ℃", textInputRange_1[GetLanguage()], 0x17CC5F, lowestTemp,
                 highestTemp);
        ShowNumberKeys(text, highestTemp, lowestTemp, SetRunningTemp, PrintHomeTouchTone, 320, 0, 0);
    }
}

static void ui_event_runningFirst(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        int selected = lv_dropdown_get_selected(dropdownRunningFirst);
        if (selected >= 0 && selected < limitCount && dryLimits != NULL) {
            firstLimits = dryLimits[selected];
            CombineLimits(&firstLimits, &secondLimits);
            ShowRunningTemp();
            UpdateStartButton(buttonChange);
        }
    } else if (code == LV_EVENT_READY) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2069", "----------------------ready");
        isFromSecond = 0;
        if (styledRunningFirst != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        (styledRunningFirst)++;
        if (runningFirstSelectedStyle.prop_cnt > 1) {
            lv_style_reset(&runningFirstSelectedStyle);
        } else {
            lv_style_init(&runningFirstSelectedStyle);
        }
        lv_style_set_radius(&runningFirstSelectedStyle, 0);
        lv_style_set_bg_color(&runningFirstSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_bg_grad_dir(&runningFirstSelectedStyle, LV_GRAD_DIR_NONE);
        lv_style_set_bg_opa(&runningFirstSelectedStyle, 255);
        lv_style_set_border_color(&runningFirstSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_border_width(&runningFirstSelectedStyle, 0);
        lv_style_set_text_color(&runningFirstSelectedStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&runningFirstSelectedStyle, lv_font25.font);
        lv_obj_add_style(list, &runningFirstSelectedStyle, LV_PART_SELECTED | LV_STATE_FOCUSED);
        lv_obj_add_style(list, &runningFirstSelectedStyle, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_add_style(list, &runningFirstSelectedStyle, LV_PART_SELECTED | LV_STATE_CHECKED);
        if (runningFirstListStyle.prop_cnt > 1) {
            lv_style_reset(&runningFirstListStyle);
        } else {
            lv_style_init(&runningFirstListStyle);
        }
        lv_style_set_radius(&runningFirstListStyle, 0);
        lv_style_set_bg_color(&runningFirstListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&runningFirstListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&runningFirstListStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&runningFirstListStyle, 255);
        lv_style_set_border_color(&runningFirstListStyle, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&runningFirstListStyle, 0);
        lv_style_set_text_color(&runningFirstListStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&runningFirstListStyle, lv_font25.font);
        lv_style_set_max_height(&runningFirstListStyle, 150);
        lv_obj_add_style(list, &runningFirstListStyle, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (runningFirstScrollbarStyle.prop_cnt > 1) {
            lv_style_reset(&runningFirstScrollbarStyle);
        } else {
            lv_style_init(&runningFirstScrollbarStyle);
        }
        lv_style_set_radius(&runningFirstScrollbarStyle, 3);
        lv_style_set_bg_grad_color(&runningFirstScrollbarStyle, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&runningFirstScrollbarStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&runningFirstScrollbarStyle, 0);
        lv_obj_add_style(list, &runningFirstScrollbarStyle, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

static void ui_event_runningSecond(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        int selected = lv_dropdown_get_selected(dropdownRunningSecond);
        if (selected >= 0 && selected < limitCount && dryLimits != NULL) {
            secondLimits = dryLimits[selected];
            CombineLimits(&firstLimits, &secondLimits);
            ShowRunningTemp();
            UpdateStartButton(buttonChange);
        }
    } else if (code == LV_EVENT_READY) {
        isFromSecond = 1;
        if (styledRunningSecond != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        styledRunningSecond++;
        if (runningSecondSelectedStyle.prop_cnt > 1) {
            lv_style_reset(&runningSecondSelectedStyle);
        } else {
            lv_style_init(&runningSecondSelectedStyle);
        }
        lv_style_set_radius(&runningSecondSelectedStyle, 0);
        lv_style_set_bg_color(&runningSecondSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_bg_grad_dir(&runningSecondSelectedStyle, LV_GRAD_DIR_NONE);
        lv_style_set_bg_opa(&runningSecondSelectedStyle, 255);
        lv_style_set_border_color(&runningSecondSelectedStyle, lv_color_hex(0x17CC5F));
        lv_style_set_border_width(&runningSecondSelectedStyle, 0);
        lv_style_set_text_color(&runningSecondSelectedStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&runningSecondSelectedStyle, lv_font25.font);
        lv_obj_add_style(list, &runningSecondSelectedStyle, LV_PART_SELECTED | LV_STATE_FOCUSED);
        lv_obj_add_style(list, &runningSecondSelectedStyle, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_add_style(list, &runningSecondSelectedStyle, LV_PART_SELECTED | LV_STATE_CHECKED);
        if (runningSecondListStyle.prop_cnt > 1) {
            lv_style_reset(&runningSecondListStyle);
        } else {
            lv_style_init(&runningSecondListStyle);
        }
        lv_style_set_radius(&runningSecondListStyle, 0);
        lv_style_set_bg_color(&runningSecondListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&runningSecondListStyle, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&runningSecondListStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&runningSecondListStyle, 255);
        lv_style_set_border_color(&runningSecondListStyle, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&runningSecondListStyle, 0);
        lv_style_set_text_color(&runningSecondListStyle, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&runningSecondListStyle, lv_font25.font);
        lv_style_set_max_height(&runningSecondListStyle, 150);
        lv_obj_add_style(list, &runningSecondListStyle, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (runningSecondScrollbarStyle.prop_cnt > 1) {
            lv_style_reset(&runningSecondScrollbarStyle);
        } else {
            lv_style_init(&runningSecondScrollbarStyle);
        }
        lv_style_set_radius(&runningSecondScrollbarStyle, 3);
        lv_style_set_bg_grad_color(&runningSecondScrollbarStyle, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&runningSecondScrollbarStyle, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&runningSecondScrollbarStyle, 0);
        lv_obj_add_style(list, &runningSecondScrollbarStyle, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

void ManualDrySettingShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textDrying_2[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    if (labelAboutTheHumidity != NULL)
        lv_label_set_text(labelAboutTheHumidity, textAboutTheHumidity[language]);
    if (labelCurrent != NULL)
        lv_label_set_text(labelCurrent, textCurrent[language]);
    if (labelPleaseExtractTheFilament != NULL) {
        if (language == 0) {
            lv_obj_set_width(labelPleaseExtractTheFilament, 264);
        } else {
            lv_obj_set_width(labelPleaseExtractTheFilament, 330);
        }
        lv_label_set_text(labelPleaseExtractTheFilament, textPleaseExtractTheFilamentIntoThe[language]);
        if (panelPutAwayHelp != NULL)
            lv_obj_align_to(panelPutAwayHelp, labelPleaseExtractTheFilament, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelPleaseSetTheRight != NULL) {
        if (language == 0) {
            if (labelPleaseExtractTheFilament != NULL)
                lv_obj_align_to(labelPleaseSetTheRight, labelPleaseExtractTheFilament, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
            lv_obj_set_width(labelPleaseSetTheRight, 264);
        } else {
            if (labelPleaseExtractTheFilament != NULL)
                lv_obj_align_to(labelPleaseSetTheRight, labelPleaseExtractTheFilament, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
            lv_obj_set_width(labelPleaseSetTheRight, 330);
        }
        lv_label_set_text(labelPleaseSetTheRight, textPleaseSetTheRightTemperatureFor[language]);
        if (panelSecondDot != NULL)
            lv_obj_align_to(panelSecondDot, labelPleaseSetTheRight, LV_ALIGN_OUT_LEFT_TOP, -6, 10);
        if (panelTemperatureHelp != NULL)
            lv_obj_align_to(panelTemperatureHelp, labelPleaseSetTheRight, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelInChamberFilamentStatus != NULL)
        lv_label_set_text(labelInChamberFilamentStatus, textInChamberFilamentStatus[language]);
    if (labelFilamentDryingSettings != NULL)
        lv_label_set_text(labelFilamentDryingSettings, textFilamentDryingSettings[language]);
    if (labelInsufficientPowerPleaseConnect != NULL) {
        lv_label_set_text(labelInsufficientPowerPleaseConnect, textInsufficientPowerPleaseConnectThePower[language]);
        if (language == 2) {
            lv_obj_set_style_text_font(labelInsufficientPowerPleaseConnect, lv_font20.font,
                                       LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_font(labelInsufficientPowerPleaseConnect, lv_font22.font,
                                       LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        if (language > 1 && language <= 7) {
            lv_obj_set_style_text_line_space(labelInsufficientPowerPleaseConnect, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_line_space(labelInsufficientPowerPleaseConnect, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    if (labelStartDrying != NULL)
        lv_label_set_text(labelStartDrying, textStartDrying[language]);
    if (labelDrying2 != NULL)
        lv_label_set_text(labelDrying2, textDrying_1[language]);
    if (labelSettings != NULL) {
        lv_label_set_text(labelSettings, textDryingSettings[language]);
        FitLabel(labelSettings, lv_font24.font, 0, 0, 300, 0);
        lv_obj_update_layout(buttonSettings);
        FitButton(buttonSettings, labelSettings, 10, 0, 118, 46);
    }
    if (labelStartDrying2 != NULL)
        lv_label_set_text(labelStartDrying2, textStartDrying[language]);
    if (labelProgressBack != NULL)
        lv_label_set_text(labelProgressBack, textBack[language]);
}

static bool IsShown(void)
{
    if (ui_Screen_ManualDrySetting != NULL && lv_scr_act() == ui_Screen_ManualDrySetting)
        return true;
    return false;
}

static void ShowFilament(bool isFirst, bool isThere, const char *type)
{
    lv_obj_t *label = labelFirstFilament;
    lv_obj_t *image = imageFirstFilament;
    if (!isFirst) {
        label = labelSecondFilament;
        image = imageSecondFilament;
    }
    if (label != NULL)
        lv_label_set_text_fmt(label, "%s", type != NULL ? type : "?");
    if (image != NULL) {
        char path[256] = {0};
        if (isThere)
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_cabin_mater_warning.png");
        else
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_cabin_mater_normal.png");
        lv_img_set_src(image, path);
    }
}

bool ManualDrySettingOpen(unsigned char box, unsigned char left)
{
    if (shownBox != 0 && shownBox <= 4 && box != shownBox) {
        ShowMsgbox(textDryingInProgressStopOtherDrying[GetLanguage()], NULL, 1000, lv_scr_act());
        return false;
    }
    CfsBox *cfs = GetCfsBox(box - 1);
    if (cfs == NULL)
        return false;
    bool isSame = false;
    if (box == shownBox && left == isLeft)
        isSame = true;
    shownBox = box;
    isLeft = left;
    if (labelChamberName != NULL) {
        if (GetLanguage() == 8)
            lv_obj_set_style_text_line_space(labelChamberName, -7, LV_PART_MAIN | LV_STATE_DEFAULT);
        else
            lv_obj_set_style_text_line_space(labelChamberName, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(labelChamberName, "CFS 2-%d %s%s", box, left ? "L" : "R", textChamber[GetLanguage()]);
    }
    if (labelBox != NULL)
        lv_label_set_text_fmt(labelBox, "CFS 2-%d", box);
    if (labelProgressChamber != NULL)
        lv_label_set_text_fmt(labelProgressChamber, "CFS 2-%d %s%s", box, left ? "L" : "R", textChamber[GetLanguage()]);
    int temp = 0;
    int humidity = 0;
    unsigned char percent = 0;
    unsigned int minutes = 0;
    const char *firstType = NULL;
    const char *secondType = NULL;
    bool isFirstThere = true;
    bool isSecondThere = true;
    bool drying = false;
    if (left) {
        temp = cfs->temperatureA;
        humidity = cfs->humidityA;
        firstType = cfs->slots[0].type;
        secondType = cfs->slots[1].type;
        if (cfs->slots[0].state == 0)
            isFirstThere = false;
        if (cfs->slots[1].state == 0)
            isSecondThere = false;
        drying = IsDrying(cfs->modeA, cfs->progressA);
        percent = cfs->progressA;
        minutes = cfs->leftTimeA;
        if (drying)
            ShowDryingPicture(1, 1, 0, cfs->fanA, cfs->fanA);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2452",
                 "-----left procc value : %d, remainder time : %d, showPro : %d", percent, minutes, drying);
    } else {
        temp = cfs->temperatureB;
        humidity = cfs->humidityB;
        firstType = cfs->slots[2].type;
        secondType = cfs->slots[3].type;
        if (cfs->slots[2].state == 0)
            isFirstThere = false;
        if (cfs->slots[3].state == 0)
            isSecondThere = false;
        drying = IsDrying(cfs->modeB, cfs->progressB);
        percent = cfs->progressB;
        minutes = cfs->leftTimeB;
        if (drying)
            ShowDryingPicture(1, 0, 1, cfs->fanA, cfs->fanA);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2473",
                 "-----right procc value : %d, remainder time : %d, showPro : %d", percent, minutes, drying);
    }
    lv_color_t color;
    color = HumidityColor(humidity);
    char humidityPath[256] = {0};
    GetHumidityPicture(humidity, humidityPath, sizeof(humidityPath));
    if (imageHumidity != NULL)
        lv_img_set_src(imageHumidity, humidityPath);
    if (labelHumidityUnit != NULL)
        lv_obj_set_style_text_color(labelHumidityUnit, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (labelHumidity != NULL) {
        lv_obj_set_style_text_color(labelHumidity, color, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text_fmt(labelHumidity, "%d", humidity);
    }
    if (labelTemp != NULL)
        lv_label_set_text_fmt(labelTemp, "%d", temp);
    ShowFilament(true, isFirstThere, isFirstThere ? (strlen(firstType) ? firstType : "?") : "/");
    ShowFilament(false, isSecondThere, isSecondThere ? (strlen(secondType) ? secondType : "?") : "/");
    if (imagePower != NULL) {
        char path[256] = {0};
        if (cfs->ac)
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_connect_power.png");
        else
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_disconnect_power.png");
        lv_img_set_src(imagePower, path);
    }
    bool canStart = false;
    if (!isFirstThere && !isSecondThere && cfs->ac)
        canStart = true;
    EnableStart(canStart);
    if (hasPower != cfs->ac) {
        hasPower = cfs->ac;
        ShowPowerHint(!cfs->ac);
    }
    isDrying = drying;
    ShowProgress(drying);
    if (drying) {
        timeLeft = minutes;
        progress = percent;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2539", "-----procc value : %d, remainder time : %d",
                 progress, timeLeft);
        ShowTimeLeft();
    }
    if (!isSame || !drying)
        SelectFirstLimits();
    return true;
}

static void ShowState(bool drying, unsigned int minutes, unsigned char percent)
{
    if (drying != isDrying) {
        isDrying = drying;
        ShowProgress(isDrying);
    }
    timeLeft = minutes;
    progress = percent;
    if (progress > 100)
        progress = 100;
    if (!IsShown())
        return;
    ShowTimeLeft();
}

static void ShowProgress(bool drying)
{
    if (panelProgress != NULL) {
        if (drying) {
            if (lv_obj_has_flag(panelProgress, LV_OBJ_FLAG_HIDDEN))
                lv_obj_clear_flag(panelProgress, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (!lv_obj_has_flag(panelProgress, LV_OBJ_FLAG_HIDDEN))
                lv_obj_add_flag(panelProgress, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (panelContent != NULL) {
        if (!drying) {
            if (lv_obj_has_flag(panelContent, LV_OBJ_FLAG_HIDDEN))
                lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (lv_obj_has_flag(panelContent, LV_OBJ_FLAG_HIDDEN))
                lv_obj_add_flag(panelContent, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static lv_color_t HumidityColor(unsigned char humidity)
{
    lv_color_t color;
    color = lv_color_hex(0x17CC5F);
    if (humidity < 40)
        color = lv_color_hex(0x17CC5F);
    else if (humidity >= 40 && humidity < 60)
        color = lv_color_hex(0xFF8D24);
    else
        color = lv_color_hex(0xFF5A51);
    return color;
}

static bool GetHumidityPicture(unsigned char humidity, char *path, unsigned short size)
{
    if (path == NULL || size < 2)
        return false;
    if (humidity < 40)
        snprintf(path, size, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_normal.png");
    else if (humidity >= 40 && humidity < 60)
        snprintf(path, size, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_little_height.png");
    else
        snprintf(path, size, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_height.png");
    return true;
}

static void EnableStart(bool canStart)
{
    if (buttonStartDrying != NULL) {
        if (canStart) {
            if (lv_obj_has_state(buttonStartDrying, LV_STATE_DISABLED))
                lv_obj_clear_state(buttonStartDrying, LV_STATE_DISABLED);
        } else {
            if (!lv_obj_has_state(buttonStartDrying, LV_STATE_DISABLED))
                lv_obj_add_state(buttonStartDrying, LV_STATE_DISABLED);
        }
    }
}

static void ShowPowerHint(bool isMissing)
{
    if (panelNoPower != NULL) {
        if (isMissing)
            lv_obj_clear_flag(panelNoPower, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(panelNoPower, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelDryingSettings != NULL) {
        if (!isMissing)
            lv_obj_clear_flag(panelDryingSettings, LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(panelDryingSettings, LV_OBJ_FLAG_HIDDEN);
    }
    if (imagePower != NULL) {
        char path[256] = {0};
        if (!isMissing)
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_connect_power.png");
        else
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_disconnect_power.png");
        lv_img_set_src(imagePower, path);
    }
}

static bool ReadLimits(char *options, int size)
{
    if (options == NULL || size <= 0)
        return false;
    if (dryLimits != NULL && limitCount != 0) {
        int used = 0;
        for (int i = 0; i < limitCount; i++) {
            used = strlen(options);
            if (used + strlen(dryLimits[i].type) >= (size_t)size)
                break;
            if (used)
                snprintf(options + used, size - 1 - used, "\n%s", dryLimits[i].type);
            else
                snprintf(options + used, size - 1 - used, "%s", dryLimits[i].type);
        }
        return true;
    }
    int unused1 __attribute__((unused)) = 0;
    int unused2 __attribute__((unused)) = 0;
    int used = 0;
    MakeMaterialDryInfo();
    bool result = false;
    json_object *root = json_object_from_file(FileManagerGetMaterialDryInfoPath());
    int count = 0;
    DryLimits *limits = NULL;
    if (root != NULL) {
        if (json_object_is_type(root, json_type_object)) {
            int types = json_object_object_length(root);
            limits = malloc(types * sizeof(DryLimits));
            if (limits == NULL)
                return result;
            json_object_object_foreach(root, type, info)
            {
                used = strlen(options);
                if (used + strlen(type) >= (size_t)size)
                    break;
                json_object *temp = json_object_object_get(info, "dryingTemp");
                json_object *minTemp = json_object_object_get(info, "dryingMinTemp");
                json_object *maxTemp = json_object_object_get(info, "dryingMaxTemp");
                json_object *time = json_object_object_get(info, "dryingTime");
                json_object *minTime = json_object_object_get(info, "dryingMinTime");
                json_object *maxTime = json_object_object_get(info, "dryingMaxTime");
                strncpy(limits[count].type, type, sizeof(limits[count].type) - 1);
                if (temp != NULL)
                    limits[count].temp = json_object_get_int(temp);
                if (limits[count].temp == 0)
                    limits[count].temp = 50;
                else if (limits[count].temp >= 85)
                    limits[count].temp = 85;
                if (minTemp != NULL)
                    limits[count].minTemp = json_object_get_int(minTemp);
                if (limits[count].minTemp == 0)
                    limits[count].minTemp = 45;
                else if (limits[count].minTemp >= 85)
                    limits[count].minTemp = 85;
                if (maxTemp != NULL)
                    limits[count].maxTemp = json_object_get_int(maxTemp);
                if (limits[count].maxTemp == 0)
                    limits[count].maxTemp = 85;
                else if (limits[count].maxTemp >= 85)
                    limits[count].maxTemp = 85;
                if (time != NULL)
                    limits[count].time = json_object_get_int(time);
                if (limits[count].time == 0)
                    limits[count].time = 12;
                if (minTime != NULL)
                    limits[count].minTime = json_object_get_int(minTime);
                if (limits[count].minTime == 0)
                    limits[count].minTime = 1;
                if (maxTime != NULL)
                    limits[count].maxTime = json_object_get_int(maxTime);
                if (limits[count].maxTime == 0)
                    limits[count].maxTime = 24;
                count++;
                if (used)
                    snprintf(options + used, size - 1 - used, "\n%s", type);
                else
                    snprintf(options + used, size - 1 - used, "%s", type);
            }
        }
        json_object_put(root);
    }
    if (limits != NULL && count != 0) {
        result = true;
        if (dryLimits != NULL) {
            free(dryLimits);
            dryLimits = NULL;
        }
        dryLimits = limits;
        limitCount = count;
    } else if (limits != NULL) {
        free(limits);
    }
    return result;
}

static void ShowTempAndTime(void)
{
    if (labelSetTemp != NULL)
        lv_label_set_text_fmt(labelSetTemp, "%d ℃", setTemp);
    if (labelSetHours != NULL)
        lv_label_set_text_fmt(labelSetHours, "%d h", setHours);
}

static unsigned char CheckTemp(void)
{
    if (!IsTempRangeValid()) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2835", "temper range is invalid");
        return 0;
    }
    unsigned char result = 0;
    if (setTemp >= lowestTemp && setTemp <= highestTemp)
        result |= 3;
    return result;
}

static bool CanDry(void)
{
    bool result = false;
    CfsBox *box = GetCfsBox(shownBox - 1);
    if (box == NULL)
        return result;
    const char *firstType __attribute__((unused)) = NULL;
    const char *secondType __attribute__((unused)) = NULL;
    bool isFirstThere = true;
    bool isSecondThere = true;
    if (isLeft) {
        firstType = box->slots[0].type;
        secondType = box->slots[1].type;
        if (box->slots[0].state == 0)
            isFirstThere = false;
        if (box->slots[1].state == 0)
            isSecondThere = false;
    } else {
        firstType = box->slots[2].type;
        secondType = box->slots[3].type;
        if (box->slots[2].state == 0)
            isFirstThere = false;
        if (box->slots[3].state == 0)
            isSecondThere = false;
    }
    if (!isFirstThere && !isSecondThere && box->ac)
        result = true;
    return result;
}

static void UpdateStartButton(lv_obj_t *button)
{
    if (button == NULL)
        return;
    if (CanDry()) {
        unsigned char result;
        result = CheckTemp();
        if ((result & 3) == 3) {
            if (button != NULL && lv_obj_has_state(button, LV_STATE_DISABLED))
                lv_obj_clear_state(button, LV_STATE_DISABLED);
        } else {
            if (button != NULL && !lv_obj_has_state(button, LV_STATE_DISABLED))
                lv_obj_add_state(button, LV_STATE_DISABLED);
            if ((result & 3) == 1)
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2926", "temp range is invalid");
            else if ((result & 3) == 2)
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2930", "temp range is invalid");
            else
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:2934", "temp range is invalid");
        }
    } else {
        if (button != NULL && !lv_obj_has_state(button, LV_STATE_DISABLED))
            lv_obj_add_state(button, LV_STATE_DISABLED);
    }
}

static void ShowClimate(void)
{
    if (!IsShown())
        return;
    CfsBox *box = GetCfsBox(shownBox - 1);
    if (box == NULL)
        return;
    unsigned char temp = 0;
    unsigned char humidity = 0;
    if (isLeft) {
        temp = box->temperatureA;
        humidity = box->humidityA;
    } else {
        temp = box->temperatureB;
        humidity = box->humidityB;
    }
    if (labelProgressHumidity != NULL)
        lv_label_set_text_fmt(labelProgressHumidity, "%d", humidity);
    if (labelProgressTemp != NULL)
        lv_label_set_text_fmt(labelProgressTemp, "%d", temp);
}

static void ShowTimeLeft(void)
{
    if (labelTimeLeft != NULL)
        lv_label_set_text_fmt(labelTimeLeft, "%dh%02dm", timeLeft / 60, timeLeft % 60);
    if (labelProgress != NULL)
        lv_label_set_text_fmt(labelProgress, "%d%%", progress);
    if (barProgress != NULL)
        lv_bar_set_value(barProgress, progress, LV_ANIM_OFF);
}

void ManualDrySettingRefresh(void)
{
    ShowClimate();
    CfsBox *box = GetCfsBox(shownBox - 1);
    if (box == NULL)
        return;
    if (box->isPro != 1)
        return;
    unsigned short minutes = 0;
    unsigned short percent = 0;
    bool drying = false;
    bool leftDrying = false;
    bool rightDrying = false;
    const char *firstType = NULL;
    const char *secondType = NULL;
    bool isFirstThere = true;
    bool isSecondThere = true;
    if (isLeft) {
        minutes = box->leftTimeA;
        percent = box->progressA;
        drying = IsDrying(box->modeA, box->progressA);
        leftDrying = drying;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:3017",
                 "left===dry mode:%d, proccess : %d, drying : %d", box->modeA, box->progressA, leftDrying);
        rightDrying = IsDrying(box->modeB, box->progressB);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:3023",
                 "right===dry mode:%d, proccess : %d, drying : %d", box->modeB, box->progressB, rightDrying);
        firstType = box->slots[0].type;
        secondType = box->slots[1].type;
        if (box->slots[0].state == 0)
            isFirstThere = false;
        if (box->slots[1].state == 0)
            isSecondThere = false;
    } else {
        minutes = box->leftTimeB;
        percent = box->progressB;
        drying = IsDrying(box->modeB, box->progressB);
        rightDrying = drying;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:3041",
                 "2right===dry mode:%d, proccess : %d, drying : %d", box->modeB, box->progressB, rightDrying);
        leftDrying = IsDrying(box->modeA, box->progressA);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ManualDrySetting.c:3046",
                 "2left===dry mode:%d, proccess : %d, drying : %d", box->modeA, box->progressA, leftDrying);
        firstType = box->slots[2].type;
        secondType = box->slots[3].type;
        if (box->slots[2].state == 0)
            isFirstThere = false;
        if (box->slots[3].state == 0)
            isSecondThere = false;
    }
    ShowState(drying, minutes, percent);
    ShowDryingPicture(drying, leftDrying, rightDrying, box->fanA, box->fanB);
    CheckDryingEnd(leftDrying, rightDrying, box->reasonA, box->reasonB);
    if (hasPower != box->ac) {
        hasPower = box->ac;
        ShowPowerHint(!box->ac);
    }
    ShowFilament(true, isFirstThere, isFirstThere ? (strlen(firstType) ? firstType : "?") : "/");
    ShowFilament(false, isSecondThere, isSecondThere ? (strlen(secondType) ? secondType : "?") : "/");
    UpdateStartButton(buttonStartDrying);
}

static void ShowRunningSettings(void)
{
    if (dryLimits == NULL || limitCount == 0)
        return;
    CfsBox *box = GetCfsBox(shownBox - 1);
    if (box == NULL) {
        ShowMsgbox("box id is invalid", NULL, 1000, lv_scr_act());
        return;
    }
    if (box->isPro != 1) {
        ShowMsgbox("不是CFS 2", NULL, 1000, lv_scr_act());
        return;
    }
    bool isFirstEmpty = false;
    bool isSecondEmpty = false;
    if (isLeft) {
        if (box->slots[0].state == 0)
            isFirstEmpty = true;
        if (box->slots[1].state == 0)
            isSecondEmpty = true;
    } else {
        if (box->slots[2].state == 0)
            isFirstEmpty = true;
        if (box->slots[3].state == 0)
            isSecondEmpty = true;
    }
    if (!isFirstEmpty || !isSecondEmpty) {
        char text[256] = {0};
        snprintf(text, sizeof(text), textPleaseRemoveFilamentFromCFS2[GetLanguage()], isLeft ? "L" : "R");
        ShowMsgbox(text, NULL, 1000, lv_scr_act());
        return;
    }
    if (box->ac == 0) {
        ShowMsgbox(textCFS2ExternalPowerDisconnectedPlease[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    char options[1024] = {0};
    if (!ReadLimits(options, sizeof(options))) {
        ShowMsgbox(textFilamentTypeListEmpty[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    HideSideBar();
    BlockSideBarByDialog(1);
    CombineLimits(&firstLimits, &secondLimits);
    lv_obj_t *back = lv_obj_create(lv_scr_act());
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(back, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(back);
    lv_obj_set_width(panel, 418);
    lv_obj_set_height(panel, 373);
    lv_obj_set_align(panel, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(panel);
    lv_obj_set_width(title, lv_pct(96));
    lv_obj_set_height(title, 30);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID);
    lv_obj_set_y(title, 27);
    lv_label_set_long_mode(title, LV_LABEL_LONG_WRAP);
    lv_label_set_text(title, textDryingSettings[GetLanguage()]);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *imageClose = lv_img_create(panel);
    lv_obj_set_width(imageClose, LV_SIZE_CONTENT);
    lv_obj_set_height(imageClose, LV_SIZE_CONTENT);
    lv_obj_align(imageClose, LV_ALIGN_TOP_RIGHT, -13, 13);
    lv_img_set_src(imageClose, &ui_img_shared_23x23);
    lv_obj_add_flag(imageClose, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(imageClose, 30);
    lv_obj_t *boxFilaments = lv_obj_create(panel);
    lv_obj_set_width(boxFilaments, 260);
    lv_obj_set_height(boxFilaments, 52);
    lv_obj_set_align(boxFilaments, LV_ALIGN_TOP_MID);
    lv_obj_set_y(boxFilaments, 103);
    lv_obj_clear_flag(boxFilaments, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(boxFilaments, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(boxFilaments, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(boxFilaments, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(boxFilaments, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(boxFilaments, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(boxFilaments, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(boxFilaments, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(boxFilaments, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(boxFilaments, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    dropdownRunningFirst = lv_dropdown_create(boxFilaments);
    lv_dropdown_set_options(dropdownRunningFirst, options);
    lv_obj_set_width(dropdownRunningFirst, 127);
    lv_obj_set_height(dropdownRunningFirst, 52);
    lv_obj_align(dropdownRunningFirst, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(dropdownRunningFirst, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownRunningFirst, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownRunningFirst, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownRunningFirst, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownRunningFirst, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownRunningFirst, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownRunningFirst, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownRunningFirst, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownRunningFirst, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownRunningFirst, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownRunningFirst, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownRunningFirst, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownRunningFirst, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownRunningFirst, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_clear_flag(dropdownRunningFirst, LV_OBJ_FLAG_SCROLLABLE);
    lv_dropdown_set_symbol(dropdownRunningFirst, &ui_img_shared_21x18);
    lv_obj_set_style_pad_left(dropdownRunningFirst, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownRunningFirst, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *line = lv_obj_create(boxFilaments);
    lv_obj_set_width(line, 1);
    lv_obj_set_height(line, 28);
    lv_obj_set_align(line, LV_ALIGN_CENTER);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(line, lv_color_hex(0x606060), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(line, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(line, lv_color_hex(0x606060), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(line, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    dropdownRunningSecond = lv_dropdown_create(boxFilaments);
    lv_dropdown_set_options(dropdownRunningSecond, options);
    lv_obj_set_width(dropdownRunningSecond, 127);
    lv_obj_set_height(dropdownRunningSecond, 52);
    lv_obj_align(dropdownRunningSecond, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(dropdownRunningSecond, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownRunningSecond, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownRunningSecond, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownRunningSecond, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownRunningSecond, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownRunningSecond, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownRunningSecond, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownRunningSecond, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownRunningSecond, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownRunningSecond, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownRunningSecond, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownRunningSecond, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownRunningSecond, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownRunningSecond, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_clear_flag(dropdownRunningSecond, LV_OBJ_FLAG_SCROLLABLE);
    lv_dropdown_set_symbol(dropdownRunningSecond, &ui_img_shared_21x18);
    lv_obj_set_style_pad_left(dropdownRunningSecond, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(dropdownRunningSecond, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    int index = -1;
    index = lv_dropdown_get_option_index(dropdownRunningSecond, secondLimits.type);
    if (index >= 0)
        lv_dropdown_set_selected(dropdownRunningSecond, index);
    index = lv_dropdown_get_option_index(dropdownRunningFirst, firstLimits.type);
    if (index >= 0)
        lv_dropdown_set_selected(dropdownRunningFirst, index);
    lv_obj_t *boxTemp = lv_obj_create(panel);
    lv_obj_set_width(boxTemp, 260);
    lv_obj_set_height(boxTemp, 52);
    lv_obj_set_align(boxTemp, LV_ALIGN_TOP_MID);
    lv_obj_set_y(boxTemp, 176);
    lv_obj_clear_flag(boxTemp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(boxTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(boxTemp, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(boxTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(boxTemp, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(boxTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(boxTemp, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(boxTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(boxTemp, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(boxTemp, LV_OBJ_FLAG_CLICKABLE);
    labelRunningTemp = lv_label_create(boxTemp);
    lv_obj_set_width(labelRunningTemp, lv_pct(96));
    lv_obj_set_height(labelRunningTemp, LV_SIZE_CONTENT);
    lv_obj_set_align(labelRunningTemp, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelRunningTemp, LV_LABEL_LONG_WRAP);
    lv_label_set_text_fmt(labelRunningTemp, "%d ℃", index >= 0 ? setTemp : 80);
    lv_obj_set_style_text_align(labelRunningTemp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRunningTemp, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRunningTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRunningTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonChange = lv_btn_create(panel);
    lv_obj_set_width(buttonChange, 146);
    lv_obj_set_height(buttonChange, 60);
    lv_obj_set_align(buttonChange, LV_ALIGN_TOP_MID);
    lv_obj_set_y(buttonChange, 293);
    lv_obj_add_flag(buttonChange, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonChange, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonChange, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonChange, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonChange, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonChange, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_bg_opa(buttonChange, 77, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_shadow_color(buttonChange, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonChange, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonChange, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonChange, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonChange, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonChange, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonChange, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonChange, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonChange, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonChange, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonChange, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonChange, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonChange, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonChange, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelChange = lv_label_create(buttonChange);
    lv_obj_set_width(labelChange, lv_pct(100));
    lv_obj_set_height(labelChange, LV_SIZE_CONTENT);
    lv_obj_set_align(labelChange, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelChange, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelChange, textOK_2[GetLanguage()]);
    lv_obj_set_style_text_align(labelChange, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChange, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(boxTemp, ui_event_runningTemp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownRunningFirst, ui_event_runningFirst, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownRunningSecond, ui_event_runningSecond, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageClose, ui_event_closeSettings, LV_EVENT_ALL, back);
    lv_obj_add_event_cb(buttonChange, ui_event_buttonChange, LV_EVENT_ALL, back);
}

static void ShowPutAwayHelp(void)
{
    BlockSideBarByDialog(1);
    HideSideBar();
    lv_obj_t *back = lv_obj_create(lv_scr_act());
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(back, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(back);
    lv_obj_set_width(panel, 418);
    lv_obj_set_height(panel, 429);
    lv_obj_set_align(panel, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(panel);
    lv_obj_set_width(title, 343);
    lv_obj_set_height(title, 30);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID);
    lv_obj_set_y(title, 27);
    lv_label_set_long_mode(title, LV_LABEL_LONG_WRAP);
    lv_label_set_text(title, textExtractTheFilament[GetLanguage()]);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *imageClose = lv_img_create(panel);
    lv_obj_set_width(imageClose, LV_SIZE_CONTENT);
    lv_obj_set_height(imageClose, LV_SIZE_CONTENT);
    lv_obj_align(imageClose, LV_ALIGN_TOP_RIGHT, -13, 13);
    lv_img_set_src(imageClose, &ui_img_shared_23x23);
    lv_obj_add_flag(imageClose, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(imageClose, 50);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "img_manual_dry_putaway_filament.png");
    lv_obj_t *image = lv_img_create(panel);
    lv_obj_set_width(image, LV_SIZE_CONTENT);
    lv_obj_set_height(image, LV_SIZE_CONTENT);
    lv_obj_align(image, LV_ALIGN_TOP_MID, 0, 76);
    lv_img_set_src(image, path);
    unsigned char language = GetLanguage();
    lv_obj_t *label = lv_label_create(panel);
    if (language == 0 || language == '\n') {
        lv_obj_set_width(label, 323);
    } else {
        lv_obj_set_width(label, 398);
    }
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 315);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, textDryingFilamentWhileItRemainsInserted[language]);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(imageClose, ui_event_closeDialog, LV_EVENT_ALL, back);
}

static void ShowTemperatureHelp(void)
{
    BlockSideBarByDialog(1);
    HideSideBar();
    lv_obj_t *back = lv_obj_create(lv_scr_act());
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(back, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(back);
    lv_obj_set_width(panel, 418);
    lv_obj_set_height(panel, 429);
    lv_obj_set_align(panel, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *title = lv_label_create(panel);
    lv_obj_set_width(title, 343);
    lv_obj_set_height(title, 30);
    lv_obj_set_align(title, LV_ALIGN_TOP_MID);
    lv_obj_set_y(title, 27);
    lv_label_set_long_mode(title, LV_LABEL_LONG_WRAP);
    lv_label_set_text(title, textDryingTemperature[GetLanguage()]);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(title, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *imageClose = lv_img_create(panel);
    lv_obj_set_width(imageClose, LV_SIZE_CONTENT);
    lv_obj_set_height(imageClose, LV_SIZE_CONTENT);
    lv_obj_align(imageClose, LV_ALIGN_TOP_RIGHT, -13, 13);
    lv_img_set_src(imageClose, &ui_img_shared_23x23);
    lv_obj_add_flag(imageClose, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(imageClose, 50);
    lv_obj_t *qrcode = lv_qrcode_create(panel, 190, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
    lv_obj_set_width(qrcode, 190);
    lv_obj_set_height(qrcode, 190);
    char address[256] = {0};
    snprintf(address, sizeof(address), "%s",
             GetLanguage() == 0 ? "https://wiki.creality.com/zh/cfs-2" : "https://wiki.creality.com/en/cfs-2");
    lv_qrcode_update(qrcode, address, strlen(address));
    lv_obj_align(qrcode, LV_ALIGN_TOP_MID, 0, 92);
    unsigned char language = GetLanguage();
    lv_obj_t *label = lv_label_create(panel);
    if (language > 1 && language <= 7) {
        lv_obj_set_width(label, 408);
    } else {
        lv_obj_set_width(label, 333);
    }
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_align(label, LV_ALIGN_TOP_MID, 0, 302);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, textUseTheCrealityCloudAppTo_1[language]);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(imageClose, ui_event_closeDialog, LV_EVENT_ALL, back);
}

static void ShowDryingEnd(char *text)
{
    if (text == NULL)
        return;
    UpdateStartButton(buttonStartDrying);
    BlockSideBarByDialog(1);
    HideSideBar();
    lv_obj_t *back = lv_obj_create(lv_scr_act());
    lv_obj_set_width(back, 800);
    lv_obj_set_height(back, 480);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(back, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(back, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(back);
    lv_obj_set_width(panel, 400);
    lv_obj_set_height(panel, 244);
    lv_obj_set_align(panel, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 16, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x444444), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_dry_proc_finished.png");
    lv_obj_t *image = lv_img_create(panel);
    lv_obj_set_width(image, LV_SIZE_CONTENT);
    lv_obj_set_height(image, LV_SIZE_CONTENT);
    lv_obj_align(image, LV_ALIGN_TOP_MID, 0, 40);
    lv_img_set_src(image, path);
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_width(label, 360);
    lv_obj_set_height(label, 30);
    lv_obj_set_align(label, LV_ALIGN_TOP_MID);
    lv_obj_set_y(label, 119);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *line = lv_obj_create(panel);
    lv_obj_set_width(line, 400);
    lv_obj_set_height(line, 1);
    lv_obj_set_align(line, LV_ALIGN_TOP_MID);
    lv_obj_set_y(line, 180);
    lv_obj_clear_flag(line, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(line, lv_color_hex(0x555555), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(line, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *button = lv_obj_create(panel);
    lv_obj_set_width(button, 360);
    lv_obj_set_height(button, 62);
    lv_obj_set_align(button, LV_ALIGN_TOP_MID);
    lv_obj_set_y(button, 182);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x444444), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *labelOK = lv_label_create(button);
    lv_obj_set_width(labelOK, 323);
    lv_obj_set_height(labelOK, LV_SIZE_CONTENT);
    lv_obj_align(labelOK, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelOK, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelOK, textOK_2[GetLanguage()]);
    lv_obj_set_style_text_align(labelOK, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOK, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelOK, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(button, ui_event_closeDialog, LV_EVENT_ALL, back);
}

static void ShowRunningTemp(void)
{
    if (labelRunningTemp != NULL)
        lv_label_set_text_fmt(labelRunningTemp, "%d ℃", setTemp);
}

static void ShowDryingPicture(bool drying, bool isLeftDrying, bool isRightDrying, bool leftFan, bool rightFan)
{
    LV_UNUSED(isLeftDrying);
    LV_UNUSED(isRightDrying);
    if (!drying || imageChamber == NULL)
        return;
    unsigned char picture = 0;
    char path[256] = {0};
    if (isLeft) {
        if (leftFan) {
            picture = 0x01;
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_left_cabin_dehumidification.png");
        } else {
            picture = 0x02;
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_left_cabin_drying.png");
        }
    } else {
        if (rightFan) {
            picture = 0x10;
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_right_cabin_dehumidification.png");
        } else {
            picture = 0x20;
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_right_cabin_drying.png");
        }
    }
    if (picture != shownPicture) {
        shownPicture = picture;
        lv_img_set_src(imageChamber, path);
    }
}

static void CheckDryingEnd(bool left, bool right, unsigned char leftReason, unsigned char rightReason)
{
    char text[200] = {0};
    if (isLeft) {
        if (left != isLeftDrying) {
            if (isLeftDrying) {
                if (leftReason == 1)
                    snprintf(text, sizeof(text), textChamberDryingCanceled[GetLanguage()], "L");
                else if (leftReason == 2)
                    snprintf(text, sizeof(text), textChamberDryingFailed[GetLanguage()], "L");
                else if (leftReason == 3)
                    snprintf(text, sizeof(text), "%s", textFilamentInsertedDryingStopped[GetLanguage()]);
                else
                    snprintf(text, sizeof(text), textChamberDryingCompleted[GetLanguage()], "L");
                ShowDryingEnd(text);
                ShowProgress(false);
                shownPicture = 0;
            }
            isLeftDrying = left;
        }
        if (right != isRightDrying)
            isRightDrying = right;
    } else {
        if (right != isRightDrying) {
            if (isRightDrying) {
                if (rightReason == 1)
                    snprintf(text, sizeof(text), textChamberDryingCanceled[GetLanguage()], "R");
                else if (rightReason == 2)
                    snprintf(text, sizeof(text), textChamberDryingFailed[GetLanguage()], "R");
                else if (rightReason == 3)
                    snprintf(text, sizeof(text), "%s", textFilamentInsertedDryingStopped[GetLanguage()]);
                else
                    snprintf(text, sizeof(text), textChamberDryingCompleted[GetLanguage()], "R");
                ShowDryingEnd(text);
                ShowProgress(false);
                shownPicture = 0;
            }
            isRightDrying = right;
        }
        if (left != isLeftDrying)
            isLeftDrying = left;
    }
}

void UpdateTempRange(void)
{
    highestTemp = firstLimits.maxTemp;
    if (secondLimits.maxTemp < highestTemp)
        highestTemp = secondLimits.maxTemp;
    lowestTemp = firstLimits.minTemp;
    if (secondLimits.minTemp > lowestTemp)
        lowestTemp = secondLimits.minTemp;
}

static bool IsTempRangeValid(void)
{
    return highestTemp >= lowestTemp;
}

static int ShowChamberPicture(void)
{
    char text[256] = {0};
    if (isLeft != 0) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_left_cabin_drying.png");
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_right_cabin_drying.png");
    }
    if (imageChamber != NULL)
        lv_img_set_src(imageChamber, text);
}

static void SelectFirstLimits(void)
{
    if (dryLimits != NULL && limitCount != 0) {
        isFromSecond = 0;
        firstLimits = dryLimits[0];
        secondLimits = dryLimits[0];
        CombineLimits(&firstLimits, &secondLimits);
        ShowTempAndTime();
        if (dropdownFirst != NULL)
            lv_dropdown_set_selected(dropdownFirst, 0);
        if (dropdownSecond != NULL)
            lv_dropdown_set_selected(dropdownSecond, 0);
    }
}

static bool CombineLimits(DryLimits *first, DryLimits *second)
{
    if (first == NULL || second == NULL)
        return false;
    highestTemp = first->maxTemp;
    if (highestTemp > second->maxTemp)
        highestTemp = second->maxTemp;
    lowestTemp = first->minTemp;
    if (lowestTemp < second->minTemp)
        lowestTemp = second->minTemp;
    if (IsTempRangeValid()) {
        setTemp = (lowestTemp + highestTemp) / 2;
        setHours = first->time;
        if (setHours > second->time)
            setHours = second->time;
    } else if (first->maxTemp < second->minTemp) {
        lowestTemp = first->minTemp;
        highestTemp = first->maxTemp;
        setTemp = first->temp;
        setHours = first->time;
    } else {
        lowestTemp = second->minTemp;
        highestTemp = second->maxTemp;
        setTemp = second->temp;
        setHours = second->time;
    }
    return true;
}
