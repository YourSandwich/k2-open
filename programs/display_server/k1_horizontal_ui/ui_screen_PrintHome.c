/* The home page, at rest and while printing. It moves and heats: its cards set the targets of nozzle, bed and chamber, its
 * buttons pause, resume and stop a print. `(void)0`-like shapes such as `else if (1)` are stock's: there its compiler knew the answer.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_PrintHome.c (0x1755b0-0x1836d4), 1:1 reference. GPLv3. */
#include "ui_screen_PrintHome.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_messagebox.h"
#include "ui_custom_numbers_keys.h"
#include "ui_screen_AxisMove.h"
#include "ui_Screen_ExcludeObject.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_multi_color_printer.h"
#include "ui_screen_PrintHistory.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Updateversion.h"
#include "ui_Screen_Widgets.h"

/* stock puts "S:" before a path of up to 255 letters into 256 */
#pragma GCC diagnostic ignored "-Wformat-truncation"

lv_obj_t *ui_screen_PrintHome = NULL;
static int printedSeconds = 90;
static int remainingSeconds = 100;
static signed char percentDone = 50;
static unsigned int printLayer = 1;
static int endedAs = 1;
static unsigned int retryType = 6;
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *buttonMove;
static lv_obj_t *buttonFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonService;
static lv_obj_t *panelContent;
static lv_obj_t *panelTop;
static lv_obj_t *imageWifi;
static lv_obj_t *imageCamera;
static lv_obj_t *imageDrying;
static lv_obj_t *panelAvatar;
static lv_obj_t *imageAvatar;
static lv_obj_t *imageAvatarMask;
static lv_obj_t *labelLogin;
static lv_obj_t *panelRest;
static lv_obj_t *panelFiles;
static lv_obj_t *gifFiles;
static lv_obj_t *labelFiles;
static lv_obj_t *panelFilament;
static lv_obj_t *panelRack;
static lv_obj_t *labelRack;
static lv_obj_t *panelRackLine;
static lv_obj_t *panelCfs;
static lv_obj_t *labelCfs;
static lv_obj_t *panelCfsBoxes;
static lv_obj_t *panelFilamentCover;
static lv_obj_t *panelModel;
static lv_obj_t *panelPicture;
static lv_obj_t *imageModel;
static lv_obj_t *imageCreality;
static lv_obj_t *labelFile;
static lv_obj_t *panelPrint;
static lv_obj_t *panelStage;
static lv_obj_t *gifStage;
static lv_obj_t *labelStage;
static lv_obj_t *panelExclude;
static lv_obj_t *panelStop;
static lv_obj_t *panelPause;
static lv_obj_t *imagePause;
static lv_obj_t *panelProgress;
static void *unused1 __attribute__((unused));
static lv_obj_t *labelRemaining;
static lv_obj_t *barProgress;
static lv_obj_t *labelPercent;
static lv_obj_t *labelPercentSign;
static lv_obj_t *panelState;
static void *unused2 __attribute__((unused));
static lv_obj_t *panelNozzle;
static lv_obj_t *imageNozzle;
static lv_obj_t *labelNozzle;
static lv_obj_t *labelNozzleUnit;
static lv_obj_t *panelNozzleHeating;
static lv_obj_t *imageNozzleHeating;
static lv_obj_t *labelNozzleHeating;
static lv_obj_t *labelNozzleHeatingUnit;
static lv_obj_t *labelNozzleTarget;
static void *unused3 __attribute__((unused));
static lv_obj_t *panelBed;
static lv_obj_t *imageBed;
static lv_obj_t *labelBed;
static lv_obj_t *labelBedUnit;
static lv_obj_t *panelBedHeating;
static lv_obj_t *imageBedHeating;
static lv_obj_t *labelBedHeating;
static void *unused4 __attribute__((unused));
static lv_obj_t *labelBedTarget;
static lv_obj_t *labelBedHeatingUnit;
static lv_obj_t *panelChamber;
static lv_obj_t *imageChamber;
static lv_obj_t *labelChamber;
static lv_obj_t *labelChamberUnit;
static lv_obj_t *panelChamberHeating;
static lv_obj_t *imageChamberHeating;
static lv_obj_t *labelChamberHeating;
static void *unused5 __attribute__((unused));
static lv_obj_t *labelChamberTarget;
static lv_obj_t *labelChamberHeatingUnit;
static lv_obj_t *panelLight;
static lv_obj_t *imageLight;
static lv_obj_t *switchLight;
static lv_obj_t *panelBusy;
static lv_obj_t *gifBusy;
static lv_obj_t *panelStepsDialog;
static lv_obj_t *panelStepsBox;
static lv_obj_t *panelSteps;
static lv_obj_t *buttonStepsOk;
static lv_obj_t *labelStepsOk;
static short shownChamberTemp;
static short shownChamberTarget;
static short shownNozzleTemp;
static short shownNozzleTarget;
static short shownBedTemp;
static short shownBedTarget;
static char printFile[256];
static char printPicture[256];
static int shownState;
static unsigned char filamentRunout;
static bool powerLossAsked;
static bool completedShown;
static bool runoutForgotten;
static int usedFilament;
static int retryResult;
static bool lowTempFilament;
static unsigned char lightOn;
static char wifiBars;
static unsigned char cameraThere;
static unsigned char excludeThere;
static bool unused6 __attribute__((unused));
static unsigned char chamberHeating;
static unsigned char nozzleHeating;
static unsigned char bedHeating;
static unsigned char drying;
static bool userLoaded;
static bool userShown;
static bool unused7 __attribute__((unused));
static bool unused8 __attribute__((unused));
static bool unused9 __attribute__((unused));
static unsigned long long lastRefresh;
static void *unused10 __attribute__((unused));
static int nozzleSteady;
static int bedSteady;

static void MovePressed(lv_event_t *e);
static void FilesPressed(lv_event_t *e);
static void SettingsPressed(lv_event_t *e);
static void ServicePressed(lv_event_t *e);
static void AskNozzleTarget(lv_event_t *e);
static void AskBedTarget(lv_event_t *e);
static void LightPressed(lv_event_t *e);
static void StopPressed(lv_event_t *e);
static void PausePressed(lv_event_t *e);
static void AskChamberTarget(lv_event_t *e);
static void ShowNozzleHeating(bool value);
static void ShowBedHeating(bool value);
static void ShowLightSwitch(bool value);
static void ShowWifiPicture(char value);
static void ShowExcludeButton(bool value);
static void ShowCameraPicture(char value);
static void ShowRestingChamber(short value);
static void ShowCrealityMark(int value);
static void ShowFileName(void);
static void ShowModelPicture(void);
static void ShowPausePicture(void);
static void ShowCompleted(int result);
static void PausePrint(void);
static void AskStop(void);
static void ResumePrint(void);
static void PlaceNozzleUnit(void);
static void PlaceNozzleTarget(void);
static void PlaceBedUnit(void);
static void PlaceBedTarget(void);
static void PlaceChamberUnit(void);
static void PlaceChamberTarget(void);
static void ShowBusy(char value, char value2);
static void HideLight(void);
static void ShowPane(void);
static void ui_event_panelAvatar(lv_event_t *e);
static void ui_event_panelStage(lv_event_t *e);
static void ui_event_buttonStepsOk(lv_event_t *e);
static const char *PrepareStepText(int stage);
static void ClearSteps(void);
static void ShowStageGif(char value);
static void RunFilesGif(char value);
static void RunBusyGif(char value);
static void ShowDryingPicture(char value);
static void CompletedPressed(lv_event_t *e);
static void StopConfirmed(void);
static void StopDeclined(void);
static void PowerLossResume(void);
static void PowerLossCancel(void);
static void RunoutForget(void);
static void RunoutRefill(void);
static void PrintAgainPressed(lv_event_t *e);
void PrintHomeNothing(int value);
int PrintHomeGetUsedFilament(void);
bool PrintHomeIsKlipperGone(void);

static void ui_event_panelFilamentCover(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AxisMoveSelectTab(2);
        ChangePage(PAGE_AXIS_MOVE);
    }
}

static void ui_event_buttonMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        MovePressed(e);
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

static void ui_event_panelNozzle(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AskNozzleTarget(e);
    }
}

static void ui_event_panelBed(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AskBedTarget(e);
    }
}

static void ui_event_switchLight(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        LightPressed(e);
    }
}

static void ui_event_panelPause(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PausePressed(e);
    }
}

static void ui_event_panelStop(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        StopPressed(e);
    }
}

static void ui_event_panelChamber(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AskChamberTarget(e);
    }
}

static void ui_event_panelExclude(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (systemState.printState == 10) {
            ShowMsgbox(textStartingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (systemState.printState == 11) {
            ShowMsgbox(textPausingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (systemState.printState == 12) {
            ShowMsgbox(textResumingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (systemState.printState == 13) {
            ShowMsgbox(textPrintingIsStoppingPleaseDoNot[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (systemState.printState == 1 || systemState.printState == 2) {
            ChangePage(PAGE_EXCLUDE_OBJECT);
        }
    }
}

static void ui_event_panelFiles(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_FILE_MANAGE);
    }
}

static void AskPrintState(lv_timer_t *timer)
{
    (void)timer;
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "5");
    CmdGetCurrentPrint();
    CmdGetPrintProgress();
}

static void ui_event_screen_PrintHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        lv_timer_t *timer = lv_timer_create(AskPrintState, 100, NULL);
        lv_timer_set_repeat_count(timer, 1);
        PrintHomeShowCfs();
        ShowPane();
        if (!IsPrintNone()) {
            ShowModelPicture();
            ShowCrealityMark(percentDone);
            ShowFileName();
            ShowPausePicture();
        }
        ShowWifiPicture(wifiBars);
        ShowLightSwitch(lightOn);
        ShowExcludeButton(excludeThere);
        ShowCameraPicture(cameraThere != 0);
        PrintHomeShowNozzleTemp(systemState.nozzleTemp, systemState.nozzleTarget);
        PrintHomeShowBedTemp(systemState.bedTemp, systemState.bedTarget);
        PrintHomeShowChamberTemp(shownChamberTemp, shownChamberTarget);
        ShowDryingPicture(drying != 0);
        logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:464", "load the print home page------");
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        RunFilesGif(0);
    }
}

static lv_obj_t *CreateStep(lv_obj_t *list, const char *text)
{
    if (list == NULL || text == NULL) {
        return NULL;
    }
    lv_obj_t *step = lv_obj_create(list);
    if (step == NULL) {
        return NULL;
    }
    lv_obj_set_style_radius(step, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(step, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(step, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(step, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(step, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(step, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(step, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(step, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_height(step, 57);
    lv_obj_set_width(step, lv_pct(100));
    lv_obj_t *name = lv_label_create(step);
    if (name != NULL) {
        lv_obj_set_width(name, 370);
        lv_obj_set_height(name, LV_SIZE_CONTENT);
        lv_obj_align(name, LV_ALIGN_TOP_LEFT, 14, 0);
        lv_obj_set_style_text_color(name, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(name, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(name, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
        lv_label_set_text(name, text);
    }
    lv_obj_t *mark = lv_obj_create(step);
    if (mark != NULL) {
        lv_obj_set_style_radius(mark, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(mark, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(mark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(mark, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(mark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(mark, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(mark, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_border_opa(mark, 255, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_border_width(mark, 2, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_pad_all(mark, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_img_src(mark, &ui_img_shared_18x18, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_img_src(mark, &ui_img_PrintHome_18x18, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_bg_img_src(mark, &ui_img_PrintHome_24x24, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_height(mark, 32);
        lv_obj_set_width(mark, 32);
        lv_obj_align(mark, LV_ALIGN_TOP_RIGHT, -10, 0);
    }
    lv_obj_t *line = lv_obj_create(step);
    if (line != NULL) {
        lv_obj_set_style_radius(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_dir(line, LV_GRAD_DIR_NONE, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_grad_color(line, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_color(line, lv_color_hex(0x5E6064), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_dir(line, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(line, lv_color_hex(0x5E6064), LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_bg_opa(line, 255, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_bg_grad_dir(line, LV_GRAD_DIR_NONE, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_pad_all(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_height(line, 25);
        lv_obj_set_width(line, 3);
        lv_obj_align(line, LV_ALIGN_BOTTOM_RIGHT, -25, 0);
        lv_obj_set_style_border_width(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (line == NULL || name == NULL || mark == NULL) {
        lv_obj_del(step);
        step = NULL;
    }
    return step;
}

static void SetStepState(lv_obj_t *step, int state)
{
    if (step == NULL || lv_obj_get_child_cnt(step) <= 2) {
        return;
    }
    lv_obj_t *mark = lv_obj_get_child(step, 1);
    lv_obj_t *line = lv_obj_get_child(step, 2);
    if (mark == NULL || line == NULL) {
        return;
    }
    switch (state) {
    case 3: /* done */
        lv_obj_clear_state(mark, LV_STATE_DISABLED);
        lv_obj_add_state(mark, LV_STATE_CHECKED);
        lv_obj_clear_state(line, LV_STATE_DISABLED);
        lv_obj_add_state(line, LV_STATE_CHECKED);
        break;
    case 2: /* runs */
        lv_obj_clear_state(mark, LV_STATE_CHECKED | LV_STATE_DISABLED);
        lv_obj_add_state(mark, LV_STATE_DEFAULT);
        lv_obj_clear_state(line, LV_STATE_CHECKED | LV_STATE_DISABLED);
        lv_obj_add_state(line, LV_STATE_DEFAULT);
        break;
    default: /* waits */
        lv_obj_clear_state(mark, LV_STATE_CHECKED);
        lv_obj_add_state(mark, LV_STATE_DISABLED);
        lv_obj_clear_state(line, LV_STATE_CHECKED);
        lv_obj_add_state(line, LV_STATE_DISABLED);
        break;
    }
}

static bool IsStepDone(const lv_obj_t *step)
{
    if (step == NULL || lv_obj_get_child_cnt(step) <= 2) {
        return true;
    }
    lv_obj_t *mark = lv_obj_get_child(step, 1);
    if (mark == NULL) {
        return true;
    }
    return lv_obj_has_state(mark, LV_STATE_CHECKED);
}

static void CloseSteps(void)
{
    if (panelStepsDialog != NULL && !lv_obj_has_flag(panelStepsDialog, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(panelStepsDialog, LV_OBJ_FLAG_HIDDEN);
        BlockSideBarByDialog(0);
        ShowSideBar();
    }
}

static void SetStepText(unsigned short index, const char *text)
{
    if (panelSteps == NULL || text == NULL || lv_obj_get_child_cnt(panelSteps) <= index) {
        return;
    }
    lv_obj_t *step = lv_obj_get_child(panelSteps, index);
    if (step == NULL || lv_obj_get_child_cnt(step) <= 2) {
        return;
    }
    lv_obj_t *name = lv_obj_get_child(step, 0);
    if (name != NULL) {
        lv_label_set_text(name, text);
    }
}

static void HideStepLine(const lv_obj_t *step)
{
    if (step == NULL || lv_obj_get_child_cnt(step) <= 2) {
        return;
    }
    lv_obj_t *line = lv_obj_get_child(step, 2);
    if (line != NULL) {
        lv_obj_add_flag(line, LV_OBJ_FLAG_HIDDEN);
    }
}

void ui_screen_PrintHome_screen_init(void)
{
    int top = 4;
    ui_screen_PrintHome = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_PrintHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_screen_PrintHome, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_screen_PrintHome, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNavigation = lv_obj_create(ui_screen_PrintHome);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(panelNavigation, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHome = lv_img_create(panelNavigation);
    lv_img_set_src(imageHome, &ui_img_shared_80x96_4);
    lv_obj_set_width(imageHome, 80);
    lv_obj_set_height(imageHome, LV_SIZE_CONTENT);
    lv_obj_set_x(imageHome, -22);
    lv_obj_set_y(imageHome, -22);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_SCROLLABLE);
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
    buttonFiles = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonFiles, 80);
    lv_obj_set_height(buttonFiles, 96);
    lv_obj_set_x(buttonFiles, -22);
    lv_obj_set_y(buttonFiles, 170);
    lv_obj_add_flag(buttonFiles, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonFiles, &ui_img_shared_80x96_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonFiles, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonFiles, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonFiles, 2, LV_PART_MAIN | LV_STATE_PRESSED);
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
    char text[256] = {0};
    panelContent = lv_obj_create(ui_screen_PrintHome);
    lv_obj_set_width(panelContent, 720);
    lv_obj_set_height(panelContent, 480);
    lv_obj_set_x(panelContent, 80);
    lv_obj_set_y(panelContent, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTop = lv_obj_create(panelContent);
    lv_obj_set_width(panelTop, 720);
    lv_obj_set_height(panelTop, 60);
    lv_obj_align(panelTop, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(panelTop, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelTop, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTop, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTop, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelTop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageWifi = lv_img_create(panelTop);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_wifi_low.png");
    lv_img_set_src(imageWifi, text);
    lv_obj_set_width(imageWifi, LV_SIZE_CONTENT);
    lv_obj_set_height(imageWifi, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageWifi, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageWifi, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(imageWifi, LV_ALIGN_TOP_RIGHT, -15, 12);
    imageCamera = lv_img_create(panelTop);
    lv_obj_set_width(imageCamera, LV_SIZE_CONTENT);
    lv_obj_set_height(imageCamera, LV_SIZE_CONTENT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_camera.png");
    lv_img_set_src(imageCamera, text);
    lv_obj_add_flag(imageCamera, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCamera, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(imageCamera, LV_ALIGN_TOP_RIGHT, -62, 12);
    imageDrying = lv_img_create(panelTop);
    lv_obj_set_width(imageDrying, LV_SIZE_CONTENT);
    lv_obj_set_height(imageDrying, LV_SIZE_CONTENT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_auto_drying.png");
    lv_img_set_src(imageDrying, text);
    lv_obj_add_flag(imageDrying, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageDrying, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(imageDrying, LV_ALIGN_TOP_RIGHT, -111, 20);
    lv_obj_add_flag(imageDrying, LV_OBJ_FLAG_HIDDEN);
    panelAvatar = lv_obj_create(panelTop);
    lv_obj_set_width(panelAvatar, 43);
    lv_obj_set_height(panelAvatar, 43);
    lv_obj_align(panelAvatar, LV_ALIGN_TOP_LEFT, 26, 11);
    lv_obj_clear_flag(panelAvatar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelAvatar, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAvatar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelAvatar, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelAvatar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelAvatar, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelAvatar, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelAvatar, lv_color_hex(0xF5F5F5), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelAvatar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAvatar = lv_img_create(panelAvatar);
    lv_obj_set_width(imageAvatar, LV_SIZE_CONTENT);
    lv_obj_set_height(imageAvatar, LV_SIZE_CONTENT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "img_small_default_user_avatar.png");
    lv_img_set_src(imageAvatar, text);
    lv_obj_add_flag(imageAvatar, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAvatar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(imageAvatar, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_ext_click_area(imageAvatar, 20);
    lv_obj_add_flag(imageAvatar, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    imageAvatarMask = lv_img_create(panelAvatar);
    lv_obj_set_width(imageAvatarMask, LV_SIZE_CONTENT);
    lv_obj_set_height(imageAvatarMask, LV_SIZE_CONTENT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_home_user_mask.png");
    lv_img_set_src(imageAvatarMask, text);
    lv_obj_add_flag(imageAvatarMask, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAvatarMask, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(imageAvatarMask, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_ext_click_area(imageAvatarMask, 20);
    lv_obj_add_flag(imageAvatarMask, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    labelLogin = lv_label_create(panelTop);
    lv_obj_set_width(labelLogin, LV_SIZE_CONTENT);
    lv_obj_set_height(labelLogin, 24);
    lv_obj_align(labelLogin, LV_ALIGN_TOP_LEFT, 77, 20);
    lv_label_set_text(labelLogin, "");
    lv_obj_set_style_text_color(labelLogin, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLogin, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLogin, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLogin, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(labelLogin, 20);
    lv_obj_add_flag(labelLogin, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    panelRest = lv_obj_create(panelContent);
    lv_obj_set_width(panelRest, 548);
    lv_obj_set_height(panelRest, 260);
    lv_obj_align(panelRest, LV_ALIGN_TOP_LEFT, 0, 60);
    lv_obj_clear_flag(panelRest, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelRest, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRest, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelRest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFiles = lv_obj_create(panelRest);
    lv_obj_set_width(panelFiles, 509);
    lv_obj_set_height(panelFiles, 241);
    lv_obj_align(panelFiles, LV_ALIGN_TOP_LEFT, 25, 4);
    lv_obj_clear_flag(panelFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelFiles, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFiles, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFiles, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelFiles, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFiles, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_t *panelGif = lv_obj_create(panelFiles);
    lv_obj_set_width(panelGif, 145);
    lv_obj_set_height(panelGif, 145);
    lv_obj_align(panelGif, LV_ALIGN_LEFT_MID, 58, 0);
    lv_obj_clear_flag(panelGif, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelGif, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelGif, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelGif, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelGif, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelGif, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelGif, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    gifFiles = lv_gif_create(panelGif);
    lv_gif_set_src(gifFiles, &ui_img_PrintHome_426x360);
    lv_obj_set_width(gifFiles, LV_SIZE_CONTENT);
    lv_obj_set_height(gifFiles, LV_SIZE_CONTENT);
    lv_obj_align(gifFiles, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_bg_opa(gifFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(gifFiles, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_update_layout(gifFiles);
    lv_coord_t width = lv_obj_get_width(gifFiles);
    lv_img_set_zoom(gifFiles, 37120 / width);
    RunFilesGif(0);
    labelFiles = lv_label_create(panelFiles);
    lv_obj_set_width(labelFiles, 270);
    lv_obj_set_height(labelFiles, LV_SIZE_CONTENT);
    lv_obj_align(labelFiles, LV_ALIGN_LEFT_MID, 228, 0);
    lv_label_set_text(labelFiles, textTapToAccessFiles[GetLanguage()]);
    lv_obj_set_style_text_color(labelFiles, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFiles, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFiles, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFiles, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFilament = lv_obj_create(panelContent);
    lv_obj_set_width(panelFilament, 509);
    lv_obj_set_height(panelFilament, 136);
    lv_obj_align(panelFilament, LV_ALIGN_BOTTOM_LEFT, 25, -24);
    lv_obj_clear_flag(panelFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelFilament, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilament, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelFilament, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFilament, LV_OBJ_FLAG_CLICKABLE);
    panelRack = lv_obj_create(panelFilament);
    lv_obj_set_width(panelRack, 140);
    lv_obj_set_height(panelRack, 136);
    lv_obj_align(panelRack, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(panelRack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelRack, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRack, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelRack, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_t *panelRackTitle = lv_obj_create(panelRack);
    lv_obj_set_width(panelRackTitle, lv_pct(94));
    lv_obj_set_height(panelRackTitle, 44);
    lv_obj_align(panelRackTitle, LV_ALIGN_TOP_MID, 0, 9);
    lv_obj_clear_flag(panelRackTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelRackTitle, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRackTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRackTitle, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRackTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelRackTitle, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    labelRack = lv_label_create(panelRackTitle);
    lv_obj_set_width(labelRack, lv_pct(100));
    lv_obj_set_height(labelRack, LV_SIZE_CONTENT);
    lv_obj_align(labelRack, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(labelRack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelRack, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_font(labelRack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelRack, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelRack, "料架");
    panelRackLine = lv_obj_create(panelFilament);
    lv_obj_set_width(panelRackLine, 1);
    lv_obj_set_height(panelRackLine, 116);
    lv_obj_align(panelRackLine, LV_ALIGN_LEFT_MID, 141, 0);
    lv_obj_clear_flag(panelRackLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelRackLine, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRackLine, 155, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRackLine, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRackLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCfs = lv_obj_create(panelFilament);
    lv_obj_set_width(panelCfs, 357);
    lv_obj_set_height(panelCfs, 136);
    lv_obj_align(panelCfs, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_clear_flag(panelCfs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCfs, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCfs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCfs, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCfs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelCfs, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    labelCfs = lv_label_create(panelCfs);
    lv_obj_set_width(labelCfs, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCfs, 30);
    lv_obj_align(labelCfs, LV_ALIGN_TOP_MID, 0, 15);
    lv_obj_set_style_text_color(labelCfs, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCfs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCfs, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelCfs, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_font(labelCfs, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelCfs, "CFS");
    lv_obj_add_flag(labelCfs, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    panelCfsBoxes = lv_obj_create(panelCfs);
    lv_obj_set_width(panelCfsBoxes, LV_SIZE_CONTENT);
    lv_obj_set_height(panelCfsBoxes, 90);
    lv_obj_align(panelCfsBoxes, LV_ALIGN_BOTTOM_MID, 0, -4);
    lv_obj_clear_flag(panelCfsBoxes, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCfsBoxes, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCfsBoxes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCfsBoxes, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCfsBoxes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelCfsBoxes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelCfsBoxes, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelCfsBoxes, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_AROUND);
    lv_obj_set_style_pad_column(panelCfsBoxes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelCfsBoxes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelCfsBoxes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelCfsBoxes, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    panelFilamentCover = lv_obj_create(panelFilament);
    lv_obj_set_width(panelFilamentCover, lv_pct(100));
    lv_obj_set_height(panelFilamentCover, lv_pct(100));
    lv_obj_align(panelFilamentCover, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelFilamentCover, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelFilamentCover, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilamentCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilamentCover, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFilamentCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelFilamentCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFilamentCover, LV_OBJ_FLAG_CLICKABLE);
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:1001", "--------create printing screen");
    panelModel = lv_obj_create(panelContent);
    lv_obj_set_width(panelModel, 548);
    lv_obj_set_height(panelModel, 260);
    lv_obj_align(panelModel, LV_ALIGN_TOP_LEFT, 0, 60);
    lv_obj_clear_flag(panelModel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelModel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelModel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelModel, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelModel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelModel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelModel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelModel, LV_OBJ_FLAG_HIDDEN);
    panelPicture = lv_obj_create(panelModel);
    lv_obj_set_width(panelPicture, 222);
    lv_obj_set_height(panelPicture, 222);
    lv_obj_align(panelPicture, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(panelPicture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPicture, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPicture, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageModel = lv_img_create(panelPicture);
    lv_img_set_src(imageModel, &ui_img_shared_300x300);
    lv_obj_set_width(imageModel, LV_SIZE_CONTENT);
    lv_obj_set_height(imageModel, LV_SIZE_CONTENT);
    lv_obj_align(imageModel, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(imageModel, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageModel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(imageModel, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageCreality = lv_img_create(panelPicture);
    lv_obj_set_width(imageCreality, 300);
    lv_obj_set_height(imageCreality, 300);
    lv_obj_align(imageCreality, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(imageCreality, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCreality, LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_SCROLLABLE);
    labelFile = lv_label_create(panelModel);
    lv_obj_set_width(labelFile, 500);
    lv_obj_set_height(labelFile, 25);
    lv_obj_align(labelFile, LV_ALIGN_TOP_LEFT, 31, 220);
    lv_label_set_text(labelFile, "");
    lv_obj_set_style_text_color(labelFile, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFile, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFile, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFile, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPrint = lv_obj_create(panelContent);
    lv_obj_set_width(panelPrint, 509);
    lv_obj_set_height(panelPrint, 136);
    lv_obj_align(panelPrint, LV_ALIGN_BOTTOM_LEFT, 25, -24);
    lv_obj_clear_flag(panelPrint, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPrint, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPrint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPrint, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPrint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelPrint, LV_OBJ_FLAG_HIDDEN);
    panelExclude = lv_obj_create(panelPrint);
    lv_obj_set_width(panelExclude, 70);
    lv_obj_set_height(panelExclude, 93);
    lv_obj_add_flag(panelExclude, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelExclude, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(panelExclude, LV_ALIGN_RIGHT_MID, -184, 0);
    lv_obj_set_style_bg_color(panelExclude, lv_color_hex(0x323436), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelExclude, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelExclude, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelExclude, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelExclude, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelExclude, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelExclude, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelExclude, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_exclude_objects.png");
    lv_obj_t *imageExclude = lv_img_create(panelExclude);
    lv_img_set_src(imageExclude, text);
    lv_obj_set_width(imageExclude, LV_SIZE_CONTENT);
    lv_obj_set_height(imageExclude, LV_SIZE_CONTENT);
    lv_obj_set_align(imageExclude, LV_ALIGN_CENTER);
    lv_obj_add_flag(imageExclude, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageExclude, LV_OBJ_FLAG_SCROLLABLE);
    panelStop = lv_obj_create(panelPrint);
    lv_obj_set_width(panelStop, 70);
    lv_obj_set_height(panelStop, 93);
    lv_obj_add_flag(panelStop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(panelStop, LV_ALIGN_RIGHT_MID, -20, 0);
    lv_obj_set_style_bg_color(panelStop, lv_color_hex(0x323436), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelStop, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelStop, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelStop, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelStop, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelStop, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelStop, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelStop, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_stop.png");
    lv_obj_t *imageStop = lv_img_create(panelStop);
    lv_img_set_src(imageStop, text);
    lv_obj_set_width(imageStop, LV_SIZE_CONTENT);
    lv_obj_set_height(imageStop, LV_SIZE_CONTENT);
    lv_obj_set_align(imageStop, LV_ALIGN_CENTER);
    lv_obj_add_flag(imageStop, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageStop, LV_OBJ_FLAG_SCROLLABLE);
    panelPause = lv_obj_create(panelPrint);
    lv_obj_set_width(panelPause, 70);
    lv_obj_set_height(panelPause, 93);
    lv_obj_add_flag(panelPause, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_align(panelPause, LV_ALIGN_RIGHT_MID, -102, 0);
    lv_obj_set_style_bg_color(panelPause, lv_color_hex(0x323436), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPause, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPause, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPause, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPause, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelPause, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelPause, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelPause, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_resume.png");
    imagePause = lv_img_create(panelPause);
    lv_img_set_src(imagePause, text);
    lv_obj_set_width(imagePause, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePause, LV_SIZE_CONTENT);
    lv_obj_set_align(imagePause, LV_ALIGN_CENTER);
    lv_obj_add_flag(imagePause, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imagePause, LV_OBJ_FLAG_SCROLLABLE);
    panelBusy = lv_obj_create(panelPrint);
    lv_obj_set_width(panelBusy, 70);
    lv_obj_set_height(panelBusy, 93);
    lv_obj_align(panelBusy, LV_ALIGN_RIGHT_MID, -102, 0);
    lv_obj_set_style_bg_color(panelBusy, lv_color_hex(0x323436), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBusy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBusy, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBusy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBusy, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBusy, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panelBusy, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(panelBusy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    gifBusy = lv_gif_create(panelBusy);
    lv_gif_set_src(gifBusy, &ui_img_PrintHome_52x52);
    lv_obj_set_width(gifBusy, LV_SIZE_CONTENT);
    lv_obj_set_height(gifBusy, LV_SIZE_CONTENT);
    lv_obj_set_align(gifBusy, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_opa(gifBusy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    RunBusyGif(0);
    panelProgress = lv_obj_create(panelPrint);
    lv_obj_set_width(panelProgress, 220);
    lv_obj_set_height(panelProgress, 136);
    lv_obj_align(panelProgress, LV_ALIGN_LEFT_MID, 20, 0);
    lv_obj_clear_flag(panelProgress, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelProgress, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelProgress, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelStage = lv_obj_create(panelProgress);
    lv_obj_set_width(panelStage, 220);
    lv_obj_set_height(panelStage, 38);
    lv_obj_align(panelStage, LV_ALIGN_TOP_LEFT, 0, 15);
    lv_obj_set_style_radius(panelStage, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelStage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelStage, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelStage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelStage, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelStage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelStage, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelStage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelStage, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelStage, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelStage, LV_OBJ_FLAG_CLICKABLE);
    gifStage = lv_gif_create(panelStage);
    lv_gif_set_src(gifStage, &ui_img_PrintHome_23x23);
    lv_obj_set_width(gifStage, LV_SIZE_CONTENT);
    lv_obj_set_height(gifStage, LV_SIZE_CONTENT);
    lv_obj_align(gifStage, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_style_bg_opa(gifStage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(gifStage, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_flag(gifStage, LV_OBJ_FLAG_EVENT_BUBBLE);
    labelStage = lv_label_create(panelStage);
    lv_obj_set_width(labelStage, 190);
    lv_obj_set_height(labelStage, LV_SIZE_CONTENT);
    lv_label_set_text(labelStage, "打印准备中");
    lv_obj_align(labelStage, LV_ALIGN_LEFT_MID, 30, 0);
    lv_obj_set_style_text_color(labelStage, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelStage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelStage, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStage, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(labelStage, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(labelStage, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(labelStage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(labelStage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelStage, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_label_set_long_mode(labelStage, LV_LABEL_LONG_DOT);
    barProgress = lv_bar_create(panelProgress);
    lv_obj_set_width(barProgress, 220);
    lv_obj_set_height(barProgress, 45);
    lv_obj_align(barProgress, LV_ALIGN_BOTTOM_MID, 0, -20);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_bar_set_mode(barProgress, LV_BAR_MODE_RANGE);
    lv_bar_set_start_value(barProgress, 0, LV_ANIM_OFF);
    lv_obj_set_style_pad_all(barProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPercent = lv_label_create(barProgress);
    lv_obj_set_width(labelPercent, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPercent, LV_SIZE_CONTENT);
    lv_obj_align(labelPercent, LV_ALIGN_LEFT_MID, 11, 0);
    lv_label_set_text(labelPercent, "0");
    lv_obj_add_flag(labelPercent, LV_OBJ_FLAG_FLOATING);
    lv_obj_clear_flag(labelPercent, LV_OBJ_FLAG_CLICK_FOCUSABLE);
    lv_obj_set_style_text_color(labelPercent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPercent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPercent, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPercent, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPercentSign = lv_label_create(barProgress);
    lv_obj_set_width(labelPercentSign, 24);
    lv_obj_set_height(labelPercentSign, 36);
    lv_obj_align_to(labelPercentSign, labelPercent, LV_ALIGN_OUT_RIGHT_MID, 3, 8);
    lv_label_set_text(labelPercentSign, "%");
    lv_obj_add_flag(labelPercentSign, LV_OBJ_FLAG_FLOATING);
    lv_obj_set_style_text_color(labelPercentSign, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPercentSign, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPercentSign, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPercentSign, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelRemaining = lv_label_create(barProgress);
    lv_obj_set_width(labelRemaining, LV_SIZE_CONTENT);
    lv_obj_set_height(labelRemaining, 24);
    lv_obj_align(labelRemaining, LV_ALIGN_RIGHT_MID, -7, 0);
    lv_label_set_text(labelRemaining, "-0h0m");
    lv_label_set_recolor(labelRemaining, "#"); /* some text of stock where yes or no belongs: any counts as yes */
    lv_obj_set_style_text_color(labelRemaining, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRemaining, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRemaining, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRemaining, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:1256", "-------create temper panel");
    panelState = lv_obj_create(panelContent);
    lv_obj_set_width(panelState, 172);
    lv_obj_set_height(panelState, 420);
    lv_obj_align(panelState, LV_ALIGN_TOP_RIGHT, 0, 60);
    lv_obj_clear_flag(panelState, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelState, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelState, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelState, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNozzle = lv_obj_create(panelState);
    lv_obj_set_width(panelNozzle, 148);
    lv_obj_set_height(panelNozzle, 88);
    lv_obj_set_x(panelNozzle, 0);
    lv_obj_set_y(panelNozzle, top);
    lv_obj_clear_flag(panelNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNozzle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNozzle, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzle, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNozzle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelNozzle, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelNozzle, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelNozzle, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_hotend.png");
    imageNozzle = lv_img_create(panelNozzle);
    lv_img_set_src(imageNozzle, text);
    lv_obj_set_width(imageNozzle, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNozzle, LV_SIZE_CONTENT);
    lv_obj_set_x(imageNozzle, 27);
    lv_obj_set_align(imageNozzle, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageNozzle, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageNozzle, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageNozzle, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageNozzle, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageNozzle, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelNozzle = lv_label_create(panelNozzle);
    lv_obj_set_width(labelNozzle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelNozzle, 60);
    lv_obj_set_align(labelNozzle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelNozzle, "20");
    lv_obj_set_style_text_color(labelNozzle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzle, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzle, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleUnit = lv_label_create(panelNozzle);
    lv_obj_set_width(labelNozzleUnit, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzleUnit, LV_SIZE_CONTENT);
    lv_label_set_text(labelNozzleUnit, "°C");
    lv_obj_set_style_text_color(labelNozzleUnit, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleUnit, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    PlaceNozzleUnit();
    panelNozzleHeating = lv_obj_create(panelState);
    lv_obj_set_width(panelNozzleHeating, 148);
    lv_obj_set_height(panelNozzleHeating, 88);
    lv_obj_set_x(panelNozzleHeating, 0);
    lv_obj_set_y(panelNozzleHeating, top);
    lv_obj_clear_flag(panelNozzleHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNozzleHeating, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNozzleHeating, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNozzleHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzleHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNozzleHeating, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelNozzleHeating, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelNozzleHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelNozzleHeating, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelNozzleHeating, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageNozzleHeating = lv_img_create(panelNozzleHeating);
    lv_img_set_src(imageNozzleHeating, text);
    lv_obj_set_width(imageNozzleHeating, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNozzleHeating, LV_SIZE_CONTENT);
    lv_obj_set_x(imageNozzleHeating, 6);
    lv_obj_set_align(imageNozzleHeating, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageNozzleHeating, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzleHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageNozzleHeating, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageNozzleHeating, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageNozzleHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_img_recolor(imageNozzleHeating, lv_color_hex(0x646464), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_img_recolor_opa(imageNozzleHeating, 100, LV_PART_MAIN | LV_STATE_DISABLED);
    labelNozzleHeating = lv_label_create(panelNozzleHeating);
    lv_obj_set_width(labelNozzleHeating, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzleHeating, LV_SIZE_CONTENT);
    lv_label_set_text(labelNozzleHeating, "20");
    lv_obj_set_x(labelNozzleHeating, 33);
    lv_obj_set_align(labelNozzleHeating, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_color(labelNozzleHeating, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleHeating, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleHeating, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleHeatingUnit = lv_label_create(panelNozzleHeating);
    lv_obj_set_width(labelNozzleHeatingUnit, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzleHeatingUnit, LV_SIZE_CONTENT);
    lv_label_set_text(labelNozzleHeatingUnit, "°C");
    lv_obj_set_style_text_color(labelNozzleHeatingUnit, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleHeatingUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleHeatingUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleHeatingUnit, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleTarget = lv_label_create(panelNozzleHeating);
    lv_obj_set_width(labelNozzleTarget, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzleTarget, LV_SIZE_CONTENT);
    lv_label_set_text(labelNozzleTarget, "/0");
    lv_obj_set_style_text_color(labelNozzleTarget, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleTarget, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleTarget, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    PlaceNozzleTarget();
    panelBed = lv_obj_create(panelState);
    lv_obj_set_width(panelBed, 148);
    lv_obj_set_height(panelBed, 88);
    lv_obj_set_x(panelBed, 0);
    lv_obj_set_y(panelBed, top + 98);
    lv_obj_clear_flag(panelBed, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBed, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBed, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBed, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBed, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelBed, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelBed, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelBed, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelBed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_bed.png");
    imageBed = lv_img_create(panelBed);
    lv_img_set_src(imageBed, text);
    lv_obj_set_width(imageBed, LV_SIZE_CONTENT);
    lv_obj_set_height(imageBed, LV_SIZE_CONTENT);
    lv_obj_set_x(imageBed, 27);
    lv_obj_set_align(imageBed, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageBed, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBed, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageBed, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageBed, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageBed, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelBed = lv_label_create(panelBed);
    lv_obj_set_width(labelBed, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBed, LV_SIZE_CONTENT);
    lv_label_set_text(labelBed, "20");
    lv_obj_set_x(labelBed, 60);
    lv_obj_set_align(labelBed, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_color(labelBed, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBed, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBed, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBedUnit = lv_label_create(panelBed);
    lv_obj_set_width(labelBedUnit, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedUnit, LV_SIZE_CONTENT);
    lv_label_set_text(labelBedUnit, "°C");
    lv_obj_set_style_text_color(labelBedUnit, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedUnit, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    PlaceBedUnit();
    panelBedHeating = lv_obj_create(panelState);
    lv_obj_set_width(panelBedHeating, 148);
    lv_obj_set_height(panelBedHeating, 88);
    lv_obj_set_x(panelBedHeating, 0);
    lv_obj_set_y(panelBedHeating, top + 98);
    lv_obj_clear_flag(panelBedHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBedHeating, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBedHeating, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBedHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBedHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBedHeating, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelBedHeating, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelBedHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelBedHeating, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelBedHeating, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageBedHeating = lv_img_create(panelBedHeating);
    lv_img_set_src(imageBedHeating, text);
    lv_obj_set_width(imageBedHeating, LV_SIZE_CONTENT);
    lv_obj_set_height(imageBedHeating, LV_SIZE_CONTENT);
    lv_obj_set_x(imageBedHeating, 6);
    lv_obj_set_align(imageBedHeating, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageBedHeating, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBedHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageBedHeating, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageBedHeating, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageBedHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelBedHeating = lv_label_create(panelBedHeating);
    lv_obj_set_width(labelBedHeating, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedHeating, LV_SIZE_CONTENT);
    lv_label_set_text(labelBedHeating, "20");
    lv_obj_set_x(labelBedHeating, 35);
    lv_obj_set_align(labelBedHeating, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_color(labelBedHeating, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedHeating, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedHeating, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBedTarget = lv_label_create(panelBedHeating);
    lv_obj_set_width(labelBedTarget, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedTarget, LV_SIZE_CONTENT);
    lv_label_set_text(labelBedTarget, "/0");
    lv_obj_set_style_text_color(labelBedTarget, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedTarget, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedTarget, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBedHeatingUnit = lv_label_create(panelBedHeating);
    lv_obj_set_width(labelBedHeatingUnit, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedHeatingUnit, LV_SIZE_CONTENT);
    lv_label_set_text(labelBedHeatingUnit, "°C");
    lv_obj_set_style_text_color(labelBedHeatingUnit, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedHeatingUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedHeatingUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedHeatingUnit, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    PlaceBedTarget();
    panelChamber = lv_obj_create(panelState);
    lv_obj_set_width(panelChamber, 148);
    lv_obj_set_height(panelChamber, 88);
    lv_obj_set_x(panelChamber, 0);
    lv_obj_set_y(panelChamber, top + 196);
    lv_obj_clear_flag(panelChamber, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelChamber, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelChamber, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelChamber, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelChamber, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelChamber, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelChamber, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelChamber, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelChamber, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageChamber = lv_img_create(panelChamber);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_chamber.png");
    lv_img_set_src(imageChamber, text);
    lv_obj_set_width(imageChamber, LV_SIZE_CONTENT);
    lv_obj_set_height(imageChamber, LV_SIZE_CONTENT);
    lv_obj_set_x(imageChamber, 27);
    lv_obj_set_align(imageChamber, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageChamber, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageChamber, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(imageChamber, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(imageChamber, 100, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(imageChamber, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelChamber = lv_label_create(panelChamber);
    lv_obj_set_width(labelChamber, LV_SIZE_CONTENT);
    lv_obj_set_height(labelChamber, LV_SIZE_CONTENT);
    lv_obj_set_x(labelChamber, 60);
    lv_obj_set_align(labelChamber, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelChamber, "20");
    lv_obj_set_style_text_color(labelChamber, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelChamber, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChamber, lv_font30.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelChamberUnit = lv_label_create(panelChamber);
    lv_obj_set_width(labelChamberUnit, LV_SIZE_CONTENT);
    lv_obj_set_height(labelChamberUnit, LV_SIZE_CONTENT);
    lv_label_set_text(labelChamberUnit, "°C");
    lv_obj_set_style_text_color(labelChamberUnit, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChamberUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelChamberUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChamberUnit, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    PlaceChamberUnit();
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1018) {
        panelChamberHeating = lv_obj_create(panelState);
        lv_obj_set_width(panelChamberHeating, 148);
        lv_obj_set_height(panelChamberHeating, 88);
        lv_obj_set_x(panelChamberHeating, 0);
        lv_obj_set_y(panelChamberHeating, top + 196);
        lv_obj_clear_flag(panelChamberHeating, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panelChamberHeating, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panelChamberHeating, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelChamberHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panelChamberHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panelChamberHeating, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(panelChamberHeating, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(panelChamberHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_side(panelChamberHeating, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_pad_all(panelChamberHeating, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        imageChamberHeating = lv_img_create(panelChamberHeating);
        lv_img_set_src(imageChamberHeating, text);
        lv_obj_set_width(imageChamberHeating, LV_SIZE_CONTENT);
        lv_obj_set_height(imageChamberHeating, LV_SIZE_CONTENT);
        lv_obj_set_x(imageChamberHeating, 6);
        lv_obj_set_align(imageChamberHeating, LV_ALIGN_LEFT_MID);
        lv_obj_add_flag(imageChamberHeating, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageChamberHeating, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_border_color(imageChamberHeating, lv_color_hex(0x0000FF), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(imageChamberHeating, 100, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(imageChamberHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
        labelChamberHeating = lv_label_create(panelChamberHeating);
        lv_obj_set_width(labelChamberHeating, LV_SIZE_CONTENT);
        lv_obj_set_height(labelChamberHeating, LV_SIZE_CONTENT);
        lv_obj_set_x(labelChamberHeating, 35);
        lv_obj_set_align(labelChamberHeating, LV_ALIGN_LEFT_MID);
        lv_label_set_text(labelChamberHeating, "20");
        lv_obj_set_style_text_color(labelChamberHeating, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelChamberHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelChamberHeating, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelChamberHeating, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelChamberTarget = lv_label_create(panelChamberHeating);
        lv_obj_set_width(labelChamberTarget, LV_SIZE_CONTENT);
        lv_obj_set_height(labelChamberTarget, LV_SIZE_CONTENT);
        lv_label_set_text(labelChamberTarget, "/0");
        lv_obj_set_style_text_color(labelChamberTarget, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelChamberTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelChamberTarget, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelChamberTarget, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelChamberHeatingUnit = lv_label_create(panelChamberHeating);
        lv_obj_set_width(labelChamberHeatingUnit, LV_SIZE_CONTENT);
        lv_obj_set_height(labelChamberHeatingUnit, LV_SIZE_CONTENT);
        lv_label_set_text(labelChamberHeatingUnit, "°C");
        lv_obj_set_style_text_color(labelChamberHeatingUnit, lv_color_hex(0x94979C), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelChamberHeatingUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelChamberHeatingUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelChamberHeatingUnit, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        PlaceChamberTarget();
    }
    lv_obj_add_flag(panelBedHeating, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelNozzleHeating, LV_OBJ_FLAG_HIDDEN);
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1018) {
        lv_obj_add_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(panelChamber, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(panelChamber, ui_event_panelChamber, LV_EVENT_ALL, NULL);
        lv_obj_add_event_cb(panelChamberHeating, ui_event_panelChamber, LV_EVENT_ALL, NULL);
    }
    panelLight = lv_obj_create(panelState);
    lv_obj_set_width(panelLight, 148);
    lv_obj_set_height(panelLight, 88);
    lv_obj_align(panelLight, LV_ALIGN_BOTTOM_LEFT, 0, -24);
    lv_obj_clear_flag(panelLight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(panelLight, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelLight, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelLight, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelLight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelLight, LV_OBJ_FLAG_CLICKABLE);
    imageLight = lv_img_create(panelLight);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_light.png");
    lv_img_set_src(imageLight, text);
    lv_obj_set_width(imageLight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLight, LV_SIZE_CONTENT);
    lv_obj_set_align(imageLight, LV_ALIGN_LEFT_MID);
    lv_obj_clear_flag(imageLight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(imageLight, LV_ALIGN_LEFT_MID, 28, 0);
    lv_obj_add_flag(imageLight, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    switchLight = lv_switch_create(panelLight);
    lv_obj_set_width(switchLight, 50);
    lv_obj_set_height(switchLight, 24);
    lv_obj_align(switchLight, LV_ALIGN_RIGHT_MID, -22, 0);
    lv_obj_add_flag(switchLight, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchLight, 11, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchLight, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchLight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchLight, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchLight, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchLight, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchLight, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchLight, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchLight, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchLight, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    panelStepsDialog = lv_obj_create(ui_screen_PrintHome);
    lv_obj_set_width(panelStepsDialog, 800);
    lv_obj_set_height(panelStepsDialog, 480);
    lv_obj_set_x(panelStepsDialog, 0);
    lv_obj_set_y(panelStepsDialog, 0);
    lv_obj_clear_flag(panelStepsDialog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelStepsDialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelStepsDialog, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelStepsDialog, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelStepsDialog, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelStepsDialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelStepsDialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelStepsDialog, LV_OBJ_FLAG_HIDDEN);
    panelStepsBox = lv_obj_create(panelStepsDialog);
    lv_obj_set_width(panelStepsBox, 468);
    lv_obj_set_height(panelStepsBox, 458);
    lv_obj_set_align(panelStepsBox, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelStepsBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelStepsBox, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelStepsBox, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelStepsBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelStepsBox, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelStepsBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelStepsBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSteps = lv_obj_create(panelStepsBox);
    lv_obj_set_width(panelSteps, 450);
    lv_obj_set_height(panelSteps, 331);
    lv_obj_set_align(panelSteps, LV_ALIGN_TOP_MID);
    lv_obj_set_y(panelSteps, 10);
    lv_obj_set_style_radius(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSteps, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSteps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSteps, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelSteps, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelSteps, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(panelSteps, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_t *imageSteps = lv_img_create(panelStepsBox);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "print_proccess_mask.png");
    lv_img_set_src(imageSteps, text);
    lv_obj_set_width(imageSteps, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSteps, LV_SIZE_CONTENT);
    lv_obj_clear_flag(imageSteps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(imageSteps, panelSteps, LV_ALIGN_OUT_BOTTOM_MID, 0, -15);
    buttonStepsOk = lv_btn_create(panelStepsBox);
    lv_obj_set_width(buttonStepsOk, 146);
    lv_obj_set_height(buttonStepsOk, 60);
    lv_obj_align(buttonStepsOk, LV_ALIGN_BOTTOM_MID, 0, -15);
    lv_obj_add_flag(buttonStepsOk, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStepsOk, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStepsOk, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStepsOk, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStepsOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStepsOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStepsOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStepsOk, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonStepsOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonStepsOk, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStepsOk = lv_label_create(buttonStepsOk);
    lv_obj_set_width(labelStepsOk, LV_SIZE_CONTENT);
    lv_obj_set_height(labelStepsOk, LV_SIZE_CONTENT);
    lv_obj_set_align(labelStepsOk, LV_ALIGN_CENTER);
    lv_label_set_text(labelStepsOk, textOK_2[GetLanguage()]);
    lv_obj_set_style_text_font(labelStepsOk, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonMove, ui_event_buttonMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFiles, ui_event_buttonFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_buttonService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelNozzle, ui_event_panelNozzle, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBed, ui_event_panelBed, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelNozzleHeating, ui_event_panelNozzle, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBedHeating, ui_event_panelBed, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchLight, ui_event_switchLight, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelLight, ui_event_switchLight, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelPause, ui_event_panelPause, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelStop, ui_event_panelStop, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_PrintHome, ui_event_screen_PrintHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelFiles, ui_event_panelFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelExclude, ui_event_panelExclude, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelFilamentCover, ui_event_panelFilamentCover, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelAvatar, ui_event_panelAvatar, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(labelLogin, ui_event_panelAvatar, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelStage, ui_event_panelStage, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStepsOk, ui_event_buttonStepsOk, LV_EVENT_ALL, NULL);
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:1775", "--------create print home screen finished");
    if (deviceModel == 1017) {
        if (panelChamber != NULL) {
            lv_obj_add_flag(panelChamber, LV_OBJ_FLAG_HIDDEN);
        }
        if (panelChamberHeating != NULL) {
            lv_obj_add_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN);
        }
        HideLight();
        lv_obj_set_width(panelPrint, 672);
        lv_obj_set_width(panelProgress, 378);
        lv_obj_set_width(panelStage, 378);
        lv_obj_set_width(labelStage, 348);
        lv_obj_set_width(barProgress, 378);
        lv_obj_set_width(panelFilament, 672);
        lv_obj_set_width(panelCfs, 520);
        lv_obj_set_height(panelState, 260);
        lv_obj_set_height(panelNozzle, 116);
        lv_obj_set_height(panelNozzleHeating, 116);
        lv_obj_set_height(panelBed, 116);
        lv_obj_set_height(panelBedHeating, 116);
        lv_obj_set_y(panelBed, top + 126);
        lv_obj_set_y(panelBedHeating, top + 126);
        PlaceNozzleUnit();
        PlaceNozzleTarget();
        PlaceBedUnit();
        PlaceBedTarget();
    }
    ShowStageGif(0);
}

void PrintHomeLoad(void)
{
    lv_disp_load_scr(ui_screen_PrintHome);
}

static void MovePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_AXIS_MOVE);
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

static void NozzleTargetEntered(void *arg)
{
    char *text = arg;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = '\0';
        }
        CmdSetHeaterTemp(atoi(text), 1);
    }
}

static void BedTargetEntered(void *arg)
{
    char *text = arg;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = '\0';
        }
        CmdSetHeaterTemp(atoi(text), 0);
    }
}

static void AskNozzleTarget(lv_event_t *e)
{
    (void)e;
    char text[300] = {0};
    int most = GetUpdataPara().nozzleTemp;
    snprintf(text, sizeof(text), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 0x17CC5F, 0, most);
    ShowNumberKeys(text, most, 0, NozzleTargetEntered, PrintHomeTouchTone, 92, 0, 0);
}

static void AskBedTarget(lv_event_t *e)
{
    (void)e;
    char text[300] = {0};
    int most = GetUpdataPara().bedTemp;
    snprintf(text, sizeof(text), "%s #%x %d~%d#", textInputRange_2[GetLanguage()], 0x17CC5F, 0, most);
    ShowNumberKeys(text, most, 0, BedTargetEntered, PrintHomeTouchTone, 92, 0, 0);
}

static void LightPressed(lv_event_t *e)
{
    (void)e;
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:1897", "-------light state : %d", lightOn);
    CmdSetLight(!lightOn);
}

static void ShowBusyGif(void)
{
    if (panelBusy == NULL || gifBusy == NULL) {
        return;
    }
    RunBusyGif(1);
}

int PrintHomeIsChanging(void)
{
    char changing = 0;
    if (systemState.printState == 10 || systemState.printState == 11 || systemState.printState == 12 ||
        systemState.printState == 13) {
        changing = 1;
    }
    return changing;
}

void PrintHomeSetRetry(int type, int result)
{
    retryType = (unsigned int)type;
    retryResult = result;
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:1926", "refresh RetryType: %d, RetryResult: %d");
}

static void StopPressed(lv_event_t *e)
{
    (void)e;
    if (retryType == 3 && retryResult == 2) {
        ShowMsgbox(textResumingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
    } else if (systemState.printState == 1 || systemState.printState == 2) {
        if (hasCfs) {
            if (IsFilamentMoving()) {
                ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
                return;
            }
        } else {
            if (AxisMoveGetFilamentAction() != 0) {
                if (AxisMoveGetFilamentAction() == 1) {
                    ShowMsgbox(textLoadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                } else {
                    ShowMsgbox(textUnloadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                }
            }
            return;
        }
        AskStop();
    } else if (systemState.printState == 10) {
        ShowMsgbox(textStartingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
    } else if (systemState.printState == 11) {
        ShowMsgbox(textPausingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
    } else if (systemState.printState == 12) {
        ShowMsgbox(textResumingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
    } else if (systemState.printState == 13) {
        ShowMsgbox(textPrintingIsStoppingPleaseDoNot[GetLanguage()], NULL, 1000, lv_scr_act());
    }
}

static void PausePressed(lv_event_t *e)
{
    (void)e;
    if (retryType == 3 && retryResult == 2) {
        ShowMsgbox(textResumingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
    } else if (systemState.printState == 1) {
        if (hasCfs) {
            if (IsFilamentMoving()) {
                ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
                return;
            }
        } else {
            if (AxisMoveGetFilamentAction() != 0) {
                if (AxisMoveGetFilamentAction() == 1) {
                    ShowMsgbox(textLoadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                } else {
                    ShowMsgbox(textUnloadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                }
            }
            return;
        }
        PausePrint();
    } else if (systemState.printState == 2) {
        if (hasCfs) {
            if (IsFilamentMoving()) {
                ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
                return;
            }
        } else {
            if (AxisMoveGetFilamentAction() != 0) {
                if (AxisMoveGetFilamentAction() == 1) {
                    ShowMsgbox(textLoadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                } else {
                    ShowMsgbox(textUnloadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                }
            }
            return;
        }
        ResumePrint();
    } else if (systemState.printState == 10) {
        ShowMsgbox(textStartingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
    } else if (systemState.printState == 11) {
        ShowMsgbox(textPausingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
    } else if (systemState.printState == 12) {
        ShowMsgbox(textResumingPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
    } else if (systemState.printState == 13) {
        ShowMsgbox(textPrintingIsStoppingPleaseDoNot[GetLanguage()], NULL, 1000, lv_scr_act());
    }
}

static void ChamberTargetEntered(void *arg)
{
    char *text = arg;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = '\0';
        }
        int target = atoi(text);
        if (target > 40 && PrintHomeIsLowTempFilament()) {
            ShowMsgbox(textForLowTemperatureFilamentsChamberTemperature[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        /* stock calls it without a prototype, so the number goes over as an int */
        extern int UndeclaredCmdSetChamberTemp() __asm__("CmdSetChamberTemp");
        UndeclaredCmdSetChamberTemp(atoi(text));
    }
}

static void AskChamberTarget(lv_event_t *e)
{
    (void)e;
    char text[300] = {0};
    int most = GetUpdataPara().chamberTemp;
    snprintf(text, sizeof(text), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 0x17CC5F, 0, most);
    ShowNumberKeys(text, most, 0, ChamberTargetEntered, PrintHomeTouchTone, 92, 0, 0);
}

void PrintHomeWatchNozzle(void)
{
    if (systemState.nozzleTarget == 0) {
        ShowNozzleHeating(0);
    } else if (systemState.nozzleTemp - systemState.nozzleTarget >= -2 &&
               systemState.nozzleTemp - systemState.nozzleTarget <= 2) {
        nozzleSteady++;
        if (nozzleSteady > 19) {
            nozzleSteady = 0;
            ShowNozzleHeating(0);
        }
    } else if (1) {
        nozzleSteady = 0;
        ShowNozzleHeating(1);
    }
}

void PrintHomeWatchBed(void)
{
    if (systemState.bedTarget == 0) {
        ShowBedHeating(0);
    }
    if (systemState.bedTemp - systemState.bedTarget >= -2 && systemState.bedTemp - systemState.bedTarget <= 2) {
        bedSteady++;
        if (bedSteady > 19) {
            bedSteady = 0;
            ShowBedHeating(0);
        }
    } else {
        bedSteady = 0;
        ShowBedHeating(1);
    }
}

static void ShowNozzleHeating(bool on)
{
    if (on != nozzleHeating) {
        nozzleHeating = on;
        if (nozzleHeating != 0) {
            lv_obj_add_flag(panelNozzle, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelNozzleHeating, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(panelNozzleHeating, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelNozzle, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void PrintHomeShowNozzleTemp(short current, short target)
{
    if (!IsPrintHomeShown()) {
        return;
    }
    ShowNozzleHeating(IsNozzleHeating());
    if (IsPrintIdle()) {
        if (current == shownNozzleTemp && target == shownNozzleTarget) {
            return;
        }
    } else if (shownNozzleTemp - current >= -1 && shownNozzleTemp - current <= 1 && target == shownNozzleTemp &&
               target == shownNozzleTarget) {
        return;
    }
    shownNozzleTemp = current;
    shownNozzleTarget = target;
    char *shownCurrent = lv_label_get_text(labelNozzle);
    char *shownTarget = lv_label_get_text(labelNozzleTarget);
    char text[10] = {0};
    char currentWider = 0;
    char targetWider = 0;
    sprintf(text, "%d", current);
    if (strlen(shownCurrent) != strlen(text)) {
        currentWider = 1;
    }
    lv_label_set_text(labelNozzleHeating, text);
    lv_label_set_text(labelNozzle, text);
    memset(text, 0, sizeof(text));
    sprintf(text, "/%d", target);
    if (strlen(shownTarget) != strlen(text)) {
        targetWider = 1;
    }
    lv_label_set_text(labelNozzleTarget, text);
    if (currentWider || targetWider) {
        PlaceNozzleTarget();
        PlaceNozzleUnit();
    }
}

static void ShowBedHeating(bool on)
{
    if (on != bedHeating) {
        bedHeating = on;
        if (bedHeating != 0) {
            lv_obj_add_flag(panelBed, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelBedHeating, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(panelBedHeating, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelBed, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void PrintHomeShowBedTemp(short current, short target)
{
    if (!IsPrintHomeShown()) {
        return;
    }
    ShowBedHeating(IsBedHeating());
    if (IsPrintIdle()) {
        if (current == shownBedTemp && target == shownBedTarget) {
            return;
        }
    } else if (shownBedTemp - current >= -1 && shownBedTemp - current <= 1 && target == shownBedTemp &&
               target == shownBedTarget) {
        return;
    }
    char *shownCurrent = lv_label_get_text(labelBed);
    char *shownTarget = lv_label_get_text(labelBedTarget);
    shownBedTemp = current;
    shownBedTarget = target;
    char text[10] = {0};
    char currentWider = 0;
    char targetWider = 0;
    sprintf(text, "%d", current);
    if (strlen(shownCurrent) != strlen(text)) {
        currentWider = 1;
    }
    lv_label_set_text(labelBedHeating, text);
    lv_label_set_text(labelBed, text);
    memset(text, 0, sizeof(text));
    sprintf(text, "/%d", target);
    if (strlen(shownTarget) != strlen(text)) {
        targetWider = 1;
    }
    lv_label_set_text(labelBedTarget, text);
    if (currentWider || targetWider) {
        PlaceBedUnit();
        PlaceBedTarget();
    }
}

static void ShowChamberHeating(bool on)
{
    if (deviceModel == 1017) {
        return;
    }
    if (on == chamberHeating) {
        return;
    }
    chamberHeating = on;
    if (on != 0) {
        if (panelChamber != NULL) {
            lv_obj_add_flag(panelChamber, LV_OBJ_FLAG_HIDDEN);
        }
        if (panelChamberHeating != NULL) {
            lv_obj_clear_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        if (panelChamberHeating != NULL) {
            lv_obj_add_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN);
        }
        if (panelChamber != NULL) {
            lv_obj_clear_flag(panelChamber, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void PrintHomeShowChamberTemp(short current, short target)
{
    if (!IsPrintHomeShown()) {
        return;
    }
    ShowChamberHeating(IsChamberHeating());
    if (IsPrintIdle()) {
        if (current == shownChamberTemp && target == shownChamberTarget) {
            return;
        }
    } else if (shownChamberTemp - current >= -1 && shownChamberTemp - current <= 1 && target == shownChamberTemp &&
               target == shownChamberTarget) {
        return;
    }
    ShowRestingChamber(current);
    shownChamberTemp = current;
    shownChamberTarget = target;
    if (labelChamberTarget == NULL || labelChamberHeating == NULL) {
        return;
    }
    char *shownCurrent = lv_label_get_text(labelChamberHeating);
    char *shownTarget = lv_label_get_text(labelChamberTarget);
    char text[10] = {0};
    sprintf(text, "%d", current);
    char currentWider = 0;
    char targetWider = 0;
    sprintf(text, "%d", current);
    if (strlen(shownCurrent) != strlen(text)) {
        currentWider = 1;
    }
    lv_label_set_text(labelChamberHeating, text);
    sprintf(text, "/%d", target);
    if (strlen(shownTarget) != strlen(text)) {
        targetWider = 1;
    }
    lv_label_set_text(labelChamberTarget, text);
    if (currentWider || targetWider) {
        PlaceChamberTarget();
        PlaceChamberUnit();
    }
}

void PrintHomeShowLight(bool on)
{
    if (on == lightOn) {
        return;
    }
    lightOn = on;
    if (!IsPrintHomeShown()) {
        return;
    }
    ShowLightSwitch(lightOn);
}

static void ShowLightSwitch(bool on)
{
    if (switchLight == NULL) {
        return;
    }
    if (on != 0) {
        lv_obj_add_state(switchLight, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(switchLight, LV_STATE_CHECKED);
    }
}

void PrintHomeShowWifiLevel(int level)
{
    int bars = WifiLevelToBars(level);
    if (bars != wifiBars) {
        wifiBars = bars;
        if (IsPrintHomeShown()) {
            ShowWifiPicture(wifiBars);
        }
    }
}

static void ShowWifiPicture(char bars)
{
    if (imageWifi == NULL) {
        return;
    }
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_wifi_high.png");
    switch (bars) {
    case 0:
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_wifi_low.png");
        lv_img_set_src(imageWifi, text);
        break;
    case 1:
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_wifi_low.png");
        lv_img_set_src(imageWifi, text);
        break;
    case 2:
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_wifi_mid.png");
        lv_img_set_src(imageWifi, text);
        break;
    case 3:
        lv_img_set_src(imageWifi, text);
        break;
    default:
        lv_img_set_src(imageWifi, text);
        break;
    }
}

void PrintHomeShowExclude(bool there)
{
    if (there == excludeThere) {
        return;
    }
    excludeThere = there;
    ShowExcludeButton(excludeThere);
}

static void ShowExcludeButton(bool there)
{
    (void)there;
}

void PrintHomeShowCamera(int there)
{
    if (there == cameraThere) {
        return;
    }
    cameraThere = there;
    if (!IsPrintHomeShown()) {
        return;
    }
    ShowCameraPicture(cameraThere != 0);
}

static void ShowCameraPicture(char there)
{
    if (imageCamera == NULL) {
        return;
    }
    if (there != 0) {
        lv_obj_clear_flag(imageCamera, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(imageCamera, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowRestingChamber(short temp)
{
    if (!IsPrintHomeShown()) {
        return;
    }
    if (labelChamber == NULL) {
        return;
    }
    char *shown = lv_label_get_text(labelChamber);
    char text[10] = {0};
    char wider = 0;
    sprintf(text, "%d", temp);
    if (strlen(shown) != strlen(text)) {
        wider = 1;
    }
    lv_label_set_text(labelChamber, text);
    if (wider != 0) {
        PlaceChamberUnit();
    }
}

static void ShowPercent(void)
{
    char text[8] = {0};
    sprintf(text, "%d", percentDone);
    char *shown = lv_label_get_text(labelPercent);
    char wider = 0;
    if (strlen(shown) != strlen(text)) {
        wider = 1;
    }
    lv_label_set_text(labelPercent, text);
    lv_bar_set_value(barProgress, percentDone, LV_ANIM_OFF);
    if (wider != 0) {
        lv_obj_align_to(labelPercentSign, labelPercent, LV_ALIGN_OUT_RIGHT_MID, 3, 8);
    }
}

static void ShowRemaining(void)
{
    char text[10] = {0};
    int minutes = remainingSeconds / 60;
    if (remainingSeconds % 60 > 9) {
        minutes++;
    }
    sprintf(text, "-%dh%02dm", minutes / 60, minutes % 60);
    lv_label_set_text(labelRemaining, text);
}

static void ShowCrealityMark(int percent)
{
    if (strcmp(currentPrint.software, "Creality") == 0) {
        lv_obj_clear_flag(imageCreality, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(imageCreality, LV_OBJ_FLAG_HIDDEN);
    }
    if (percent > 100) {
        percent = 100;
    }
    if (percent < 0) {
        percent = 0;
    }
}

static void ShowFileName(void)
{
    lv_label_set_text(labelFile, printFile);
}

void PrintHomeShowTimes(int printed, int remaining, signed char percent, int total)
{
    if (percent > 100) {
        percent = 100;
    }
    char newPercent = 0;
    char newRemaining = 0;
    if (percent != percentDone) {
        newPercent = 1;
    } else if (percentDone == 0 && remainingSeconds == 0) {
        newPercent = 1;
    }
    if ((remainingSeconds != 0 && remainingSeconds - remaining > 59) || remainingSeconds == 0 || percent == 100) {
        newRemaining = 1;
        remainingSeconds = remaining;
    }
    printedSeconds = printed;
    percentDone = percent;
    usedFilament = total;
    if (newPercent != 0) {
        lastRefresh = lv_tick_get();
        ShowPercent();
        ShowCrealityMark(percentDone);
    }
    if (newRemaining != 0) {
        lastRefresh = lv_tick_get();
        ShowRemaining();
    }
}

void PrintHomeSetFile(char *path)
{
    if (path != NULL) {
        char *point = strrchr(path, '.');
        if (point != NULL) {
            *point = '\0';
        }
        strncpy(printFile, path, 255);
        logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:2613", "set print file: %s", path);
    } else {
        printFile[0] = '\0';
    }
    ShowFileName();
}

static void ShowModelPicture(void)
{
    lv_obj_set_style_img_recolor_opa(imageModel, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (IsNotPrinting()) {
        lv_obj_add_flag(imageCreality, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(imageCreality, LV_OBJ_FLAG_HIDDEN);
    }
    if (strcmp(currentPrint.software, "Creality") == 0) {
        lv_obj_clear_flag(imageCreality, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(imageCreality, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_img_recolor_opa(imageModel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (printPicture[0] != '\0') {
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s:%s", "S", printPicture);
        lv_img_set_src(imageModel, text);
    } else {
        lv_img_set_src(imageModel, &ui_img_shared_300x300);
    }
    lv_obj_update_layout(imageModel);
    unsigned short width;
    width = lv_obj_get_width(imageModel);
    unsigned short height;
    height = lv_obj_get_height(imageModel);
    if (width != 0 && height != 0) {
        int longer = LV_MAX(width, height);
        int zoom = 56832 / longer;
        lv_img_set_zoom(imageModel, zoom);
    }
}

void PrintHomeSetPicture(const char *picture, unsigned short startPixel, unsigned short endPixel, float modelHeight,
                         float layerHeight)
{
    (void)startPixel;
    (void)endPixel;
    (void)modelHeight;
    (void)layerHeight;
    if (picture == NULL) {
        memset(printPicture, 0, 256);
    } else {
        strncpy(printPicture, picture, 255);
        logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:2687", "set print chart: %s", picture);
        if (strcmp(picture, printPicture) != 0) {
            lv_img_cache_invalidate_src(NULL);
        }
    }
    if (lv_obj_is_visible(ui_screen_PrintHome)) {
        ShowModelPicture();
    }
}

static void ShowPausePicture(void)
{
    char text[256] = {0};
    if (systemState.printState == 1) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_resume.png");
        lv_img_set_src(imagePause, text);
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_pause.png");
        lv_img_set_src(imagePause, text);
    }
}

static void CompletedPressed(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        PrintHomeClearCompleted();
        PrintHomeCloseCompleted();
        SetPrinterItem(UI_SET_PRINT_CONTROL, 1, "1");
    }
}

static void PreparingClosed(void)
{
    BlockSideBarByDialog(0);
}

void PrintHomeShowState(int state)
{
    if (state == shownState) {
        return;
    }
    switch (systemState.printState) {
    case 0:
        if (completedShown) {
            PrintHomeClearCompleted();
            PrintHomeCloseCompleted();
        }
        PrintHistorySetRefresh();
        if (systemState.preparing) {
            systemState.preparing = 0;
        }
        ShowPane();
        runoutForgotten = 0;
        PrintHomeSetLowTempFilament(0);
        ExcludeObjectClear();
        if (CountCfsBoxes() != 0) {
            SetCfsEnabled(1);
            SetRackEmpty(1);
        }
        ShowBusy(0, 1);
        ForgetColorSlots();
        ClearCfsSlotsInPrint();
        ClearRackInPrint();
        ClearSteps();
        CloseSteps();
        if (!IsAppraisalMsgboxShown()) {
            if (IsCalibrationDue() || IsPartDue()) {
                AskMaintenance();
                (void)0;
            } else if (checkUpdateFlag != 0) {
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
        break;
    case 1:
    case 2:
        if (completedShown) {
            PrintHomeClearCompleted();
            PrintHomeCloseCompleted();
        }
        if (!IsPrintHomeShown()) {
            ChangePage(PAGE_PRINT_HOME);
        }
        ShowPane();
        ShowBusy(0, 0);
        ShowPausePicture();
        break;
    case 3:
    case 4:
    case 5:
        PrintHistorySetRefresh();
        if (systemState.printState == 3) {
            endedAs = 1;
        } else if (systemState.printState == 4 || systemState.printState == 5) {
            if (GetDeviceState().klipperStatus == 0) {
                endedAs = 4;
            } else if (systemState.fault.code != 0) {
                endedAs = 3;
            } else {
                endedAs = 2;
            }
        }
        completedShown = 1;
        ShowCompleted(endedAs);
        runoutForgotten = 0;
        ExcludeObjectClear();
        endedAs = 1;
        ShowBusy(0, 1);
        printedSeconds = 0;
        remainingSeconds = 0;
        percentDone = 0;
        usedFilament = 0;
        lastRefresh = 0;
        PrintHomeSetLowTempFilament(0);
        ForgetColorSlots();
        ClearCfsSlotsInPrint();
        ClearRackInPrint();
        ClearSteps();
        break;
    case 10:
        ShowMsgbox(textPleaseWaitWhilePreparingToPrint[GetLanguage()], NULL, 2000, lv_scr_act());
        SetMsgboxClosed(PreparingClosed);
        BlockSideBarByDialog(1);
        ShowBusy(1, 0);
        break;
    case 11:
    case 12:
        ShowBusy(1, 0);
        break;
    case 13:
        ShowBusy(1, 1);
        break;
    default:
        break;
    }
    shownState = state;
}

static void ShowCompleted(int result)
{
    char printTime[20] = {0};
    int minutes = printedSeconds / 60;
    snprintf(printTime, sizeof(printTime), "%dh%02dm", minutes / 60, minutes % 60);
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:2901", "end print, print_time:%s", printTime);
    char used[20] = {0};
    float length = (float)((double)(unsigned int)usedFilament / 100.0);
    float centimetres = length / 10.0f;
    float grams = (float)FilamentGrams(centimetres);
    snprintf(used, sizeof(used), "%.1fg", grams);
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:2913", "end print, used_fila_buff:%s", used);
    char picture[256] = {0};
    snprintf(picture, sizeof(picture), "%s:%s", "S", currentPrint.picture);
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:2917", "end print, imgsrc:%s", picture);
    ShowPrintCompletedMsg(result, printTime, used, picture, systemState.fault.code, PrintAgainPressed,
                          CompletedPressed);
}

bool IsNotPrinting(void)
{
    if (systemState.printState == 3 || systemState.printState == 0 || systemState.printState == 4 ||
        systemState.printState == 5 || systemState.printState == 10 || systemState.printState == 6) {
        return true;
    }
    return false;
}

bool IsPrintRunning(void)
{
    return systemState.printState == 1;
}

bool IsPrintInPause(void)
{
    return systemState.printState == 2;
}

bool IsPrintNone(void)
{
    return systemState.printState == 0;
}

bool IsPrintOver(void)
{
    if (systemState.printState == 3 || systemState.printState == 0 || systemState.printState == 4 ||
        systemState.printState == 5) {
        return true;
    }
    return false;
}

bool IsPrintResuming(void)
{
    return systemState.printState == 10 || systemState.printState == 12;
}

static void PausePrint(void)
{
    if (systemState.preparing) {
        ShowMsgbox(textPrintingCalibrationInProgressPausingNot[GetLanguage()], NULL, 1000, lv_scr_act());
    } else {
        CmdPausePrint();
    }
}

static void ForgetFile(lv_timer_t *timer)
{
    (void)timer;
    memset(printFile, 0, 256);
    memset(printPicture, 0, 256);
}

void PrintHomeStop(void)
{
    CmdStopPrint();
    lv_timer_t *timer = lv_timer_create(ForgetFile, 2000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

static void StopConfirmed(void)
{
    PlayTouchTone(1);
    CmdStopPrint();
    lv_timer_t *timer = lv_timer_create(ForgetFile, 2000, NULL);
    lv_timer_set_repeat_count(timer, 1);
    CloseSelftestMsgbox();
}

static void StopDeclined(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void AskStop(void)
{
    unsigned char language = GetLanguage();
    const char *buttons[2] = {NULL};
    LV_UNUSED(buttons);
    buttons[0] = textCancel_1[language];
    buttons[1] = textOK_2[language];
    MsgboxAction actions[2] = {StopDeclined, StopConfirmed};
    ShowSelftestMsgbox(textConfirmThisAction_1[language], textAreYouSureToStopPrinting[language],
                       textCancel_1[language], textStop[language], actions);
}

static void ResumePrint(void)
{
    /* stock calls it without a prototype here, so its bool comes back as an int */
    extern int UndeclaredIsCfsEnabled() __asm__("IsCfsEnabled");
    if (filamentSensorState == '4' && !runoutForgotten && UndeclaredIsCfsEnabled() == 0) {
        PrintHomeSetFilamentRunout(1, 0);
        return;
    }
    if (IsNoFilamentLoaded() && !runoutForgotten && IsCfsEnabled() != 0) {
        PrintHomeSetFilamentRunout(1, 0);
        return;
    }
    if (AxisMoveGetFilamentAction() != 0) {
        if (AxisMoveGetFilamentAction() == 1) {
            ShowMsgbox(textLoadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        } else {
            ShowMsgbox(textUnloadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        }
        return;
    }
    if (hasCfs && IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    CmdResumePrint();
}

static void PowerLossResume(void)
{
    if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
         deviceModel == 1017 || deviceModel == 1018) &&
        !systemState.motorLoss) {
        AllowMessageboxClose(0);
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
        return;
    }
    BlockSideBarByDialog(0);
    AllowMessageboxClose(1);
    powerLossAsked = 0;
    CmdResumeAfterPowerLoss();
    CloseSelftestMsgbox();
}

static void PowerLossCancel(void)
{
    BlockSideBarByDialog(0);
    AllowMessageboxClose(1);
    powerLossAsked = 0;
    CmdStopAfterPowerLoss();
    CloseSelftestMsgbox();
}

void PrintHomeShowPowerLoss(int state)
{
    if (state != 0) {
        if (powerLossAsked) {
            logcImpl(2, "k1_horizontal_ui/ui_screen_PrintHome.c:3077", "powerloss tips is exist.");
        } else {
            powerLossAsked = 1;
            BlockSideBarByDialog(1);
            unsigned char language = GetLanguage();
            MsgboxAction actions[2] = {PowerLossResume, PowerLossCancel};
            ShowSelftestMsgbox(textTips[language], textDetectedUnfinishedTaskDoYouWish[language],
                               textResumePrinting[language], textCancel_1[currentLanguage], actions);
        }
        return;
    }
    if (powerLossAsked) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:3090", "cancle the powerloss tips");
        powerLossAsked = 0;
        BlockSideBarByDialog(0);
        AllowMessageboxClose(1);
        CloseSelftestMsgbox();
    }
    if (firstUpgradeCheck && checkUpdateFlag != 0) {
        firstUpgradeCheck = 0;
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

static void RunoutForget(void)
{
    CloseSelftestMsgbox();
    runoutForgotten = 1;
}

bool PrintHomeIsStarting(void)
{
    return runoutForgotten;
}

void PrintHomeSetStarting(void)
{
    runoutForgotten = 1;
}

static void RunoutRefill(void)
{
    CloseSelftestMsgbox();
    AxisMoveSelectTab(2);
    ChangePage(PAGE_AXIS_MOVE);
}

static void PrintAgainPressed(lv_event_t *e)
{
    (void)e;
    PrintHomeClearCompleted();
    PrintHomeCloseCompleted();
    SetPrinterItem(UI_SET_PRINT_CONTROL, 1, "1");
    char text[12] = {0};
    int where = 1;
    snprintf(text, sizeof(text), "22\t%d", where);
    GetPrinterItem(UI_GET_DEV_GCODE_FILE_PATH, strlen(text), text);
}

void PrintHomeSetFilamentRunout(unsigned char runout, bool quiet)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:3159", "print_home_set_filament_runout klipperPrint=%d",
             GetDeviceState().klipperPrint);
    if (IsPrintOver()) {
        return;
    }
    filamentRunout = runout;
    if (!hasCfs) {
        if (runout) {
            unsigned char language = GetLanguage();
            MsgboxAction actions[2] = {RunoutForget, RunoutRefill};
            ShowSelftestMsgbox(textTips[language], textOutOfFilamentsPrintingPausedNeed[language],
                               textForget_1[language], textRefill[language], actions);
        }
        return;
    } else {
        if (!quiet && runout) {
            unsigned char language = GetLanguage();
            MsgboxAction actions[2] = {RunoutForget, RunoutRefill};
            ShowSelftestMsgbox(textTips[language], textOutOfFilamentsPrintingPausedNeed[language],
                               textForget_1[language], textRefill[language], actions);
        }
        return;
    }
}

void PrintHomeSetLayer(unsigned int layer)
{
    printLayer = layer;
}

void PrintHomeNothing(int value)
{
    (void)value;
}

void PrintHomeShowPrepare(int stage)
{
    int language = GetLanguage();
    if (stage > 0 && stage <= 99) {
        ShowStageGif(1);
    } else if (stage > 99) {
        ShowStageGif(0);
    }
    switch (stage) {
    case 0:
        lv_label_set_text(labelStage, "");
        break;
    case 1:
        lv_label_set_text(labelStage, textForeignObjectDetectionInProgress[language]);
        break;
    case 3:
        lv_label_set_text(labelStage, textNozzleCleaningInProgress[language]);
        break;
    case 2:
        lv_label_set_text(labelStage, textHoming_1[language]);
        break;
    case 4:
        lv_label_set_text(labelStage, textHoming_2[language]);
        break;
    case 5:
        lv_label_set_text(labelStage, textLeveling[language]);
        break;
    case 6:
        lv_label_set_text(labelStage, textLaserCalibrationInProgress[language]);
        break;
    case 7:
        lv_label_set_text(labelStage, textBeltTensioningInProgress_2[language]);
        break;
    case 8:
        lv_label_set_text(labelStage, textInputShaping_3[language]);
        break;
    case 9:
        lv_label_set_text(labelStage, textHeatedBedDeformationCalibrating[language]);
        break;
    case 10:
        lv_label_set_text(labelStage, textCheckFilamentPosition[language]);
        break;
    case 20:
    case 21:
    case 22:
        lv_label_set_text(labelStage, textFlowCalibrationPatternPrinting[language]);
        break;
    case 23:
        lv_label_set_text(labelStage, textCooling_2[language]);
        break;
    case 24:
        lv_label_set_text(labelStage, textScanning[language]);
        break;
    case 25:
        lv_label_set_text(labelStage, textCalculating[language]);
        break;
    case 30:
        lv_label_set_text(labelStage, textFlowRatioCalibration[language]);
        break;
    case 40:
    case 41:
        lv_label_set_text(labelStage, textFirstLayerScanningInProgress_1[language]);
        break;
    case 42:
        lv_label_set_text(labelStage, textFirstLayerPrintingInProgress[language]);
        break;
    case 43:
        lv_label_set_text(labelStage, textNozzleCoolingInProgress[language]);
        break;
    case 44:
        lv_label_set_text(labelStage, textFirstLayerScanningInProgress_2[language]);
        break;
    case 45:
        lv_label_set_text(labelStage, textCalculating[language]);
        break;
    case 46:
        lv_label_set_text(labelStage, textNozzleHeatingInProgress[language]);
        break;
    case 100:
        lv_label_set_text(labelStage, textPrinting[language]);
        break;
    default:
        logcImpl(2, "k1_horizontal_ui/ui_screen_PrintHome.c:3274", "process error");
        break;
    }
    if (systemState.preparing) {
        PrintHistorySetRefresh();
    }
}

int PrintHomeGetUsedFilament(void)
{
    return usedFilament;
}

const char *PrintHomeGetPicture(void)
{
    return printPicture;
}

bool IsPrintHomeShown(void)
{
    if (lv_scr_act() == ui_screen_PrintHome) {
        return true;
    }
    return false;
}

static void PlaceNozzleUnit(void)
{
    if (labelNozzleUnit != NULL && labelNozzle != NULL) {
        lv_obj_align_to(labelNozzleUnit, labelNozzle, LV_ALIGN_OUT_RIGHT_MID, 3, 2);
    }
}

static void PlaceNozzleTarget(void)
{
    if (labelNozzleTarget != NULL && labelNozzleHeating != NULL) {
        lv_obj_align_to(labelNozzleTarget, labelNozzleHeating, LV_ALIGN_OUT_RIGHT_MID, 1, 2);
    }
    if (labelNozzleHeatingUnit != NULL && labelNozzleTarget != NULL) {
        lv_obj_align_to(labelNozzleHeatingUnit, labelNozzleTarget, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    }
}

static void PlaceBedUnit(void)
{
    if (labelBedUnit != NULL && labelBed != NULL) {
        lv_obj_align_to(labelBedUnit, labelBed, LV_ALIGN_OUT_RIGHT_MID, 2, 2);
    }
}

static void PlaceBedTarget(void)
{
    if (labelBedTarget != NULL && labelBedHeating != NULL) {
        lv_obj_align_to(labelBedTarget, labelBedHeating, LV_ALIGN_OUT_RIGHT_MID, 1, 2);
    }
    if (labelBedHeatingUnit != NULL && labelBedTarget != NULL) {
        lv_obj_align_to(labelBedHeatingUnit, labelBedTarget, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    }
}

static void PlaceChamberUnit(void)
{
    if (labelChamberUnit != NULL && labelChamber != NULL) {
        lv_obj_align_to(labelChamberUnit, labelChamber, LV_ALIGN_OUT_RIGHT_MID, 2, 2);
    }
}

static void PlaceChamberTarget(void)
{
    if (labelChamberTarget != NULL && labelChamberHeating != NULL) {
        lv_obj_align_to(labelChamberTarget, labelChamberHeating, LV_ALIGN_OUT_RIGHT_MID, 1, 2);
    }
    if (labelChamberHeatingUnit != NULL && labelChamberTarget != NULL) {
        lv_obj_align_to(labelChamberHeatingUnit, labelChamberTarget, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    }
}

static void ShowBusy(char busy, char stopping)
{
    if (busy != 0) {
        if (panelBusy != NULL) {
            lv_obj_clear_flag(panelBusy, LV_OBJ_FLAG_HIDDEN);
            ShowBusyGif();
        }
        if (stopping != 0) {
            if (panelStop != NULL) {
                lv_obj_align_to(panelBusy, panelStop, LV_ALIGN_CENTER, 0, 0);
            }
            if (panelPause != NULL) {
                lv_obj_add_state(panelPause, LV_STATE_DISABLED);
            }
        } else {
            if (panelPause != NULL) {
                lv_obj_align_to(panelBusy, panelPause, LV_ALIGN_CENTER, 0, 0);
            }
            if (panelStop != NULL) {
                lv_obj_add_state(panelStop, LV_STATE_DISABLED);
            }
        }
    } else {
        if (panelBusy != NULL) {
            lv_obj_add_flag(panelBusy, LV_OBJ_FLAG_HIDDEN);
            RunBusyGif(0);
        }
        if (panelStop != NULL) {
            lv_obj_clear_state(panelStop, LV_STATE_DISABLED);
        }
        if (panelPause != NULL) {
            lv_obj_clear_state(panelPause, LV_STATE_DISABLED);
        }
    }
}

void PrintHomeSetLowTempFilament(bool low)
{
    lowTempFilament = low;
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:3407", "low temp fila: %d", lowTempFilament);
}

bool PrintHomeIsLowTempFilament(void)
{
    return lowTempFilament;
}

static void HideLight(void)
{
    if (panelLight != NULL) {
        lv_obj_add_flag(panelLight, LV_OBJ_FLAG_HIDDEN);
    }
}

void PrintHomeShowCfs(void)
{
    if (!IsPrintHomeShown()) {
        return;
    }
    if (hasCfs) {
        ColorBoxDrawHomeRack(panelRack, 0, 0, 0, lv_color_hex(0x1C1C1E));
        if (CountCfsBoxes() > 0) {
            ColorBoxDrawHomeBoxes(panelCfsBoxes, 0, 0, 0, lv_color_hex(0x1C1C1E));
            if (panelRack != NULL) {
                lv_obj_set_width(panelRack, 140);
            }
            if (panelRackLine != NULL) {
                lv_obj_clear_flag(panelRackLine, LV_OBJ_FLAG_HIDDEN);
            }
            if (panelCfs != NULL) {
                lv_obj_clear_flag(panelCfs, LV_OBJ_FLAG_HIDDEN);
            }
            if (labelCfs != NULL) {
                if (CountCfsBoxes() > 1) {
                    lv_label_set_text_fmt(labelCfs, "%d x CFS", CountCfsBoxes());
                } else {
                    lv_label_set_text(labelCfs, "CFS");
                }
            }
        } else {
            ColorBoxDeleteHomeBoxes();
            if (panelRackLine != NULL) {
                lv_obj_add_flag(panelRackLine, LV_OBJ_FLAG_HIDDEN);
            }
            if (panelCfs != NULL) {
                lv_obj_add_flag(panelCfs, LV_OBJ_FLAG_HIDDEN);
            }
            if (panelRack != NULL) {
                if (deviceModel == 1017) {
                    lv_obj_set_width(panelRack, 672);
                } else {
                    lv_obj_set_width(panelRack, 509);
                }
            }
        }
    }
}

static void ShowPane(void)
{
    if (systemState.printState == 0) {
        if (lv_obj_has_flag(panelRest, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(panelModel, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelPrint, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelRest, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelFilament, LV_OBJ_FLAG_HIDDEN);
        }
        RunFilesGif(1);
    } else {
        if (lv_obj_has_flag(panelModel, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_add_flag(panelRest, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelFilament, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelModel, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelPrint, LV_OBJ_FLAG_HIDDEN);
        }
        RunFilesGif(0);
    }
}

void ui_event_moduleTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_LONG_PRESSED) {
        ChangePage(PAGE_MODULE_TEST);
    }
}

void PrintHomeTouchTone(int off)
{
    if (off == 0) {
        CmdTouchTone();
    }
}

static void ui_event_panelAvatar(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        SettingsOpenAccount();
        ChangePage(PAGE_SETTINGS);
    }
}

static void ui_event_panelStage(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && panelStepsDialog != NULL) {
        lv_obj_clear_flag(panelStepsDialog, LV_OBJ_FLAG_HIDDEN);
        HideSideBar();
        BlockSideBarByDialog(1);
    }
}

static void ui_event_buttonStepsOk(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseSteps();
    }
}

void PrintHomeShowCloud(void)
{
    if (systemState.mqttState != 0) {
        if (!userLoaded) {
            GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "6");
        }
    } else {
        if (imageAvatar != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_small_default_user_avatar.png");
            lv_img_set_src(imageAvatar, text);
        }
        if (labelLogin != NULL) {
            userShown = 0;
            lv_label_set_text(labelLogin, textLogin[GetLanguage()]);
        }
    }
}

void PrintHomeShowUser(bool result, CloudUser user)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:3584", "setting Load cloud user information,reslut: %d",
             result);
    if (!result) {
        if (imageAvatar != NULL) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_small_default_user_avatar.png");
            lv_img_set_src(imageAvatar, text);
        }
        if (labelLogin != NULL) {
            lv_label_set_text(labelLogin, textLogin[GetLanguage()]);
        }
        userShown = 0;
        return;
    }
    userLoaded = 1;
    userShown = 1;
    if (imageAvatar != NULL) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s:%s", "S", user.picture);
        lv_img_set_src(imageAvatar, text);
        lv_obj_update_layout(imageAvatar);
        int width = lv_obj_get_width(imageAvatar);
        int height = lv_obj_get_height(imageAvatar);
        LV_UNUSED(height);
        int zoom = 11008 / width;
        lv_img_set_zoom(imageAvatar, zoom);
    }
    if (labelLogin != NULL) {
        lv_label_set_text_fmt(labelLogin, "%s", user.name);
    }
}

void PrintHomeShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelLogin != NULL && !userShown) {
        lv_label_set_text(labelLogin, textLogin[language]);
    }
    if (labelFiles != NULL) {
        lv_label_set_text(labelFiles, textTapToAccessFiles[language]);
    }
    if (labelRack != NULL) {
        if (language == 0 || language == '\n') {
            lv_obj_set_style_text_font(labelRack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_font(labelRack, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        lv_label_set_text(labelRack, textSpoolHolder[language]);
    }
    DeviceState state = GetDeviceState();
    for (int i = 0; i < state.prepareStepCount; i++) {
        SetStepText(i, PrepareStepText(state.prepareStep[i]));
    }
    if (labelStage != NULL) {
        lv_label_set_text(labelStage, PrepareStepText(state.prepareStage));
    }
    if (labelStepsOk != NULL) {
        lv_label_set_text(labelStepsOk, textOK_2[language]);
    }
}

void PrintHomeClearCompleted(void)
{
    completedShown = 0;
}

void PrintHomeCloseCompleted(void)
{
    ClosePrintCompletedMsg();
}

bool PrintHomeIsKlipperGone(void)
{
    return GetDeviceState().klipperStatus == 0;
}

void PrintHomeShowPrepareSteps(const int *steps, unsigned short count)
{
    if (steps == NULL || count == 0) {
        return;
    }
    if (panelSteps != NULL) {
        lv_obj_clean(panelSteps);
    }
    for (int i = 0; i < count; i++) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:3683", "print proc step %d, value %d, name %s", i, steps[i],
                 PrepareStepText(steps[i]));
        lv_obj_t *step = CreateStep(panelSteps, PrepareStepText(steps[i]));
        if (step != NULL) {
            if (i == count - 1) {
                HideStepLine(step);
            }
            if (i == 0) {
                SetStepState(step, 2);
            } else {
                SetStepState(step, 1);
            }
        }
    }
}

static const char *PrepareStepText(int stage)
{
    const char *text = "";
    int language = GetLanguage();
    switch (stage) {
    case 0:
        text = textStart_1[language];
        break;
    case 1:
        text = textForeignObjectDetectionInProgress[language];
        break;
    case 3:
        text = textNozzleCleaningInProgress[language];
        break;
    case 2:
        text = textHoming_1[language];
        break;
    case 4:
        text = textHoming_2[language];
        break;
    case 5:
        text = textLeveling[language];
        break;
    case 6:
        text = textLaserCalibrationInProgress[language];
        break;
    case 7:
        text = textBeltTensioningInProgress_2[language];
        break;
    case 8:
        text = textInputShaping_3[language];
        break;
    case 9:
        text = textHeatedBedDeformationCalibrating[language];
        break;
    case 10:
        text = textCheckFilamentPosition[language];
        break;
    case 20:
    case 21:
    case 22:
        text = textFlowCalibrationPatternPrinting[language];
        break;
    case 23:
        text = textCooling_2[language];
        break;
    case 24:
        text = textScanning[language];
        break;
    case 25:
        text = textCalculating[language];
        break;
    case 30:
        text = textFlowRatioCalibration[language];
        break;
    case 40:
        text = textFirstLayerScanningInProgress_1[language];
        break;
    case 41:
        text = textFirstLayerScanningInProgress_1[language];
        break;
    case 42:
        text = textFirstLayerPrintingInProgress[language];
        break;
    case 43:
        text = textNozzleCoolingInProgress[language];
        break;
    case 44:
        text = textFirstLayerScanningInProgress_2[language];
        break;
    case 45:
        text = textCalculating[language];
        break;
    case 46:
        text = textNozzleHeatingInProgress[language];
        break;
    case 100:
        text = textPrinting[language];
        break;
    default:
        text = textFinish_3[language];
        break;
    }
    return text;
}

void PrintHomeShowPrepareStep(short index)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_PrintHome.c:3750", "print proc step index %d", index);
    if (panelSteps == NULL) {
        return;
    }
    if ((unsigned int)index > lv_obj_get_child_cnt(panelSteps) + 1) {
        return;
    }
    if (index <= 1) {
        lv_obj_t *step = lv_obj_get_child(panelSteps, 0);
        if (step != NULL) {
            SetStepState(step, 2);
        }
    } else if ((unsigned int)index == lv_obj_get_child_cnt(panelSteps) + 1) {
        lv_obj_t *step = lv_obj_get_child(panelSteps, index - 2);
        if (step != NULL) {
            SetStepState(step, 3);
        }
    } else {
        lv_obj_t *step = lv_obj_get_child(panelSteps, index - 1);
        if (step != NULL) {
            SetStepState(step, 2);
        }
        for (int i = index - 2; i >= 0; i--) {
            lv_obj_t *before = lv_obj_get_child(panelSteps, i);
            if (before != NULL) {
                if (IsStepDone(before)) {
                    return;
                }
                SetStepState(before, 3);
                continue;
            } else {
                continue;
            }
        }
    }
}

static void ClearSteps(void)
{
    if (panelSteps != NULL) {
        lv_obj_clean(panelSteps);
    }
}

static void ShowStageGif(char on)
{
    if (gifStage == NULL || labelStage == NULL) {
        return;
    }
    int width = 220;
    if (on != 0) {
        width = 190;
        if (deviceModel == 1017) {
            width = 348;
        }
        lv_obj_clear_flag(gifStage, LV_OBJ_FLAG_HIDDEN);
        ResumeGif(gifStage);
        lv_obj_align(labelStage, LV_ALIGN_LEFT_MID, 30, 0);
    } else {
        width = 220;
        if (deviceModel == 1017) {
            width = 378;
        }
        lv_obj_add_flag(gifStage, LV_OBJ_FLAG_HIDDEN);
        PauseGif(gifStage);
        lv_obj_align(labelStage, LV_ALIGN_LEFT_MID, 0, 0);
    }
    lv_obj_set_width(labelStage, width);
}

static void RunFilesGif(char on)
{
    if (gifFiles != NULL) {
        return;
    }
    if (on != 0) {
        ResumeGif(gifFiles);
    } else {
        PauseGif(gifFiles);
    }
}

static void RunBusyGif(char on)
{
    if (gifBusy != NULL) {
        return;
    }
    if (on != 0) {
        ResumeGif(gifBusy);
    } else {
        PauseGif(gifBusy);
    }
}

static void ShowDryingPicture(char there)
{
    if (imageDrying == NULL) {
        return;
    }
    if (there != 0) {
        lv_obj_clear_flag(imageDrying, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(imageDrying, LV_OBJ_FLAG_HIDDEN);
    }
}

void PrintHomeShowDrying(int on)
{
    if (on == drying) {
        return;
    }
    drying = on;
    if (!IsPrintHomeShown()) {
        return;
    }
    ShowDryingPicture(drying != 0);
}
