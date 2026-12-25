/* k1_horizontal_ui/ui_Screen_SelftestAll.c of display-server 1.1.8.0 (0xd53c4-0xd830c). GPLv3. Heats nozzle and bed, runs the fans and moves the printer. */
#include "ui_Screen_SelftestAll.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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
#include "ui_screen_AxisMove.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_Updateversion.h"
#include "ui_Screen_Widgets.h"

/* stock puts "S:" before a path of up to 255 letters into 256 */
#pragma GCC diagnostic ignored "-Wformat-truncation"

lv_obj_t *ui_Screen_SelftestAll = NULL;
bool running = 0;
int current = 0;
int nozzleAtStart = 0;
int bedAtStart = 0;
int checkCount = 0;
bool startSelftestUpload = 0;
static bool doneBoxOpen;
static bool bedMustCool;
static int bedFrom;
static bool bedPowerRuns;
static bool bedWarmed;
static CheckLine lines[8];
static int wanted[8];
lv_obj_t *selftestAllImagePrinter;
lv_style_t selftestAllStyleLine;
lv_obj_t *panelChecks;
lv_style_t styleResult;
lv_obj_t *selftestAllLabelHint;
lv_obj_t *panelPicture;
lv_style_t styleName;
lv_obj_t *selftestAllLabelTitle;

static void ui_event_Screen_SelftestAll(lv_event_t *e);
static CheckLine AddCheckLine(lv_obj_t *parent, SelftestCheck check);
static void StartCheck(int check);
static void MarkRunning(CheckLine line);
static void ChecksConfirmed(void);

static void InitStyles(void)
{
    lv_style_init(&selftestAllStyleLine);
    lv_style_reset(&selftestAllStyleLine);
    lv_style_set_radius(&selftestAllStyleLine, 8);
    lv_style_set_bg_color(&selftestAllStyleLine, lv_color_make(41, 41, 44));
    lv_style_set_bg_opa(&selftestAllStyleLine, 0);
    lv_style_set_border_color(&selftestAllStyleLine, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&selftestAllStyleLine, 0);
    lv_style_set_pad_all(&selftestAllStyleLine, 0);
    lv_style_init(&styleName);
    lv_style_reset(&styleName);
    lv_style_set_radius(&styleName, 0);
    lv_style_set_bg_color(&styleName, lv_color_make(41, 41, 44));
    lv_style_set_bg_opa(&styleName, 0);
    lv_style_set_border_color(&styleName, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleName, 0);
    lv_style_set_pad_all(&styleName, 0);
    lv_style_set_text_color(&styleName, lv_color_make(106, 112, 125));
    lv_style_set_text_letter_space(&styleName, 0);
    lv_style_set_text_font(&styleName, lv_font22.font);
    lv_style_init(&styleResult);
    lv_style_reset(&styleResult);
    lv_style_set_img_recolor(&styleResult, lv_color_make(255, 255, 255));
    lv_style_set_img_recolor_opa(&styleResult, 0);
    lv_style_set_img_opa(&styleResult, 255);
}

void ui_Screen_SelftestAll_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_SelftestAll = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestAll, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SelftestAll, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SelftestAll, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestAll, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestAllLabelTitle = lv_label_create(ui_Screen_SelftestAll);
    lv_obj_set_width(selftestAllLabelTitle, 600);
    lv_obj_set_height(selftestAllLabelTitle, 34);
    lv_obj_set_x(selftestAllLabelTitle, 0);
    lv_obj_set_y(selftestAllLabelTitle, 20);
    lv_obj_set_align(selftestAllLabelTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(selftestAllLabelTitle, textSelfCheck_1[language]);
    lv_obj_set_style_text_color(selftestAllLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestAllLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestAllLabelTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestAllLabelTitle, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPicture = lv_obj_create(ui_Screen_SelftestAll);
    lv_obj_set_width(panelPicture, 302);
    lv_obj_set_height(panelPicture, 398);
    lv_obj_set_x(panelPicture, 14);
    lv_obj_set_y(panelPicture, 64);
    lv_obj_clear_flag(panelPicture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPicture, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPicture, lv_color_hex(0x1C1C1D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelPicture, lv_color_hex(0x080809), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(panelPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelPicture, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestAllImagePrinter = lv_img_create(panelPicture);
    lv_img_set_src(selftestAllImagePrinter, &ui_img_SelftestAll_163x134);
    lv_obj_set_width(selftestAllImagePrinter, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestAllImagePrinter, LV_SIZE_CONTENT);
    lv_obj_set_x(selftestAllImagePrinter, 14);
    lv_obj_set_y(selftestAllImagePrinter, 64);
    lv_obj_set_align(selftestAllImagePrinter, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(selftestAllImagePrinter, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(selftestAllImagePrinter, LV_OBJ_FLAG_SCROLLABLE);
    selftestAllLabelHint = lv_label_create(panelPicture);
    lv_obj_set_width(selftestAllLabelHint, 278);
    lv_obj_set_height(selftestAllLabelHint, LV_SIZE_CONTENT);
    lv_label_set_long_mode(selftestAllLabelHint, LV_LABEL_LONG_WRAP);
    lv_label_set_text(selftestAllLabelHint, textDontTouchThePrinterDuringSelf[language]);
    lv_obj_set_style_text_color(selftestAllLabelHint, lv_color_hex(0xFFD158), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestAllLabelHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestAllLabelHint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestAllLabelHint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(selftestAllLabelHint, selftestAllImagePrinter, LV_ALIGN_OUT_BOTTOM_MID, 0, 30);
    panelChecks = lv_obj_create(ui_Screen_SelftestAll);
    lv_obj_set_width(panelChecks, 455);
    lv_obj_set_height(panelChecks, 398);
    lv_obj_set_x(panelChecks, 330);
    lv_obj_set_y(panelChecks, 64);
    lv_obj_set_style_pad_all(panelChecks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelChecks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelChecks, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panelChecks, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_row(panelChecks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelChecks, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelChecks, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelChecks, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelChecks, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelChecks, lv_color_hex(0x080808), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(panelChecks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(panelChecks, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelChecks, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelChecks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    InitStyles();
    lv_obj_add_event_cb(ui_Screen_SelftestAll, ui_event_Screen_SelftestAll, LV_EVENT_ALL, NULL);
}

static void StartChecks(lv_timer_t *timer)
{
    void *first = timer->user_data;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:168", "checkself timer userdata:%s", first);
    if (strcmp(first, "0") == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:172", "start checkself all");
        running = 1;
        current = 0;
        StartCheck(wanted[current]);
        MarkRunning(lines[current]);
        return;
    }
}

static void ui_event_Screen_SelftestAll(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        char path[256] = {0};
        switch (deviceModel - 1000) {
        case 2:
            break;
        case 3:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "K1_CheckTips.png");
            lv_img_set_src(selftestAllImagePrinter, path);
            break;
        case 4:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(), "K1Max_Checktips.png");
            lv_img_set_src(selftestAllImagePrinter, path);
            break;
        case 13:
        case 16:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(), "K2Plus_Checktips.png");
            lv_obj_set_x(selftestAllImagePrinter, 14);
            lv_obj_set_y(selftestAllImagePrinter, 35);
            lv_img_set_src(selftestAllImagePrinter, path);
            break;
        case 18:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(),
                     "img_f028_Checktips.png");
            lv_obj_set_x(selftestAllImagePrinter, 14);
            lv_obj_set_y(selftestAllImagePrinter, 35);
            lv_img_set_src(selftestAllImagePrinter, path);
            break;
        case 15:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(), "K2_Checktips.png");
            lv_obj_set_x(selftestAllImagePrinter, 14);
            lv_obj_set_y(selftestAllImagePrinter, 35);
            lv_img_set_src(selftestAllImagePrinter, path);
            break;
        case 14:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(), "K2Pro_Checktips.png");
            lv_obj_set_x(selftestAllImagePrinter, 14);
            lv_obj_set_y(selftestAllImagePrinter, 35);
            lv_img_set_src(selftestAllImagePrinter, path);
            break;
        case 17:
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(),
                     "img_k2_s1_check_tips.png");
            lv_obj_set_x(selftestAllImagePrinter, 14);
            lv_obj_set_y(selftestAllImagePrinter, 35);
            lv_img_set_src(selftestAllImagePrinter, path);
            break;
        }
        if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
            deviceModel == 1017) {
            lv_obj_align_to(selftestAllLabelHint, selftestAllImagePrinter, LV_ALIGN_OUT_BOTTOM_MID, -12, 20);
        } else if (deviceModel == 1018) {
            unsigned char language = GetLanguage();
            if (language == 9) {
                lv_obj_set_y(selftestAllImagePrinter, 5);
                lv_obj_align_to(selftestAllLabelHint, selftestAllImagePrinter, LV_ALIGN_OUT_BOTTOM_MID, -12, 5);
            } else if (language == 0) {
                lv_obj_set_y(selftestAllImagePrinter, 35);
                lv_obj_align_to(selftestAllLabelHint, selftestAllImagePrinter, LV_ALIGN_OUT_BOTTOM_MID, -12, 15);
            } else {
                lv_obj_set_y(selftestAllImagePrinter, 20);
                lv_obj_align_to(selftestAllLabelHint, selftestAllImagePrinter, LV_ALIGN_OUT_BOTTOM_MID, -12, 10);
            }
        } else {
            lv_obj_align_to(selftestAllLabelHint, selftestAllImagePrinter, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
        }
        lv_obj_clean(panelChecks);
        if (isFirstStart) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:268", "load page selftestall");
            int count = 7;
            wanted[count] = CHECK_END;
            for (int i = 0; i < count; i++) {
                wanted[i] = i;
                lines[i] = AddCheckLine(panelChecks, wanted[i]);
                lv_obj_add_flag(lines[i].checking.panel, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(lines[i].result, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_text_color(lines[i].name, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            nozzleAtStart = atoi(nozzleTempText);
            bedAtStart = atoi(bedTempText);
            SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, 2, "10");
            SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, 2, "20");
            GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "9");
            lv_timer_t *timer = lv_timer_create(StartChecks, 1000, "0");
            lv_timer_set_repeat_count(timer, 1);
            running = 0;
            current = 0;
            bedPowerRuns = 0;
            bedMustCool = 0;
            bedFrom = 0;
            bedWarmed = 0;
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:306", "load manual check");
            for (int i = 0; i < checkCount; i++) {
                lines[i] = AddCheckLine(panelChecks, wanted[i]);
                lv_obj_add_flag(lines[i].checking.panel, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(lines[i].result, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_text_color(lines[i].name, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:320", "start manual check");
            running = 1;
            current = 0;
            StartCheck(wanted[current]);
            MarkRunning(lines[current]);
        }
    }
    if (code == LV_EVENT_SCREEN_UNLOAD_START) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:329", "unload selftest page");
        running = 0;
        if (doneBoxOpen) {
            CloseSelftestMsgbox();
            doneBoxOpen = 0;
        }
        for (int i = 0; i <= 7; i++) {
            if (lines[i].checking.timer != NULL) {
                lv_timer_pause(lines[i].checking.timer);
                lv_timer_del(lines[i].checking.timer);
                lines[i].checking.timer = NULL;
            }
        }
        memset(lines, 0, sizeof(lines));
    }
}

static void AskFanSpeed(lv_timer_t *timer)
{
    void *position = timer->user_data;
    running = 1;
    current = atoi(position);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:356", "currenrcheck process change:%d", current);
    CmdGetFanSpeeds();
}

static void BedPowerStarted(lv_timer_t *timer)
{
    (void)timer;
    bedPowerRuns = 1;
}

void SelftestAllShowLanguage(void)
{
    unsigned char language = GetLanguage();
    lv_label_set_text(selftestAllLabelTitle, textSelfCheck_1[language]);
    lv_label_set_text(selftestAllLabelHint, textDontTouchThePrinterDuringSelf[language]);
}

void SelftestAllShowTemp(int nozzle, int bed, int bedTarget)
{
    if (!running) {
        return;
    }
    if (nozzle - nozzleAtStart > 10 && current == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:378", "-----hotend temper test finished");
        SelftestAllCheckDone(CHECK_NOZZLE, 1);
    }
    if (deviceModel == 1015) {
        if (bedPowerRuns) {
            if (!bedMustCool) {
                if (bed - bedFrom > 5) {
                    bedWarmed = 1;
                }
                if (bedTarget == 0) {
                    if (bedWarmed) {
                        SelftestAllCheckDone(CHECK_BED, 1);
                    } else {
                        SelftestAllCheckDone(CHECK_BED, 0);
                    }
                    bedPowerRuns = 0;
                }
            } else if (fabs((double)(bed - bedFrom)) <= 2.0) {
                bedMustCool = 0;
            }
        }
    } else if (bed - bedAtStart > 5 && current == 1) {
        SelftestAllCheckDone(CHECK_BED, 1);
    }
}

static void ChecksConfirmed(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:421",
             "close the messagebox and confrim the selftest completed");
    doneBoxOpen = 0;
    CloseSelftestMsgbox();
    AxisMoveSelectTab(4);
    ChangePage(PAGE_AXIS_MOVE);
    if (checkUpdateFlag != 0) {
        checkVersionFlag++;
        if (checkVersionFlag <= 0) {
            checkVersionFlag = 1;
        }
        EnterUpdatePage(1);
        if (CountCfsBoxes() != 0) {
            checkCfsVersionFlag++;
            if (checkCfsVersionFlag <= 0) {
                checkCfsVersionFlag = 1;
            }
            EnterUpdatePage(5);
        }
    }
}

static void ShowChecksDone(void)
{
    MsgboxAction actions[2] = {NULL, ChecksConfirmed};
    unsigned char language = GetLanguage();
    ShowSelftestMsgbox(textTips[language], textSelfCheckCompleted[GetLanguage()], NULL, textOK_2[language], actions);
    doneBoxOpen = 1;
}

bool IsSelftestAllShown(void)
{
    return lv_scr_act() == ui_Screen_SelftestAll;
}

static void NextPicture(lv_timer_t *timer)
{
    void *panel = timer->user_data;
    if (!lv_obj_is_visible(panel)) {
        return;
    }
    int shown = 0;
    for (int i = 0; i <= 3; i++) {
        if (!lv_obj_has_flag(lv_obj_get_child(panel, i), LV_OBJ_FLAG_HIDDEN)) {
            shown = i;
            break;
        }
    }
    lv_obj_add_flag(lv_obj_get_child(panel, shown), LV_OBJ_FLAG_HIDDEN);
    shown++;
    shown = shown % 4;
    lv_obj_clear_flag(lv_obj_get_child(panel, shown), LV_OBJ_FLAG_HIDDEN);
    return;
}

static Checking CreateChecking(lv_obj_t *parent, lv_align_t align, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                               lv_coord_t height)
{
    Checking checking = {0};
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_size(panel, width, height);
    lv_obj_align(panel, align, x, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    checking.panel = panel;
    lv_obj_t *picture0 = lv_img_create(panel);
    lv_obj_add_flag(picture0, LV_OBJ_FLAG_HIDDEN);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "selfchecking_0.png");
    lv_img_set_src(picture0, path);
    lv_obj_t *picture1 = lv_img_create(panel);
    lv_obj_add_flag(picture1, LV_OBJ_FLAG_HIDDEN);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "selfchecking_1.png");
    lv_img_set_src(picture1, path);
    lv_obj_t *picture2 = lv_img_create(panel);
    lv_obj_add_flag(picture2, LV_OBJ_FLAG_HIDDEN);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "selfchecking_2.png");
    lv_img_set_src(picture2, path);
    lv_obj_t *picture3 = lv_img_create(panel);
    lv_obj_add_flag(picture3, LV_OBJ_FLAG_HIDDEN);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "selfchecking_3.png");
    lv_img_set_src(picture3, path);
    lv_timer_t *timer = lv_timer_create(NextPicture, 700, panel);
    checking.timer = timer;
    return checking;
}

static void StyleLine(lv_obj_t *panel, lv_obj_t *name, lv_obj_t *result)
{
    lv_obj_add_style(panel, &selftestAllStyleLine, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panel, 455, 55);
    lv_obj_set_width(name, LV_SIZE_CONTENT);
    lv_obj_set_height(name, LV_SIZE_CONTENT);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_add_style(name, &styleName, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_width(result, LV_SIZE_CONTENT);
    lv_obj_set_height(result, LV_SIZE_CONTENT);
    lv_obj_align(result, LV_ALIGN_RIGHT_MID, -25, 0);
    lv_obj_add_style(result, &styleResult, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_img_set_src(result, &ui_img_shared_30x30_2);
}

static CheckLine AddCheckLine(lv_obj_t *parent, SelftestCheck check)
{
    CheckLine line = {0};
    line.panel = lv_obj_create(parent);
    line.name = lv_label_create(line.panel);
    line.result = lv_img_create(line.panel);
    line.checking = CreateChecking(line.panel, LV_ALIGN_RIGHT_MID, -27, 0, 25, 38);
    int language = GetLanguage();
    switch (check) {
    case CHECK_NOZZLE:
        lv_label_set_text(line.name, textNozzleHeating_1[language]);
        break;
    case CHECK_BED:
        lv_label_set_text(line.name, textHeatedBedHeating[language]);
        break;
    case CHECK_NOZZLE_FAN:
        lv_label_set_text(line.name, textHotendCoolingFan[language]);
        break;
    case CHECK_MODEL_FAN:
        lv_label_set_text(line.name, textModelFan_1[language]);
        break;
    case CHECK_SHAPING:
        lv_label_set_text(line.name, textInputShaping_2[language]);
        break;
    case CHECK_LEVELING:
        if (isFirstStart && (deviceModel == 1013 || deviceModel == 1018 || deviceModel == 1016)) {
            lv_label_set_text(line.name, textZOffsetCalibration[language]);
        } else {
            lv_label_set_text(line.name, textAutoLeveling_1[language]);
        }
        break;
    case CHECK_CUTTER:
        lv_label_set_text(line.name, textCutterCalibration[language]);
        break;
    case CHECK_BELTS:
        lv_label_set_text(line.name, textBeltTension[language]);
        break;
    default:
        lv_label_set_text(line.name, textNozzleHeating_1[language]);
        break;
    }
    StyleLine(line.panel, line.name, line.result);
    return line;
}

void delete_singlecheck_obj(CheckLine line)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:591", "delete singlecheck obj,name:%s",
             lv_label_get_text(line.name));
    if (line.panel == NULL) { /* LVGL's assert, with the words of stock */
        _lv_log_add(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c", 592, __func__, "Asserted at expression: %s (%s)",
                    "singlecheck.checkobj != NULL", "NULL pointer");
        while (1) {
        }
    }
    lv_obj_del(line.panel);
}

static void StartCheck(int check)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:598", "start singlecheck :%d", check);
    switch (check) {
    case CHECK_NOZZLE: {
        char command[30] = {0};
        if (nozzleAtStart <= 249) {
            snprintf(command, sizeof(command), "2%d", nozzleAtStart + 50);
        } else {
            snprintf(command, sizeof(command), "2%d", 300);
        }
        SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, strlen(command), command);
        break;
    }
    case CHECK_BED: {
        char command[60] = {0};
        int bed = atoi(bedTempText);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:619",
                 "-----start bed temper test, type %d, bed cur temp : %d", deviceModel, bed);
        if (deviceModel == 1015) {
            if (bed > 60) {
                bedMustCool = 1;
                bedFrom = 60;
                snprintf(command, sizeof(command), "M190 R60\n %s\n ", "BED_HEADER_POWER_CALIBRATION");
            } else {
                snprintf(command, sizeof(command), "M140 S%d\n %s\n ", bed + 20, "BED_HEADER_POWER_CALIBRATION");
                bedFrom = bed;
            }
            SendGcode(command);
            lv_timer_t *timer = lv_timer_create(BedPowerStarted, 10000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:639", "----------send f021 bed adjust cmd : %s",
                     command);
        } else {
            if (bedAtStart <= 79) {
                snprintf(command, sizeof(command), "1%d", bedAtStart + 20);
            } else {
                snprintf(command, sizeof(command), "1%d", 100);
            }
            SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, strlen(command), command);
        }
        break;
    }
    case CHECK_MODEL_FAN: {
        int percent = 100;
        CmdSetModelFan(percent);
        running = 0;
        lv_timer_t *timer = lv_timer_create(AskFanSpeed, 5000, "3");
        lv_timer_set_repeat_count(timer, 1);
        break;
    }
    case CHECK_NOZZLE_FAN:
        if (systemState.fanFeedback != 0) {
            char command[10] = {0};
            sprintf(command, "2%d", 100);
            SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, strlen(command), command);
            running = 0;
            lv_timer_t *timer = lv_timer_create(AskFanSpeed, 5000, "2");
            lv_timer_set_repeat_count(timer, 1);
            GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 1, "8");
        }
        break;
    case CHECK_SHAPING:
        SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 1, "3");
        break;
    case CHECK_LEVELING:
        if (isFirstStart && (deviceModel == 1013 || deviceModel == 1018 || deviceModel == 1016)) {
            CmdCalibrateZAxes();
        } else {
            SetPrinterItem(UI_SET_LEVELING_CONTROL, 1, "2");
        }
        break;
    case CHECK_CUTTER:
        SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 1, "h");
        break;
    case CHECK_BELTS:
        SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 1, "f");
        break;
    default:
        logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c:720", "start singlecheck number error");
        break;
    }
}

static void EndCheck(int check)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:726", "end singlecheck :%d", check);
    int percent;
    switch (check) {
    case CHECK_NOZZLE:
        SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, 2, "20");
        break;
    case CHECK_BED:
        SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, 2, "10");
        break;
    case CHECK_MODEL_FAN:
        percent = 0;
        CmdSetModelFan(percent);
        break;
    case CHECK_NOZZLE_FAN:
        SetPrinterItem(UI_SET_HEATING_TARGET_TEMP, 2, "20");
        break;
    default:
        logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c:754", "end singlecheck number error");
        break;
    case CHECK_CUTTER:
    case CHECK_SHAPING:
    case CHECK_LEVELING:
    case CHECK_BELTS:
        break;
    }
}

static void MarkRunning(CheckLine line)
{
    if (line.name != NULL) {
        lv_obj_set_style_text_color(line.name, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (line.checking.panel != NULL) {
        lv_obj_clear_flag(line.checking.panel, LV_OBJ_FLAG_HIDDEN);
    }
}

static void MarkDone(CheckLine line, bool good)
{
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    if (good) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:772", "check currentcheck completed");
        if (line.result != NULL) {
            lv_img_set_src(line.result, path);
        } else {
            logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c:776", "checkresultimg is NULL");
        }
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:780", "check currentcheck fail");
        if (line.result != NULL) {
            lv_img_set_src(line.result, &ui_img_shared_30x30_1);
        } else {
            logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c:784", "checkresultimg is NULL");
        }
    }
    if (line.checking.panel != NULL) {
        lv_obj_add_flag(line.checking.panel, LV_OBJ_FLAG_HIDDEN);
    } else {
        logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c:790", "checking is NULL");
    }
    if (line.result != NULL) {
        lv_obj_clear_flag(line.result, LV_OBJ_FLAG_HIDDEN);
    } else {
        logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c:795", "checkresultimg is NULL");
    }
    if (line.name != NULL) {
        lv_obj_set_style_text_color(line.name, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestAll.c:800", "checkname is NULL");
    }
}

void SelftestAllCheckDone(SelftestCheck check, bool good)
{
    if (!running) {
        return;
    }
    if (wanted[current] != (int)check) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:815", "currentcheck not input singlecheck, exit");
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:819", "check_singleprocess_completed");
        if (wanted[current + 1] == CHECK_END) {
            if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
                PlayTouchTone(2);
            }
            EndCheck(wanted[current]);
            MarkDone(lines[current], good);
            running = 0;
            if (isFirstStart) {
                SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "90");
                ChangePage(PAGE_SELFTEST_COMPLETED);
            } else {
                ShowChecksDone();
            }
        } else {
            EndCheck(wanted[current]);
            MarkDone(lines[current], good);
            current++;
            StartCheck(wanted[current]);
            MarkRunning(lines[current]);
        }
    }
}

void SelftestAllSetChecks(const int *checks, int count)
{
    checkCount = count;
    wanted[checkCount] = CHECK_END;
    for (int i = 0; i < checkCount; i++) {
        wanted[i] = checks[i];
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestAll.c:859", "manual check:%d", wanted[i]);
    }
}
