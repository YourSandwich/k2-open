/* k1_horizontal_ui/ui_screen_AxisMove.c of display-server 1.1.8.0 (0x12d26c-0x14c84c). GPLv3. Moves the axes and the extruder, heats nozzle, bed and chamber, drives the fans. */
#include "ui_screen_AxisMove.h"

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
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_numbers_keys.h"
#include "ui_screen_DetectionAI.h"
#include "ui_screen_material_info.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_SelftestAll.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_AxisMove;
static short speedXY = 3000;
static short speedZ = 600;
static short speedE __attribute__((unused)) = 120;
static bool movesAllowed = 1;
static unsigned short filamentHeat = 240;
static char *speedTexts[3] = {"125%", "100%", "50%"};
static int targetBefore;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *imageMove;
static lv_obj_t *buttonFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonService;
static lv_obj_t *panelTabs;
static lv_obj_t *imageAxisLeft;
static lv_obj_t *imageAxisRight;
static lv_obj_t *panelAxisTab;
static lv_obj_t *labelAxisTab;
static lv_obj_t *imageFilamentLeft;
static lv_obj_t *imageFilamentRight;
static lv_obj_t *panelFilamentTab;
static lv_obj_t *labelFilamentTab;
static lv_obj_t *imageSettingsLeft;
static lv_obj_t *imageSettingsRight;
static lv_obj_t *panelSettingsTab;
static lv_obj_t *labelSettingsTab;
static lv_obj_t *imageCalibrationLeft;
static lv_obj_t *panelCalibrationTab;
static lv_obj_t *labelCalibrationTab;
static lv_obj_t *imageCalibrationRight;
static lv_obj_t *panelAxis;
static lv_obj_t *panelTemps;
static lv_obj_t *panelNozzle;
static lv_obj_t *imageNozzle;
static lv_obj_t *labelNozzle;
static lv_obj_t *labelNozzleUnit;
static lv_obj_t *panelNozzleHeating;
static lv_obj_t *imageNozzleHeating;
static lv_obj_t *labelNozzleTarget;
static lv_obj_t *labelNozzleHeatingUnit;
static lv_obj_t *labelNozzleHeatingTemp;
static lv_obj_t *imageNozzleArrow;
static lv_obj_t *panelLine1;
static lv_obj_t *panelBed;
static lv_obj_t *imageBed;
static lv_obj_t *labelBed;
static lv_obj_t *labelBedUnit;
static lv_obj_t *panelBedHeating;
static lv_obj_t *imageBedArrow;
static lv_obj_t *labelBedHeatingTemp;
static lv_obj_t *labelBedHeatingUnit;
static lv_obj_t *labelBedTarget;
static lv_obj_t *imageBedHeating;
static lv_obj_t *panelLine2;
static lv_obj_t *panelChamber;
static lv_obj_t *imageChamber;
static lv_obj_t *labelChamber;
static lv_obj_t *labelChamberUnit;
static lv_obj_t *panelChamberHeating;
static lv_obj_t *imageChamberArrow;
static lv_obj_t *labelChamberHeatingTemp;
static lv_obj_t *labelChamberHeatingUnit;
static lv_obj_t *labelChamberTarget;
static lv_obj_t *imageChamberHeating;
static lv_obj_t *panelLine3;
static lv_obj_t *panelMotorsOff;
static lv_obj_t *imageMotorsOff;
static lv_obj_t *labelMotorsOff;
static lv_obj_t *panelLine4;
static lv_obj_t *panelLine5;
static lv_obj_t *panelFanButton;
static lv_obj_t *imageFanButton;
static lv_obj_t *panelFans;
static lv_obj_t *imageModelFan;
static lv_obj_t *labelModelFan;
static lv_obj_t *panelModelFanHelp;
static lv_obj_t *labelModelFanHelp;
static lv_obj_t *sliderModelFan;
static lv_obj_t *labelModelFanPercent;
static lv_obj_t *imageSideFan;
static lv_obj_t *labelSideFan;
static lv_obj_t *panelSideFanHelp;
static lv_obj_t *labelSideFanHelp;
static lv_obj_t *sliderSideFan;
static lv_obj_t *labelSideFanPercent;
static lv_obj_t *imageBackFan;
static lv_obj_t *labelBackFan;
static lv_obj_t *panelBackFanHelp;
static lv_obj_t *labelBackFanHelp;
static lv_obj_t *sliderBackFan;
static lv_obj_t *labelBackFanPercent;
static lv_obj_t *panelFanHelp;
static lv_obj_t *panelFanHelpBox;
static lv_obj_t *imageFanHelp;
static lv_obj_t *buttonFanHelpClose;
static lv_obj_t *imageFanHelpClose;
static lv_obj_t *labelHelpModelFan;
static lv_obj_t *labelHelpSideFan;
static lv_obj_t *labelHelpBackFan;
static lv_obj_t *labelHelpPtcFan;
static lv_obj_t *panelSteps;
static lv_obj_t *buttonStep1;
static lv_obj_t *labelStep1;
static lv_obj_t *buttonStep10;
static lv_obj_t *labelStep10;
static lv_obj_t *buttonStep30;
static lv_obj_t *labelStep30;
static lv_obj_t *panelXY;
static lv_obj_t *buttonXMinus;
static lv_obj_t *labelXMinus;
static lv_obj_t *buttonXPlus;
static lv_obj_t *labelXPlus;
static lv_obj_t *buttonYPlus;
static lv_obj_t *labelYPlus;
static lv_obj_t *buttonYMinus;
static lv_obj_t *labelYMinus;
static lv_obj_t *buttonHomeXY;
static lv_obj_t *labelHomeXY;
static lv_obj_t *panelZ;
static lv_obj_t *panelZUpper;
static lv_obj_t *labelZUpper;
static lv_obj_t *imageZUpper;
static lv_obj_t *panelHomeZ;
static lv_obj_t *imageHomeZ;
static lv_obj_t *panelZLower;
static lv_obj_t *labelZLower;
static lv_obj_t *imageZLower;
static lv_obj_t *panelExtruder;
static lv_obj_t *panelRetract;
static lv_obj_t *labelRetract;
static lv_obj_t *imageRetract;
static lv_obj_t *imageExtruder;
static void *unused1 __attribute__((unused));
static lv_obj_t *panelExtrude;
static lv_obj_t *labelExtrude;
static lv_obj_t *imageExtrude;
static lv_obj_t *panelSettings;
static lv_obj_t *panelSettingsBox;
static lv_obj_t *labelDetection;
static lv_obj_t *switchDetection;
static lv_obj_t *labelDetectionHint;
static lv_obj_t *panelSensitivity;
static lv_obj_t *labelSensitivity;
static lv_obj_t *imageSensitivityArrow;
static lv_obj_t *labelSensitivityNow;
static lv_obj_t *checkboxPause;
static lv_obj_t *panelPressureAdvance;
static lv_obj_t *labelPressureAdvance;
static lv_obj_t *switchPressureAdvance;
static lv_obj_t *panelFlowRatio;
static lv_obj_t *labelFlowRatio;
static lv_obj_t *switchFlowRatio;
static lv_obj_t *panelBedWait;
static lv_obj_t *labelBedWait;
static lv_obj_t *switchBedWait;
static lv_obj_t *panelBedWaitHelp;
static lv_obj_t *labelBedWaitHelp;
static lv_obj_t *panelWaste;
static lv_obj_t *labelWaste;
static lv_obj_t *switchWaste;
static lv_obj_t *panelBedWaitTips;
static lv_obj_t *panelBedWaitTipsBox;
static lv_obj_t *imageBedWaitTipsArrow;
static lv_obj_t *labelBedWaitTips;
static lv_obj_t *panelFilament;
static lv_obj_t *panelFilamentTemps;
static lv_obj_t *panelTarget;
static lv_obj_t *labelTargetTitle;
static lv_obj_t *buttonTargetMinus;
static lv_obj_t *buttonTargetPlus;
static lv_obj_t *panelTargetTemp;
static lv_obj_t *labelTargetTemp;
static lv_obj_t *labelTargetUnit;
static lv_obj_t *panelFilamentHeating;
static lv_obj_t *imageFilamentHeating;
static lv_obj_t *labelFilamentTemp;
static lv_obj_t *labelFilamentTarget;
static lv_obj_t *imageFilamentArrow;
static lv_obj_t *panelFilamentReady;
static lv_obj_t *imageFilamentReady;
static lv_obj_t *labelFilamentReadyTemp;
static lv_obj_t *panelLoad;
static lv_obj_t *buttonLoad;
static lv_obj_t *labelLoad;
static lv_obj_t *buttonUnload;
static lv_obj_t *labelUnload;
static lv_obj_t *panelFilamentSteps;
static lv_obj_t *panelFilamentStepsLine;
static lv_obj_t *labelPrompt;
static lv_obj_t *labelHeatHint;
static lv_obj_t *labelStepsTitle;
static lv_obj_t *panelPhases;
static lv_obj_t *buttonPhase1;
static lv_obj_t *labelPhase1;
static lv_obj_t *labelPhaseText1;
static lv_obj_t *panelPhaseLine1;
static lv_obj_t *buttonPhase2;
static lv_obj_t *labelPhase2;
static lv_obj_t *labelPhaseText2;
static lv_obj_t *panelPhaseLine2;
static lv_obj_t *buttonPhase3;
static lv_obj_t *labelPhase3;
static lv_obj_t *labelPhaseText3;
static lv_obj_t *panelPhaseLine3;
static lv_obj_t *buttonPhase4;
static lv_obj_t *labelPhase4;
static lv_obj_t *labelPhaseText4;
static lv_obj_t *panelSpeed;
static lv_obj_t *labelSpeed;
static lv_obj_t *imageSpeed;
static lv_obj_t *panelSpeedBack;
static lv_obj_t *panelSpeedBox;
static lv_obj_t *panelSpeedModes;
static lv_obj_t *checkboxesSpeed[5];
static lv_obj_t *panelsSpeedDot[5];
static lv_obj_t *panelsSpeedLine[4];
static lv_obj_t *labelSpeedTitle;
static lv_obj_t *panelCalibration;
static lv_obj_t *panelCalibrationBox;
static lv_obj_t *checkboxLeveling;
static lv_obj_t *checkboxBelts;
static lv_obj_t *checkboxCutter;
static lv_obj_t *checkboxShaping;
static lv_obj_t *panelBeltsHelp;
static lv_obj_t *labelBeltsHelp;
static lv_obj_t *panelCutterHelp;
static lv_obj_t *labelCutterHelp;
static lv_obj_t *panelShapingHelp;
static lv_obj_t *labelShapingHelp;
static lv_obj_t *labelDuration;
static lv_obj_t *buttonStart;
static lv_obj_t *labelStart;
static lv_obj_t *panelCheckTips;
static lv_obj_t *labelCheckTips;
static lv_obj_t *imageCheckTipsArrow;
static lv_obj_t *tabPage;
static lv_obj_t *tabPanel;
static lv_obj_t *tabLabel;
static lv_obj_t *tabLeft;
static lv_obj_t *tabRight;
static int currentTab;
static int stepChoice;
static short chamberNow;
static short chamberTarget;
static short bedNow;
static short bedTargetNow;
static short nozzleNow;
static short nozzleTargetNow;
static char modelFanOn;
static bool unused2 __attribute__((unused));
static bool unused3 __attribute__((unused));
static bool unused4 __attribute__((unused));
static void *unused5 __attribute__((unused));
static unsigned char homingAxes;
static unsigned char homedAxes;
static unsigned char zDirection;
static char showsNozzleHeating;
static char showsBedHeating;
static unsigned char showsChamberHeating;
static char modelFan;
static char sideFan;
static char backFan;
static char fanSwitchOn;
static bool unused6 __attribute__((unused));
static lv_timer_t *timerFilament;
static int filamentAction;
static char filamentMoves;
static int speedChoice;
static char axisTabFilled;
static char homingKind;

static void NozzlePressed(lv_event_t *e);
static void BedPressed(lv_event_t *e);
static void ChamberPressed(lv_event_t *e);
static void MotorsOffPressed(lv_event_t *e);
static void ModelFanPressed(lv_event_t *e);
static void Step1Pressed(lv_event_t *e);
static void Step10Pressed(lv_event_t *e);
static void Step30Pressed(lv_event_t *e);
static void XMinusPressed(lv_event_t *e);
static void XPlusPressed(lv_event_t *e);
static void YPlusPressed(lv_event_t *e);
static void YMinusPressed(lv_event_t *e);
static void HomeXYPressed(lv_event_t *e);
static void ZUpperPressed(lv_event_t *e);
static void HomeZPressed(lv_event_t *e);
static void ZLowerPressed(lv_event_t *e);
static void NozzleTempEntered(void *digits);
static void BedTempEntered(void *digits);
static void ChamberTempEntered(void *digits);
static void NozzleTempPressed(lv_event_t *e);
static void BedTempPressed(lv_event_t *e);
static float GetStep(void);
static void ShowStep(void);
static void ui_event_fanSlider(lv_event_t *e);
static void ShowModelFan(char percent);
static void ShowSideFan(char percent);
static void ShowBackFan(char percent);
static void ui_event_buttonLoad(lv_event_t *e);
static void ui_event_target(lv_event_t *e);
static void ui_event_targetTemp(lv_event_t *e);
static void FilamentTimedOut(lv_timer_t *timer);
static void FilamentHeatEntered(void *digits);
static void ShowFilamentTemps(int state);
static void ShowFilamentSteps(char show);
static void MarkPhaseButton(lv_obj_t *button, char reached);
static void MarkPhaseText(lv_obj_t *label, char reached);
static void MarkPhaseLine(lv_obj_t *line, unsigned int state);
static void SetPhaseTexts(char load);
static void LockFilamentButtons(bool lock);
static void CreateSpeedBox(void);
static void ShowSpeedBox(char show);
static void ShowFanButton(bool on);
static void PlaceSettings(void);
static void HideCheckTips(void);
static void ShowCheckTips(const lv_obj_t *anchor, int number, const lv_obj_t *box);
static void ShowDuration(void);
static bool IsAxisMoveShown(void);
static void ShowExtruder(bool full);
static void ShowExtruderMoves(char extrude);
static void PlaceTemps(void);
static void HideDetection(void);
static void PlaceFanHelp(void);
static void HideOtherFans(void);
static void SelectTab(int tab);
static void BedWaitKept(void);
static void BedWaitDropped(void);

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int page = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (page) {
        case 0:
            ChangePage(PAGE_PRINT_HOME);
            break;
        case 1:
            ChangePage(PAGE_AXIS_MOVE);
            break;
        case 2:
            ChangePage(PAGE_FILE_MANAGE);
            break;
        case 3:
            ChangePage(PAGE_SETTINGS);
            break;
        case 4:
            ChangePage(PAGE_CUSTOMER_SERVICE);
            break;
        default:
            break;
        }
    }
}

static void ui_event_nozzle(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        NozzlePressed(e);
    }
}

static void ui_event_bed(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        BedPressed(e);
    }
}

static void ui_event_fans(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:513", "change coolfanpage");
        bool hidden = lv_obj_has_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
        if (hidden) {
            lv_obj_clear_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ui_event_chamber(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ChamberPressed(e);
    }
}

void AxisMoveSelectTab(int tab)
{
    SelectTab(tab);
}

static void AskAiState(lv_timer_t *timer)
{
    (void)timer;
    GetPrinterItem(UI_GET_AI_CONTROL_PARA, 2, "1");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "5");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "a");
}

static void ui_event_tab(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *tab = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:549", "title page %s", tab);
        if (strcmp(tab, "0") == 0) {
            SelectTab(1);
            if (axisTabFilled == 0) {
                axisTabFilled = 1;
                ShowModelFan(modelFan);
                ShowSideFan(sideFan);
                ShowBackFan(backFan);
                ShowFanButton(fanSwitchOn != 0);
                AxisMoveShowPrintSpeed();
            }
        } else if (strcmp(tab, "1") == 0) {
            SelectTab(2);
            if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
                deviceModel == 1017 || deviceModel == 1018) {
                ColorBoxShowNozzleFilament(!IsFilamentSensorEmpty());
            }
        } else if (strcmp(tab, "2") == 0) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:579", "load the AI title");
            lv_timer_t *timer = lv_timer_create(AskAiState, 50, NULL);
            lv_timer_set_repeat_count(timer, 1);
            SelectTab(3);
            lv_obj_add_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN);
        } else {
            SelectTab(4);
        }
    }
}

static void ui_event_motorsOff(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        MotorsOffPressed(e);
    }
}

void AxisMoveModelFanEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ModelFanPressed(e);
    }
}

static void ui_event_step1(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        Step1Pressed(e);
    }
}

static void ui_event_step10(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        Step10Pressed(e);
    }
}

static void ui_event_step30(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        Step30Pressed(e);
    }
}

static void ui_event_xMinus(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        XMinusPressed(e);
    }
}

static void ui_event_xPlus(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        XPlusPressed(e);
    }
}

static void ui_event_yPlus(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        YPlusPressed(e);
    }
}

static void ui_event_yMinus(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        YMinusPressed(e);
    }
}

static void ui_event_homeXY(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        HomeXYPressed(e);
    }
}

static void ui_event_zUpper(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ZUpperPressed(e);
    }
}

static void ui_event_homeZ(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        HomeZPressed(e);
    }
}

static void ui_event_zLower(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ZLowerPressed(e);
    }
}

static void ui_event_extruder(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *direction = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:691", "axispage E button click:%s", direction);
        if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
             deviceModel == 1017 || deviceModel == 1018) &&
            !systemState.motorLoss) {
            ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
            return;
        }
        if (!IsPrintIdle() && !IsPrintPaused()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:708", "filament action %d", filamentAction);
        if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
             deviceModel == 1017 || deviceModel == 1018)) {
            if (IsFilamentMoving()) {
                ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
                return;
            }
        } else if (filamentAction != 0) {
            ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        if (systemState.nozzleTemp < 170) {
            ShowMsgbox(textPleaseHeatTheNozzleToThe[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        char text[30] = {0};
        if (atoi(direction) == 1) {
            snprintf(text, sizeof(text), "E%s%.3f F%d", "-", 5.0, 360);
        } else {
            snprintf(text, sizeof(text), "E%s%.3f F%d", "+", 5.0, 360);
        }
        SetPrinterItem(UI_SET_CONTROL_AXIS_MOVE, strlen(text), text);
    } else if (code == LV_EVENT_PRESSED) {
        if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
             deviceModel == 1017 || deviceModel == 1018) &&
            !systemState.motorLoss) {
            return;
        }
        if (!IsPrintIdle() && !IsPrintPaused()) {
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:765", "pressed filament action %d", filamentAction);
        if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
             deviceModel == 1017 || deviceModel == 1018)) {
            if (IsFilamentMoving()) {
                return;
            }
        } else if (filamentAction != 0) {
            return;
        }
        if (systemState.nozzleTemp < 170) {
            return;
        }
        ShowExtruderMoves(atoi(direction) != 1);
    }
}

static void AskState(lv_timer_t *timer)
{
    (void)timer;
    CmdGetQuietMode();
    CmdGetPrintSpeed();
    CmdGetHomedAxes();
    GetPrinterItem(UI_GET_AI_CONTROL_PARA, 2, "1");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "5");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "a");
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "d");
    if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
         deviceModel == 1017 || deviceModel == 1018) &&
        IsPrintIdle()) {
        CmdAskBinding();
    }
    CmdGetBedWait();
}

static void PageLeft(lv_timer_t *timer)
{
    (void)timer;
    HideCheckTips();
    if (panelBedWaitTips != NULL && !lv_obj_has_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelFans != NULL && !lv_obj_has_flag(panelFans, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
    }
    ShowSpeedBox(0);
    CloseMaterialInfo();
    CloseMaterialEdit();
    ColorBoxHideSettings();
}

static void ui_event_screen_AxisMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        lv_timer_t *timer = lv_timer_create(AskState, 200, NULL);
        lv_timer_set_repeat_count(timer, 1);
        axisTabFilled = 0;
        if (currentTab == 2) {
            if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
                deviceModel == 1017 || deviceModel == 1018) {
                ColorBoxShowNozzleFilament(!IsFilamentSensorEmpty());
            }
        } else if (currentTab == 1) {
            AxisMoveShowBedTemp(bedNow, bedTargetNow);
            AxisMoveShowNozzleTemp(nozzleNow, nozzleTargetNow);
            if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
                deviceModel == 1017 || deviceModel == 1018) {
                AxisMoveShowChamberTemp(chamberNow, chamberTarget);
            }
            axisTabFilled = 1;
            ShowModelFan(modelFan);
            ShowSideFan(sideFan);
            ShowBackFan(backFan);
            ShowFanButton(fanSwitchOn != 0);
            ShowExtruder(!IsFilamentSensorEmpty());
            AxisMoveShowPrintSpeed();
        }
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        axisTabFilled = 0;
        lv_timer_t *timer = lv_timer_create(PageLeft, 400, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

void AxisMoveNozzleTempEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        NozzleTempPressed(e);
    }
}

void AxisMoveBedTempEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        BedTempPressed(e);
    }
}

static void ui_event_speed(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:897", "speed mode clicked\n");
        if (panelFans != NULL && lv_obj_is_visible(panelFans)) {
            lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
        }
        ShowSpeedBox(1);
    }
}

static void ui_event_sensitivity(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:912", "AI mode change");
        DetectionAIShowHelp(aiState.flowSwitch);
        HideSideBar();
    }
}

static void ui_event_checkboxPause(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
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
            logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:935", "AI pause print mode open");
            CmdSetAiPausePrint(1);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:940", "AI pause print mode close");
        CmdSetAiPausePrint(0);
    }
}

static void ui_event_switchFlowRatio(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        bool on = lv_obj_has_state(switchFlowRatio, LV_STATE_CHECKED);
        CmdSetAiFlowCalibration(on);
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:952", "flow percent calibration flag %d", on);
    }
}

static void BedWaitKept(void)
{
    CloseSelftestMsgbox();
}

static void BedWaitDropped(void)
{
    CloseSelftestMsgbox();
    AxisMoveShowBedWait(0);
    CmdSetBedWait(0);
}

static void ui_event_switchBedWait(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        bool on = lv_obj_has_state(switchBedWait, LV_STATE_CHECKED);
        if (!on) {
            int language = GetLanguage();
            AxisMoveShowBedWait(1);
            MsgboxAction actions[2] = {BedWaitKept, BedWaitDropped};
            ShowSelftestMsgbox(textTips[language], textWhenDisabledHeatedBedDeformationCalibration[language],
                               textCancel_1[language], textDisable[language], actions);
            return;
        }
        AxisMoveShowBedWait(!on);
        CmdSetBedWait(on);
    }
}

static void ui_event_bedWaitHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (lv_obj_has_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_clear_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ui_event_bedWaitTips(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && !lv_obj_has_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_switchWaste(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        bool on = lv_obj_has_state(switchWaste, LV_STATE_CHECKED);
        char text[8] = {0};
        snprintf(text, sizeof(text), "8%d", on);
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1029", "WasteDetection flag: %s", text);
        SetPrinterItem(UI_SET_AI_CONTROL_PARA, strlen(text) + 1, text);
    }
}

static void ui_event_switchPressureAdvance(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        bool on = lv_obj_has_state(switchPressureAdvance, LV_STATE_CHECKED);
        CmdSetAiFlowCheck(on);
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1041", " flowcalibration detection flag %d", on);
    }
}

static void ui_event_switchDetection(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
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
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1066", "ai detection flag %d", on);
    }
}

static void ui_event_buttonStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1077",
                     "manualtest page:machine state is print %d,don't start the print", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (lv_obj_has_state(checkboxCutter, LV_STATE_CHECKED) && GetDeviceState().materialDetector[0] == 0) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1088",
                     "There is material available, prompt to return the material， %d",
                     GetDeviceState().materialDetector[0]);
            ShowMsgbox(textFilamentDetectedInExtruderPleaseUnload_1[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        if (lv_obj_has_state(checkboxBelts, LV_STATE_CHECKED) && hasBeltTension &&
            !lv_obj_has_flag(checkboxBelts, LV_OBJ_FLAG_HIDDEN) &&
            (!lv_obj_has_state(checkboxCutter, LV_STATE_CHECKED) ||
             !lv_obj_has_state(checkboxShaping, LV_STATE_CHECKED))) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1098",
                     "The belt tensioning must be combined with cutter calibration and input shaping");
            ShowMsgbox(textBeltTensioningMustBeDoneTogether[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1103",
                 "manualtest page:machine state is print %d,start the manualtest", systemState.printState);
        int checks[4] = {0};
        int count = 0;
        if (lv_obj_has_state(checkboxLeveling, LV_STATE_CHECKED) &&
            !lv_obj_has_flag(checkboxLeveling, LV_OBJ_FLAG_HIDDEN)) {
            checks[count++] = CHECK_LEVELING;
        }
        if (lv_obj_has_state(checkboxBelts, LV_STATE_CHECKED) && hasBeltTension &&
            !lv_obj_has_flag(checkboxBelts, LV_OBJ_FLAG_HIDDEN)) {
            checks[count++] = CHECK_BELTS;
        }
        if (lv_obj_has_state(checkboxCutter, LV_STATE_CHECKED) &&
            !lv_obj_has_flag(checkboxCutter, LV_OBJ_FLAG_HIDDEN)) {
            checks[count++] = CHECK_CUTTER;
        }
        if (lv_obj_has_state(checkboxShaping, LV_STATE_CHECKED) &&
            !lv_obj_has_flag(checkboxShaping, LV_OBJ_FLAG_HIDDEN)) {
            checks[count++] = CHECK_SHAPING;
        }
        if (count == 0) {
            return;
        }
        if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
             deviceModel == 1017 || deviceModel == 1018) &&
            !systemState.motorLoss) {
            ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
            return;
        }
        SelftestAllSetChecks(checks, count);
        ChangePage(PAGE_SELFTEST_ALL);
    }
}

static void ui_event_checkboxBelts(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (lv_obj_has_state(checkboxBelts, LV_STATE_CHECKED)) {
            lv_obj_add_state(checkboxCutter, LV_STATE_CHECKED);
            lv_obj_add_state(checkboxShaping, LV_STATE_CHECKED);
        }
        ShowDuration();
    }
}

static void ui_event_calibrationChoice(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowDuration();
    }
}

static void ui_event_fanHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && panelFanHelp != NULL) {
        lv_obj_clear_flag(panelFanHelp, LV_OBJ_FLAG_HIDDEN);
        HideSideBar();
    }
}

static void ui_event_fanHelpClose(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED && panelFanHelp != NULL) {
        lv_obj_add_flag(panelFanHelp, LV_OBJ_FLAG_HIDDEN);
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:1187", "----- MovePageFanTipsBgPanelClicked");
        ShowSideBar();
    }
}

static void ui_event_checkHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    void *box = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        int number = 0;
        if (target == panelBeltsHelp) {
            number = 2;
        } else if (target == panelCutterHelp) {
            number = 3;
        } else if (target == panelShapingHelp) {
            number = 4;
        } else {
            number = 2;
        }
        ShowCheckTips(target, number, box);
    }
}

void ui_screen_AxisMove_screen_init(void)
{
    ui_screen_AxisMove = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_AxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_screen_AxisMove, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_screen_AxisMove, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_blend_mode(ui_screen_AxisMove, LV_BLEND_MODE_NORMAL, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNavigation = lv_obj_create(ui_screen_AxisMove);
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
    lv_obj_set_style_border_side(buttonHome, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonHome, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHome, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHome, 2, LV_PART_MAIN | LV_STATE_PRESSED);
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
    panelTabs = lv_obj_create(ui_screen_AxisMove);
    lv_obj_set_width(panelTabs, 720);
    lv_obj_set_height(panelTabs, 50);
    lv_obj_set_x(panelTabs, 80);
    lv_obj_set_y(panelTabs, 0);
    lv_obj_add_flag(panelTabs, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelTabs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTabs, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTabs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelTabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelTabs, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisLeft = lv_img_create(panelTabs);
    char pathLeft[256] = {0};
    snprintf(pathLeft, sizeof(pathLeft), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageAxisLeft, pathLeft);
    lv_obj_set_width(imageAxisLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageAxisLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageAxisLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAxisLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelAxisTab = lv_obj_create(panelTabs);
    lv_obj_set_width(panelAxisTab, LV_SIZE_CONTENT);
    lv_obj_set_height(panelAxisTab, 46);
    lv_obj_add_flag(panelAxisTab, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelAxisTab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_side(panelAxisTab, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelAxisTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelAxisTab, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAxisTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelAxisTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelAxisTab = lv_label_create(panelAxisTab);
    lv_obj_set_width(labelAxisTab, LV_SIZE_CONTENT);
    lv_obj_set_height(labelAxisTab, 30);
    lv_obj_set_align(labelAxisTab, LV_ALIGN_CENTER);
    lv_label_set_text(labelAxisTab, textAxisTemp[GetLanguage()]);
    lv_obj_set_style_text_color(labelAxisTab, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAxisTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAxisTab, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelAxisTab, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisRight = lv_img_create(panelTabs);
    char pathRight[256] = {0};
    snprintf(pathRight, sizeof(pathRight), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageAxisRight, pathRight);
    lv_obj_set_width(imageAxisRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageAxisRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageAxisRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageAxisRight, LV_OBJ_FLAG_SCROLLABLE);
    imageFilamentLeft = lv_img_create(panelTabs);
    memset(pathLeft, 0, sizeof(pathLeft));
    snprintf(pathLeft, sizeof(pathLeft), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageFilamentLeft, pathLeft);
    lv_obj_set_width(imageFilamentLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFilamentLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageFilamentLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFilamentLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelFilamentTab = lv_obj_create(panelTabs);
    lv_obj_set_width(panelFilamentTab, LV_SIZE_CONTENT);
    lv_obj_set_height(panelFilamentTab, 46);
    lv_obj_clear_flag(panelFilamentTab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panelFilamentTab, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(panelFilamentTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilamentTab, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilamentTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilamentTab, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelFilamentTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFilamentTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFilamentTab = lv_label_create(panelFilamentTab);
    lv_obj_set_width(labelFilamentTab, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFilamentTab, 30);
    lv_obj_set_align(labelFilamentTab, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelFilamentTab, LV_LABEL_LONG_SCROLL_CIRCULAR);
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
        deviceModel == 1017 || deviceModel == 1018) {
        lv_label_set_text(labelFilamentTab, textFilament_1[GetLanguage()]);
    } else {
        lv_label_set_text(labelFilamentTab, textExtrudeRetract[GetLanguage()]);
    }
    lv_obj_set_style_text_color(labelFilamentTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFilamentTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFilamentTab, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFilamentRight = lv_img_create(panelTabs);
    memset(pathRight, 0, sizeof(pathRight));
    snprintf(pathRight, sizeof(pathRight), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageFilamentRight, pathRight);
    lv_obj_set_width(imageFilamentRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFilamentRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageFilamentRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFilamentRight, LV_OBJ_FLAG_SCROLLABLE);
    imageSettingsLeft = lv_img_create(panelTabs);
    memset(pathLeft, 0, sizeof(pathLeft));
    snprintf(pathLeft, sizeof(pathLeft), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageSettingsLeft, pathLeft);
    lv_obj_set_width(imageSettingsLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSettingsLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageSettingsLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettingsLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelSettingsTab = lv_obj_create(panelTabs);
    lv_obj_set_width(panelSettingsTab, LV_SIZE_CONTENT);
    lv_obj_set_height(panelSettingsTab, 46);
    lv_obj_clear_flag(panelSettingsTab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panelSettingsTab, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(panelSettingsTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSettingsTab, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSettingsTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSettingsTab, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelSettingsTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSettingsTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSettingsTab = lv_label_create(panelSettingsTab);
    lv_obj_set_width(labelSettingsTab, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSettingsTab, 30);
    lv_obj_set_align(labelSettingsTab, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelSettingsTab, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelSettingsTab, textCooling_1[GetLanguage()]);
    lv_obj_set_style_text_color(labelSettingsTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSettingsTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSettingsTab, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSettingsRight = lv_img_create(panelTabs);
    memset(pathRight, 0, sizeof(pathRight));
    snprintf(pathRight, sizeof(pathRight), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageSettingsRight, pathRight);
    lv_obj_set_width(imageSettingsRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSettingsRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageSettingsRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSettingsRight, LV_OBJ_FLAG_SCROLLABLE);
    imageCalibrationLeft = lv_img_create(panelTabs);
    memset(pathLeft, 0, sizeof(pathLeft));
    snprintf(pathLeft, sizeof(pathLeft), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageCalibrationLeft, pathLeft);
    lv_obj_set_width(imageCalibrationLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageCalibrationLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageCalibrationLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCalibrationLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelCalibrationTab = lv_obj_create(panelTabs);
    lv_obj_set_width(panelCalibrationTab, LV_SIZE_CONTENT);
    lv_obj_set_height(panelCalibrationTab, 46);
    lv_obj_clear_flag(panelCalibrationTab, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panelCalibrationTab, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(panelCalibrationTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelCalibrationTab, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCalibrationTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCalibrationTab, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelCalibrationTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCalibrationTab, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCalibrationTab = lv_label_create(panelCalibrationTab);
    lv_obj_set_width(labelCalibrationTab, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCalibrationTab, 30);
    lv_obj_set_align(labelCalibrationTab, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelCalibrationTab, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelCalibrationTab, textCalibration_2[GetLanguage()]);
    lv_obj_set_style_text_color(labelCalibrationTab, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCalibrationTab, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCalibrationTab, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageCalibrationRight = lv_img_create(panelTabs);
    memset(pathRight, 0, sizeof(pathRight));
    snprintf(pathRight, sizeof(pathRight), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageCalibrationRight, pathRight);
    lv_obj_set_width(imageCalibrationRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageCalibrationRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageCalibrationRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCalibrationRight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_opa(imageAxisLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageAxisRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageFilamentLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageFilamentRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageSettingsLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageSettingsRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageCalibrationLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageCalibrationRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelAxis = lv_obj_create(ui_screen_AxisMove);
    lv_obj_set_width(panelAxis, 720);
    lv_obj_set_height(panelAxis, 430);
    lv_obj_align(panelAxis, LV_ALIGN_TOP_LEFT, 80, 50);
    lv_obj_clear_flag(panelAxis, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelAxis, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelAxis, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAxis, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelAxis, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelAxis, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTemps = lv_obj_create(panelAxis);
    lv_obj_set_width(panelTemps, 161);
    lv_obj_set_height(panelTemps, 409);
    lv_obj_align(panelTemps, LV_ALIGN_TOP_LEFT, 19, 10);
    lv_obj_clear_flag(panelTemps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelTemps, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTemps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTemps, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTemps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTemps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTemps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNozzle = lv_obj_create(panelTemps);
    lv_obj_set_width(panelNozzle, 161);
    lv_obj_set_height(panelNozzle, 65);
    lv_obj_align(panelNozzle, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(panelNozzle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNozzle, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzle, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzle, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelNozzle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelNozzle, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelNozzle, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelNozzle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelNozzle, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelNozzle, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    imageNozzle = lv_img_create(panelNozzle);
    lv_img_set_src(imageNozzle, &ui_img_shared_33x33);
    lv_obj_set_width(imageNozzle, 33);
    lv_obj_set_height(imageNozzle, 33);
    lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzle, LV_OBJ_FLAG_SCROLLABLE);
    labelNozzle = lv_label_create(panelNozzle);
    lv_obj_set_width(labelNozzle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzle, LV_SIZE_CONTENT);
    lv_label_set_text(labelNozzle, "");
    lv_obj_set_style_text_color(labelNozzle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleUnit = lv_label_create(panelNozzle);
    lv_obj_set_width(labelNozzleUnit, 25);
    lv_obj_set_height(labelNozzleUnit, 22);
    lv_label_set_text(labelNozzleUnit, "°C");
    lv_obj_set_style_text_color(labelNozzleUnit, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNozzleHeating = lv_obj_create(panelTemps);
    lv_obj_set_width(panelNozzleHeating, 160);
    lv_obj_set_height(panelNozzleHeating, 65);
    lv_obj_align(panelNozzleHeating, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(panelNozzleHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNozzleHeating, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNozzleHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzleHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNozzleHeating, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelNozzleHeating, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelNozzleHeating, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelNozzleHeating, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelNozzleHeating, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelNozzleHeating, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelNozzleHeating, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    imageNozzleHeating = lv_img_create(panelNozzleHeating);
    lv_img_set_src(imageNozzleHeating, &ui_img_shared_28x29);
    lv_obj_set_width(imageNozzleHeating, 28);
    lv_obj_set_height(imageNozzleHeating, 28);
    lv_obj_set_x(imageNozzleHeating, 29);
    lv_obj_set_y(imageNozzleHeating, -9);
    lv_obj_add_flag(imageNozzleHeating, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzleHeating, LV_OBJ_FLAG_SCROLLABLE);
    labelNozzleHeatingTemp = lv_label_create(panelNozzleHeating);
    lv_obj_set_width(labelNozzleHeatingTemp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzleHeatingTemp, LV_SIZE_CONTENT);
    lv_label_set_text(labelNozzleHeatingTemp, "");
    lv_obj_set_style_text_color(labelNozzleHeatingTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleHeatingTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleHeatingTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleHeatingTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageNozzleArrow = lv_img_create(panelNozzleHeating);
    lv_img_set_src(imageNozzleArrow, &ui_img_shared_16x15);
    lv_obj_set_width(imageNozzleArrow, 16);
    lv_obj_set_height(imageNozzleArrow, 15);
    lv_obj_set_x(imageNozzleArrow, 24);
    lv_obj_set_y(imageNozzleArrow, 26);
    lv_obj_add_flag(imageNozzleArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzleArrow, LV_OBJ_FLAG_SCROLLABLE);
    labelNozzleTarget = lv_label_create(panelNozzleHeating);
    lv_obj_set_width(labelNozzleTarget, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNozzleTarget, LV_SIZE_CONTENT);
    lv_label_set_text(labelNozzleTarget, "");
    lv_obj_set_style_text_color(labelNozzleTarget, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleTarget, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleTarget, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNozzleHeatingUnit = lv_label_create(panelNozzleHeating);
    lv_obj_set_width(labelNozzleHeatingUnit, 25);
    lv_obj_set_height(labelNozzleHeatingUnit, 22);
    lv_label_set_text(labelNozzleHeatingUnit, "°C");
    lv_obj_set_style_text_color(labelNozzleHeatingUnit, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzleHeatingUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNozzleHeatingUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzleHeatingUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelNozzleHeating, LV_OBJ_FLAG_HIDDEN);
    panelLine1 = lv_obj_create(panelTemps);
    lv_obj_set_width(panelLine1, 150);
    lv_obj_set_height(panelLine1, 1);
    lv_obj_align(panelLine1, LV_ALIGN_TOP_LEFT, 5, 67);
    lv_obj_clear_flag(panelLine1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelLine1, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLine1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine1, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine1, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBed = lv_obj_create(panelTemps);
    lv_obj_set_width(panelBed, 161);
    lv_obj_set_height(panelBed, 65);
    lv_obj_align(panelBed, LV_ALIGN_TOP_LEFT, 0, 68);
    lv_obj_clear_flag(panelBed, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBed, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBed, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBed, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelBed, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelBed, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelBed, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelBed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelBed, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelBed, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    imageBed = lv_img_create(panelBed);
    lv_img_set_src(imageBed, &ui_img_AxisMove_32x32);
    lv_obj_set_width(imageBed, 28);
    lv_obj_set_height(imageBed, 28);
    lv_obj_set_x(imageBed, -10);
    lv_obj_set_y(imageBed, 3);
    lv_obj_add_flag(imageBed, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBed, LV_OBJ_FLAG_SCROLLABLE);
    labelBed = lv_label_create(panelBed);
    lv_obj_set_width(labelBed, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBed, 40);
    lv_label_set_text(labelBed, "20");
    lv_obj_set_style_text_color(labelBed, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBed, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBed, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBedUnit = lv_label_create(panelBed);
    lv_obj_set_width(labelBedUnit, 25);
    lv_obj_set_height(labelBedUnit, 22);
    lv_label_set_text(labelBedUnit, "°C");
    lv_obj_set_style_text_color(labelBedUnit, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBedHeating = lv_obj_create(panelTemps);
    lv_obj_set_width(panelBedHeating, 160);
    lv_obj_set_height(panelBedHeating, 62);
    lv_obj_align(panelBedHeating, LV_ALIGN_TOP_LEFT, 0, 69);
    lv_obj_clear_flag(panelBedHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBedHeating, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBedHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBedHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBedHeating, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelBedHeating, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelBedHeating, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelBedHeating, 1, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelBedHeating, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelBedHeating, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelBedHeating, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    imageBedHeating = lv_img_create(panelBedHeating);
    lv_img_set_src(imageBedHeating, &ui_img_AxisMove_28x28);
    lv_obj_set_width(imageBedHeating, 28);
    lv_obj_set_height(imageBedHeating, 28);
    lv_obj_set_x(imageBedHeating, 29);
    lv_obj_set_y(imageBedHeating, -9);
    lv_obj_add_flag(imageBedHeating, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBedHeating, LV_OBJ_FLAG_SCROLLABLE);
    labelBedHeatingTemp = lv_label_create(panelBedHeating);
    lv_obj_set_width(labelBedHeatingTemp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedHeatingTemp, LV_SIZE_CONTENT);
    lv_label_set_text(labelBedHeatingTemp, "");
    lv_obj_set_style_text_color(labelBedHeatingTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedHeatingTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedHeatingTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedHeatingTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageBedArrow = lv_img_create(panelBedHeating);
    lv_img_set_src(imageBedArrow, &ui_img_shared_16x15);
    lv_obj_set_width(imageBedArrow, 16);
    lv_obj_set_height(imageBedArrow, 15);
    lv_obj_set_x(imageBedArrow, 24);
    lv_obj_set_y(imageBedArrow, 26);
    lv_obj_add_flag(imageBedArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBedArrow, LV_OBJ_FLAG_SCROLLABLE);
    labelBedTarget = lv_label_create(panelBedHeating);
    lv_obj_set_width(labelBedTarget, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedTarget, LV_SIZE_CONTENT);
    lv_label_set_text(labelBedTarget, "");
    lv_obj_set_style_text_color(labelBedTarget, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedTarget, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedTarget, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBedHeatingUnit = lv_label_create(panelBedHeating);
    lv_obj_set_width(labelBedHeatingUnit, 25);
    lv_obj_set_height(labelBedHeatingUnit, 22);
    lv_label_set_text(labelBedHeatingUnit, "°C");
    lv_obj_set_style_text_color(labelBedHeatingUnit, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedHeatingUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedHeatingUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedHeatingUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBedHeating, LV_OBJ_FLAG_HIDDEN);
    panelLine2 = lv_obj_create(panelTemps);
    lv_obj_set_width(panelLine2, 150);
    lv_obj_set_height(panelLine2, 1);
    lv_obj_align(panelLine2, LV_ALIGN_TOP_LEFT, 5, 135);
    lv_obj_clear_flag(panelLine2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelLine2, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLine2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine2, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine2, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelChamber = lv_obj_create(panelTemps);
    lv_obj_set_width(panelChamber, 161);
    lv_obj_set_height(panelChamber, 65);
    lv_obj_align(panelChamber, LV_ALIGN_TOP_LEFT, 0, 136);
    lv_obj_clear_flag(panelChamber, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelChamber, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelChamber, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelChamber, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelChamber, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelChamber, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelChamber, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelChamber, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelChamber, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    imageChamber = lv_img_create(panelChamber);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "icon_chamber.png");
    lv_img_set_src(imageChamber, path);
    lv_obj_set_width(imageChamber, LV_SIZE_CONTENT);
    lv_obj_set_height(imageChamber, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageChamber, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageChamber, LV_OBJ_FLAG_SCROLLABLE);
    labelChamber = lv_label_create(panelChamber);
    lv_obj_set_width(labelChamber, LV_SIZE_CONTENT);
    lv_obj_set_height(labelChamber, LV_SIZE_CONTENT);
    lv_label_set_text(labelChamber, "");
    lv_obj_set_style_text_color(labelChamber, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelChamber, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChamber, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelChamberUnit = lv_label_create(panelChamber);
    lv_obj_set_width(labelChamberUnit, 25);
    lv_obj_set_height(labelChamberUnit, 22);
    lv_label_set_text(labelChamberUnit, "°C");
    lv_obj_set_style_text_color(labelChamberUnit, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChamberUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelChamberUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChamberUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
        deviceModel == 1017 || deviceModel == 1018) {
        if (deviceModel != 1015 && deviceModel != 1017) {
            lv_obj_add_flag(panelChamber, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(panelChamber, ui_event_chamber, LV_EVENT_CLICKED, NULL);
        }
        panelChamberHeating = lv_obj_create(panelTemps);
        lv_obj_set_width(panelChamberHeating, 160);
        lv_obj_set_height(panelChamberHeating, 65);
        lv_obj_align(panelChamberHeating, LV_ALIGN_TOP_LEFT, 0, 137);
        lv_obj_clear_flag(panelChamberHeating, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(panelChamberHeating, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelChamberHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panelChamberHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panelChamberHeating, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_color(panelChamberHeating, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_opa(panelChamberHeating, 255, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_border_width(panelChamberHeating, 1, LV_PART_MAIN | LV_STATE_PRESSED);
        lv_obj_set_style_pad_all(panelChamberHeating, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_flow(panelChamberHeating, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(panelChamberHeating, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                              LV_FLEX_ALIGN_CENTER);
        lv_obj_add_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
        if (deviceModel == 1015 || deviceModel == 1017) {
            lv_obj_clear_flag(panelChamberHeating, LV_OBJ_FLAG_CLICKABLE);
        }
        imageChamberHeating = lv_img_create(panelChamberHeating);
        memset(path, 0, sizeof(path));
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_chamber_heating.png");
        lv_img_set_src(imageChamberHeating, path);
        lv_obj_set_width(imageChamberHeating, LV_SIZE_CONTENT);
        lv_obj_set_height(imageChamberHeating, LV_SIZE_CONTENT);
        lv_obj_set_x(imageChamberHeating, -12);
        lv_obj_add_flag(imageChamberHeating, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageChamberHeating, LV_OBJ_FLAG_SCROLLABLE);
        labelChamberHeatingTemp = lv_label_create(panelChamberHeating);
        lv_obj_set_width(labelChamberHeatingTemp, LV_SIZE_CONTENT);
        lv_obj_set_height(labelChamberHeatingTemp, 32);
        lv_label_set_text(labelChamberHeatingTemp, "00");
        lv_obj_set_style_text_color(labelChamberHeatingTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelChamberHeatingTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelChamberHeatingTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelChamberHeatingTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        imageChamberArrow = lv_img_create(panelChamberHeating);
        lv_img_set_src(imageChamberArrow, &ui_img_shared_16x15);
        lv_obj_set_width(imageChamberArrow, 16);
        lv_obj_set_height(imageChamberArrow, 15);
        lv_obj_add_flag(imageChamberArrow, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageChamberArrow, LV_OBJ_FLAG_SCROLLABLE);
        labelChamberTarget = lv_label_create(panelChamberHeating);
        lv_obj_set_width(labelChamberTarget, LV_SIZE_CONTENT);
        lv_obj_set_height(labelChamberTarget, 32);
        lv_label_set_text(labelChamberTarget, "00");
        lv_obj_set_style_text_color(labelChamberTarget, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelChamberTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelChamberTarget, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelChamberTarget, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelChamberHeatingUnit = lv_label_create(panelChamberHeating);
        lv_obj_set_width(labelChamberHeatingUnit, 25);
        lv_obj_set_height(labelChamberHeatingUnit, 22);
        lv_label_set_text(labelChamberHeatingUnit, "°C");
        lv_obj_set_style_text_color(labelChamberHeatingUnit, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelChamberHeatingUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelChamberHeatingUnit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelChamberHeatingUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(panelChamberHeating, ui_event_chamber, LV_EVENT_CLICKED, NULL);
    }
    panelLine3 = lv_obj_create(panelTemps);
    lv_obj_set_width(panelLine3, 150);
    lv_obj_set_height(panelLine3, 1);
    lv_obj_align(panelLine3, LV_ALIGN_TOP_LEFT, 5, 203);
    lv_obj_clear_flag(panelLine3, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelLine3, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLine3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine3, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine3, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSpeed = lv_obj_create(panelTemps);
    lv_obj_set_width(panelSpeed, 160);
    lv_obj_set_height(panelSpeed, 65);
    lv_obj_align(panelSpeed, LV_ALIGN_TOP_LEFT, 0, 205);
    lv_obj_clear_flag(panelSpeed, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelSpeed, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSpeed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSpeed, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSpeed, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelSpeed, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelSpeed, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelSpeed, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelSpeed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelSpeed, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelSpeed, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    char pathSpeed[256] = {0};
    snprintf(pathSpeed, sizeof(pathSpeed), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "speed_mode.png");
    imageSpeed = lv_img_create(panelSpeed);
    lv_img_set_src(imageSpeed, pathSpeed);
    lv_obj_set_width(imageSpeed, 26);
    lv_obj_set_height(imageSpeed, 16);
    lv_obj_add_flag(imageSpeed, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageSpeed, LV_OBJ_FLAG_SCROLLABLE);
    labelSpeed = lv_label_create(panelSpeed);
    lv_obj_set_width(labelSpeed, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSpeed, 29);
    lv_label_set_recolor(labelSpeed, 1);
    lv_label_set_text(labelSpeed, "100#83868b %#");
    lv_obj_set_style_text_color(labelSpeed, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSpeed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSpeed, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSpeed, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelSpeed, LV_LABEL_LONG_WRAP);
    panelLine4 = lv_obj_create(panelTemps);
    lv_obj_set_width(panelLine4, 150);
    lv_obj_set_height(panelLine4, 1);
    lv_obj_align(panelLine4, LV_ALIGN_TOP_LEFT, 5, 271);
    lv_obj_clear_flag(panelLine4, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelLine4, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLine4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine4, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine4, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelMotorsOff = lv_obj_create(panelTemps);
    lv_obj_set_width(panelMotorsOff, 160);
    lv_obj_set_height(panelMotorsOff, 65);
    lv_obj_align(panelMotorsOff, LV_ALIGN_TOP_LEFT, 0, 273);
    lv_obj_clear_flag(panelMotorsOff, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelMotorsOff, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMotorsOff, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelMotorsOff, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelMotorsOff, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelMotorsOff, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelMotorsOff, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelMotorsOff, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(panelMotorsOff, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageMotorsOff = lv_img_create(panelMotorsOff);
    lv_img_set_src(imageMotorsOff, &ui_img_AxisMove_33x33);
    lv_obj_set_width(imageMotorsOff, 33);
    lv_obj_set_height(imageMotorsOff, 33);
    lv_obj_align(imageMotorsOff, LV_ALIGN_LEFT_MID, 23, 0);
    lv_obj_add_flag(imageMotorsOff, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageMotorsOff, LV_OBJ_FLAG_SCROLLABLE);
    labelMotorsOff = lv_label_create(panelMotorsOff);
    lv_obj_set_width(labelMotorsOff, LV_SIZE_CONTENT);
    lv_obj_set_height(labelMotorsOff, LV_SIZE_CONTENT);
    lv_obj_align(labelMotorsOff, LV_ALIGN_LEFT_MID, 65, 0);
    lv_label_set_text(labelMotorsOff, "OFF");
    lv_obj_set_style_text_color(labelMotorsOff, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelMotorsOff, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelMotorsOff, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMotorsOff, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelLine5 = lv_obj_create(panelTemps);
    lv_obj_set_width(panelLine5, 150);
    lv_obj_set_height(panelLine5, 1);
    lv_obj_align(panelLine5, LV_ALIGN_TOP_LEFT, 5, 339);
    lv_obj_clear_flag(panelLine5, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelLine5, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLine5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine5, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine5, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine5, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFanButton = lv_obj_create(panelTemps);
    lv_obj_set_width(panelFanButton, 160);
    lv_obj_set_height(panelFanButton, 65);
    lv_obj_align(panelFanButton, LV_ALIGN_TOP_LEFT, 0, 340);
    lv_obj_add_flag(panelFanButton, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelFanButton, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelFanButton, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFanButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFanButton, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFanButton, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelFanButton, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelFanButton, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelFanButton, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelFanButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFanButton = lv_img_create(panelFanButton);
    memset(path, 0, sizeof(path));
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "axiscoolpagefan.png");
    lv_img_set_src(imageFanButton, path);
    lv_obj_set_width(imageFanButton, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFanButton, LV_SIZE_CONTENT);
    lv_obj_set_align(imageFanButton, LV_ALIGN_CENTER);
    lv_obj_add_flag(imageFanButton, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFanButton, LV_OBJ_FLAG_SCROLLABLE);
    panelSteps = lv_obj_create(panelAxis);
    lv_obj_set_width(panelSteps, 378);
    lv_obj_set_height(panelSteps, 54);
    lv_obj_align(panelSteps, LV_ALIGN_TOP_LEFT, 198, 26);
    lv_obj_clear_flag(panelSteps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSteps, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSteps, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSteps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSteps, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStep1 = lv_btn_create(panelSteps);
    lv_obj_set_width(buttonStep1, 126);
    lv_obj_set_height(buttonStep1, 54);
    lv_obj_align(buttonStep1, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(buttonStep1, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStep1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStep1, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStep1, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStep1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStep1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStep1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStep1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonStep1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStep1 = lv_label_create(buttonStep1);
    lv_obj_set_width(labelStep1, 90);
    lv_obj_set_height(labelStep1, 35);
    lv_obj_align(labelStep1, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelStep1, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelStep1, "1mm");
    lv_obj_set_style_text_align(labelStep1, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStep1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStep10 = lv_btn_create(panelSteps);
    lv_obj_set_width(buttonStep10, 126);
    lv_obj_set_height(buttonStep10, 54);
    lv_obj_align(buttonStep10, LV_ALIGN_TOP_LEFT, 126, 0);
    lv_obj_add_flag(buttonStep10, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStep10, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStep10, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStep10, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStep10, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStep10, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStep10, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStep10, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonStep10, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStep10 = lv_label_create(buttonStep10);
    lv_obj_set_width(labelStep10, 90);
    lv_obj_set_height(labelStep10, 35);
    lv_obj_align(labelStep10, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelStep10, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelStep10, "10mm");
    lv_obj_set_style_text_align(labelStep10, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStep10, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStep30 = lv_btn_create(panelSteps);
    lv_obj_set_width(buttonStep30, 126);
    lv_obj_set_height(buttonStep30, 54);
    lv_obj_align(buttonStep30, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(buttonStep30, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStep30, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStep30, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStep30, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStep30, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStep30, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStep30, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStep30, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonStep30, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStep30 = lv_label_create(buttonStep30);
    lv_obj_set_width(labelStep30, 90);
    lv_obj_set_height(labelStep30, 35);
    lv_obj_align(labelStep30, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelStep30, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelStep30, "30mm");
    lv_obj_set_style_text_align(labelStep30, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStep30, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelXY = lv_obj_create(panelAxis);
    lv_obj_set_width(panelXY, 294);
    lv_obj_set_height(panelXY, 294);
    lv_obj_align(panelXY, LV_ALIGN_TOP_LEFT, 204, 99);
    lv_obj_clear_flag(panelXY, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelXY, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelXY, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(panelXY, &ui_img_AxisMove_277x277, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelXY, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelXY, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonXMinus = lv_btn_create(panelXY);
    lv_obj_set_width(buttonXMinus, 70);
    lv_obj_set_height(buttonXMinus, 180);
    lv_obj_align(buttonXMinus, LV_ALIGN_LEFT_MID, 8, 0);
    lv_obj_add_flag(buttonXMinus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonXMinus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonXMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonXMinus, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonXMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonXMinus, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonXMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonXMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_x(buttonXMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_y(buttonXMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonXMinus, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(buttonXMinus, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    labelXMinus = lv_label_create(buttonXMinus);
    lv_obj_set_width(labelXMinus, LV_SIZE_CONTENT);
    lv_obj_set_height(labelXMinus, LV_SIZE_CONTENT);
    lv_obj_set_align(labelXMinus, LV_ALIGN_CENTER);
    lv_label_set_text(labelXMinus, "X-");
    lv_obj_set_style_text_font(labelXMinus, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelXMinus, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(labelXMinus, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonXPlus = lv_btn_create(panelXY);
    lv_obj_set_width(buttonXPlus, 70);
    lv_obj_set_height(buttonXPlus, 180);
    lv_obj_align(buttonXPlus, LV_ALIGN_RIGHT_MID, -8, 0);
    lv_obj_add_flag(buttonXPlus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonXPlus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonXPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonXPlus, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonXPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonXPlus, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonXPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonXPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_x(buttonXPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_y(buttonXPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonXPlus, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(buttonXPlus, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    labelXPlus = lv_label_create(buttonXPlus);
    lv_obj_set_width(labelXPlus, LV_SIZE_CONTENT);
    lv_obj_set_height(labelXPlus, LV_SIZE_CONTENT);
    lv_obj_set_align(labelXPlus, LV_ALIGN_CENTER);
    lv_label_set_text(labelXPlus, "X+");
    lv_obj_set_style_text_font(labelXPlus, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonYPlus = lv_btn_create(panelXY);
    lv_obj_set_width(buttonYPlus, 180);
    lv_obj_set_height(buttonYPlus, 70);
    lv_obj_align(buttonYPlus, LV_ALIGN_TOP_MID, 0, 8);
    lv_obj_add_flag(buttonYPlus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonYPlus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonYPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonYPlus, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonYPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonYPlus, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonYPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonYPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_x(buttonYPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_y(buttonYPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonYPlus, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(buttonYPlus, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    labelYPlus = lv_label_create(buttonYPlus);
    lv_obj_set_width(labelYPlus, LV_SIZE_CONTENT);
    lv_obj_set_height(labelYPlus, LV_SIZE_CONTENT);
    lv_obj_set_align(labelYPlus, LV_ALIGN_CENTER);
    lv_label_set_text(labelYPlus, "Y+");
    lv_obj_set_style_text_font(labelYPlus, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonYMinus = lv_btn_create(panelXY);
    lv_obj_set_width(buttonYMinus, 180);
    lv_obj_set_height(buttonYMinus, 70);
    lv_obj_align(buttonYMinus, LV_ALIGN_BOTTOM_MID, 0, -8);
    lv_obj_add_flag(buttonYMinus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonYMinus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonYMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonYMinus, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonYMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonYMinus, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonYMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonYMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_x(buttonYMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_y(buttonYMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonYMinus, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(buttonYMinus, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    labelYMinus = lv_label_create(buttonYMinus);
    lv_obj_set_width(labelYMinus, LV_SIZE_CONTENT);
    lv_obj_set_height(labelYMinus, LV_SIZE_CONTENT);
    lv_obj_set_align(labelYMinus, LV_ALIGN_CENTER);
    lv_label_set_text(labelYMinus, "Y-");
    lv_obj_set_style_text_font(labelYMinus, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelYMinus, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(labelYMinus, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonHomeXY = lv_btn_create(panelXY);
    lv_obj_set_width(buttonHomeXY, 108);
    lv_obj_set_height(buttonHomeXY, 108);
    lv_obj_align(buttonHomeXY, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(buttonHomeXY, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonHomeXY, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonHomeXY, 53, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonHomeXY, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonHomeXY, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonHomeXY, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonHomeXY, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonHomeXY, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_x(buttonHomeXY, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_ofs_y(buttonHomeXY, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonHomeXY, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHomeXY, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHomeXY, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonHomeXY, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_color(buttonHomeXY, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(buttonHomeXY, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    labelHomeXY = lv_label_create(buttonHomeXY);
    lv_obj_set_width(labelHomeXY, LV_SIZE_CONTENT);
    lv_obj_set_height(labelHomeXY, LV_SIZE_CONTENT);
    lv_obj_set_x(labelHomeXY, 0);
    lv_obj_set_y(labelHomeXY, 2);
    lv_obj_set_align(labelHomeXY, LV_ALIGN_CENTER);
    lv_label_set_text(labelHomeXY, "XY");
    lv_obj_set_style_text_color(labelHomeXY, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHomeXY, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHomeXY, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelZ = lv_obj_create(panelAxis);
    lv_obj_set_width(panelZ, 66);
    lv_obj_set_height(panelZ, 260);
    lv_obj_align(panelZ, LV_ALIGN_TOP_LEFT, 528, 114);
    lv_obj_clear_flag(panelZ, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelZ, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelZ, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelZ, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelZUpper = lv_obj_create(panelZ);
    lv_obj_set_width(panelZUpper, 60);
    lv_obj_set_height(panelZUpper, 60);
    lv_obj_set_y(panelZUpper, -20);
    lv_obj_set_align(panelZUpper, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelZUpper, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelZUpper, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelZUpper, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelZUpper, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelZUpper, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelZUpper, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelZUpper, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelZUpper, 1, LV_PART_MAIN | LV_STATE_PRESSED);
    labelZUpper = lv_label_create(panelZUpper);
    lv_obj_set_width(labelZUpper, 20);
    lv_obj_set_height(labelZUpper, 30);
    lv_obj_set_x(labelZUpper, -1);
    lv_obj_set_y(labelZUpper, 7);
    lv_label_set_text(labelZUpper, "Z");
    lv_obj_set_style_text_color(labelZUpper, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelZUpper, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelZUpper, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelZUpper, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageZUpper = lv_img_create(panelZUpper);
    lv_img_set_src(imageZUpper, &ui_img_AxisMove_26x25_2);
    lv_obj_set_width(imageZUpper, 25);
    lv_obj_set_height(imageZUpper, 25);
    lv_obj_set_x(imageZUpper, -4);
    lv_obj_set_y(imageZUpper, -16);
    lv_obj_add_flag(imageZUpper, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageZUpper, LV_OBJ_FLAG_SCROLLABLE);
    panelHomeZ = lv_obj_create(panelZ);
    lv_obj_set_width(panelHomeZ, 60);
    lv_obj_set_height(panelHomeZ, 60);
    lv_obj_set_y(panelHomeZ, -10);
    lv_obj_set_align(panelHomeZ, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelHomeZ, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelHomeZ, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHomeZ, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelHomeZ, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelHomeZ, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelHomeZ, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelHomeZ, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelHomeZ, 1, LV_PART_MAIN | LV_STATE_PRESSED);
    imageHomeZ = lv_img_create(panelHomeZ);
    lv_img_set_src(imageHomeZ, &ui_img_AxisMove_40x37);
    lv_obj_set_width(imageHomeZ, LV_SIZE_CONTENT);
    lv_obj_set_height(imageHomeZ, LV_SIZE_CONTENT);
    lv_obj_set_y(imageHomeZ, -1);
    lv_obj_set_align(imageHomeZ, LV_ALIGN_CENTER);
    lv_obj_add_flag(imageHomeZ, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHomeZ, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageHomeZ, LV_OBJ_FLAG_EVENT_BUBBLE);
    panelZLower = lv_obj_create(panelZ);
    lv_obj_set_width(panelZLower, 60);
    lv_obj_set_height(panelZLower, 60);
    lv_obj_set_y(panelZLower, 158);
    lv_obj_set_align(panelZLower, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelZLower, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelZLower, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelZLower, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelZLower, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelZLower, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelZLower, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelZLower, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelZLower, 1, LV_PART_MAIN | LV_STATE_PRESSED);
    labelZLower = lv_label_create(panelZLower);
    lv_obj_set_width(labelZLower, 20);
    lv_obj_set_height(labelZLower, 30);
    lv_obj_set_x(labelZLower, -1);
    lv_obj_set_y(labelZLower, -20);
    lv_label_set_text(labelZLower, "Z");
    lv_obj_set_style_text_color(labelZLower, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelZLower, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelZLower, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelZLower, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageZLower = lv_img_create(panelZLower);
    lv_img_set_src(imageZLower, &ui_img_AxisMove_26x25_1);
    lv_obj_set_width(imageZLower, 25);
    lv_obj_set_height(imageZLower, 25);
    lv_obj_set_x(imageZLower, -4);
    lv_obj_set_y(imageZLower, 8);
    lv_obj_add_flag(imageZLower, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageZLower, LV_OBJ_FLAG_SCROLLABLE);
    panelExtruder = lv_obj_create(panelAxis);
    lv_obj_set_width(panelExtruder, 66);
    lv_obj_set_height(panelExtruder, 260);
    lv_obj_align(panelExtruder, LV_ALIGN_TOP_LEFT, 624, 114);
    lv_obj_clear_flag(panelExtruder, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelExtruder, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelExtruder, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelExtruder, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelRetract = lv_obj_create(panelExtruder);
    lv_obj_set_width(panelRetract, 60);
    lv_obj_set_height(panelRetract, 60);
    lv_obj_set_x(panelRetract, -20);
    lv_obj_set_y(panelRetract, -20);
    lv_obj_clear_flag(panelRetract, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelRetract, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRetract, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRetract, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelRetract, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelRetract, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelRetract, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelRetract, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelRetract = lv_label_create(panelRetract);
    lv_obj_set_width(labelRetract, 20);
    lv_obj_set_height(labelRetract, 30);
    lv_obj_set_x(labelRetract, -1);
    lv_obj_set_y(labelRetract, 7);
    lv_label_set_text(labelRetract, "E");
    lv_obj_set_style_text_color(labelRetract, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRetract, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRetract, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRetract, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageRetract = lv_img_create(panelRetract);
    lv_img_set_src(imageRetract, &ui_img_AxisMove_26x25_2);
    lv_obj_set_width(imageRetract, 25);
    lv_obj_set_height(imageRetract, 25);
    lv_obj_set_x(imageRetract, -4);
    lv_obj_set_y(imageRetract, -16);
    lv_obj_add_flag(imageRetract, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageRetract, LV_OBJ_FLAG_SCROLLABLE);
    imageExtruder = lv_img_create(panelExtruder);
    memset(path, 0, sizeof(path));
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "EstateNormal.png");
    lv_img_set_src(imageExtruder, path);
    lv_obj_set_width(imageExtruder, LV_SIZE_CONTENT);
    lv_obj_set_height(imageExtruder, LV_SIZE_CONTENT);
    lv_obj_set_x(imageExtruder, -22);
    lv_obj_set_y(imageExtruder, 54);
    lv_obj_add_flag(imageExtruder, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageExtruder, LV_OBJ_FLAG_SCROLLABLE);
    panelExtrude = lv_obj_create(panelExtruder);
    lv_obj_set_width(panelExtrude, 60);
    lv_obj_set_height(panelExtrude, 60);
    lv_obj_set_x(panelExtrude, -20);
    lv_obj_set_y(panelExtrude, 158);
    lv_obj_clear_flag(panelExtrude, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelExtrude, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelExtrude, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelExtrude, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelExtrude, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelExtrude, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelExtrude, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelExtrude, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelExtrude = lv_label_create(panelExtrude);
    lv_obj_set_width(labelExtrude, 20);
    lv_obj_set_height(labelExtrude, 30);
    lv_obj_set_x(labelExtrude, -1);
    lv_obj_set_y(labelExtrude, -20);
    lv_label_set_text(labelExtrude, "E");
    lv_obj_set_style_text_color(labelExtrude, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelExtrude, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelExtrude, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelExtrude, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageExtrude = lv_img_create(panelExtrude);
    lv_img_set_src(imageExtrude, &ui_img_AxisMove_26x25_1);
    lv_obj_set_width(imageExtrude, 25);
    lv_obj_set_height(imageExtrude, 25);
    lv_obj_set_x(imageExtrude, -4);
    lv_obj_set_y(imageExtrude, 8);
    lv_obj_add_flag(imageExtrude, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageExtrude, LV_OBJ_FLAG_SCROLLABLE);
    panelFans = lv_obj_create(panelAxis);
    lv_obj_set_width(panelFans, 527);
    lv_obj_set_height(panelFans, 409);
    lv_obj_align(panelFans, LV_ALIGN_TOP_LEFT, 186, 10);
    lv_obj_add_flag(panelFans, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelFans, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelFans, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFans, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFans, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFans, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panelFans, ui_event_fans, LV_EVENT_CLICKED, NULL);
    lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
    imageModelFan = lv_img_create(panelFans);
    lv_img_set_src(imageModelFan, &ui_img_AxisMove_39x39);
    lv_obj_set_width(imageModelFan, LV_SIZE_CONTENT);
    lv_obj_set_height(imageModelFan, LV_SIZE_CONTENT);
    lv_obj_align(imageModelFan, LV_ALIGN_TOP_LEFT, 17, 69);
    labelModelFan = lv_label_create(panelFans);
    lv_obj_set_width(labelModelFan, LV_SIZE_CONTENT);
    lv_obj_set_height(labelModelFan, LV_SIZE_CONTENT);
    lv_obj_align(labelModelFan, LV_ALIGN_TOP_LEFT, 62, 33);
    lv_label_set_text(labelModelFan, textModelFan_2[GetLanguage()]);
    lv_obj_set_style_text_color(labelModelFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelModelFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelModelFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelModelFanHelp = lv_obj_create(panelFans);
    lv_obj_set_width(panelModelFanHelp, 30);
    lv_obj_set_height(panelModelFanHelp, 30);
    lv_obj_align_to(panelModelFanHelp, labelModelFan, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(panelModelFanHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelModelFanHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelModelFanHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelModelFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelModelFanHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelModelFanHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelModelFanHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelModelFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelModelFanHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(panelModelFanHelp, 15);
    labelModelFanHelp = lv_label_create(panelModelFanHelp);
    lv_obj_set_width(labelModelFanHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelModelFanHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelModelFanHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelModelFanHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelModelFanHelp, "？");
    lv_obj_set_style_text_color(labelModelFanHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelModelFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelModelFanHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelModelFanHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    sliderModelFan = lv_slider_create(panelFans);
    lv_slider_set_value(sliderModelFan, 20, LV_ANIM_OFF);
    if (lv_slider_get_mode(sliderModelFan) == LV_SLIDER_MODE_RANGE) {
        lv_slider_set_left_value(sliderModelFan, 0, LV_ANIM_OFF);
    }
    lv_obj_set_width(sliderModelFan, 383);
    lv_obj_set_height(sliderModelFan, 14);
    lv_obj_align(sliderModelFan, LV_ALIGN_TOP_LEFT, 62, 80);
    lv_obj_set_style_radius(sliderModelFan, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderModelFan, lv_color_hex(0x616367), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderModelFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderModelFan, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderModelFan, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderModelFan, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderModelFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderModelFan, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderModelFan, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(sliderModelFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(sliderModelFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(sliderModelFan, 8, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(sliderModelFan, 8, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(sliderModelFan, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(sliderModelFan, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(sliderModelFan, 25);
    labelModelFanPercent = lv_label_create(panelFans);
    lv_obj_set_width(labelModelFanPercent, 70);
    lv_obj_set_height(labelModelFanPercent, 30);
    lv_obj_align(labelModelFanPercent, LV_ALIGN_TOP_LEFT, 455, 71);
    lv_label_set_text(labelModelFanPercent, "");
    lv_obj_set_style_text_color(labelModelFanPercent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelModelFanPercent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelModelFanPercent, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSideFan = lv_img_create(panelFans);
    lv_img_set_src(imageSideFan, &ui_img_AxisMove_39x39);
    lv_obj_set_width(imageSideFan, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSideFan, LV_SIZE_CONTENT);
    lv_obj_align(imageSideFan, LV_ALIGN_TOP_LEFT, 17, 183);
    labelSideFan = lv_label_create(panelFans);
    lv_obj_set_width(labelSideFan, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSideFan, LV_SIZE_CONTENT);
    lv_obj_align(labelSideFan, LV_ALIGN_TOP_LEFT, 62, 144);
    lv_label_set_text(labelSideFan, "辅助风扇");
    lv_obj_set_style_text_color(labelSideFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSideFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSideFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSideFanHelp = lv_obj_create(panelFans);
    lv_obj_set_width(panelSideFanHelp, 30);
    lv_obj_set_height(panelSideFanHelp, 30);
    lv_obj_align_to(panelSideFanHelp, labelSideFan, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(panelSideFanHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSideFanHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSideFanHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSideFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSideFanHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSideFanHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelSideFanHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelSideFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelSideFanHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(panelSideFanHelp, 15);
    labelSideFanHelp = lv_label_create(panelSideFanHelp);
    lv_obj_set_width(labelSideFanHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSideFanHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelSideFanHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelSideFanHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelSideFanHelp, "？");
    lv_obj_set_style_text_color(labelSideFanHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSideFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSideFanHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSideFanHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    sliderSideFan = lv_slider_create(panelFans);
    if (lv_slider_get_mode(sliderSideFan) == LV_SLIDER_MODE_RANGE) {
        lv_slider_set_left_value(sliderSideFan, 0, LV_ANIM_OFF);
    }
    lv_obj_set_width(sliderSideFan, 383);
    lv_obj_set_height(sliderSideFan, 16);
    lv_obj_align(sliderSideFan, LV_ALIGN_TOP_LEFT, 62, 194);
    lv_obj_set_style_radius(sliderSideFan, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderSideFan, lv_color_hex(0x616367), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderSideFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderSideFan, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderSideFan, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderSideFan, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderSideFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderSideFan, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderSideFan, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(sliderSideFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(sliderSideFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(sliderSideFan, 8, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(sliderSideFan, 8, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(sliderSideFan, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(sliderSideFan, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(sliderSideFan, 25);
    labelSideFanPercent = lv_label_create(panelFans);
    lv_obj_set_width(labelSideFanPercent, 70);
    lv_obj_set_height(labelSideFanPercent, 30);
    lv_obj_align(labelSideFanPercent, LV_ALIGN_TOP_LEFT, 455, 186);
    lv_label_set_text(labelSideFanPercent, "");
    lv_obj_set_style_text_color(labelSideFanPercent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSideFanPercent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSideFanPercent, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageBackFan = lv_img_create(panelFans);
    lv_img_set_src(imageBackFan, &ui_img_AxisMove_39x39);
    lv_obj_set_width(imageBackFan, 39);
    lv_obj_set_height(imageBackFan, 39);
    lv_obj_align(imageBackFan, LV_ALIGN_TOP_LEFT, 17, 301);
    lv_obj_add_flag(imageBackFan, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBackFan, LV_OBJ_FLAG_SCROLLABLE);
    labelBackFan = lv_label_create(panelFans);
    lv_obj_set_width(labelBackFan, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBackFan, LV_SIZE_CONTENT);
    lv_obj_align(labelBackFan, LV_ALIGN_TOP_LEFT, 62, 262);
    lv_label_set_text(labelBackFan, "机箱风扇");
    lv_obj_set_style_text_color(labelBackFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBackFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBackFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBackFanHelp = lv_obj_create(panelFans);
    lv_obj_set_width(panelBackFanHelp, 30);
    lv_obj_set_height(panelBackFanHelp, 30);
    lv_obj_align_to(panelBackFanHelp, labelBackFan, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(panelBackFanHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBackFanHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBackFanHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBackFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBackFanHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBackFanHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBackFanHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBackFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBackFanHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(panelBackFanHelp, 15);
    labelBackFanHelp = lv_label_create(panelBackFanHelp);
    lv_obj_set_width(labelBackFanHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBackFanHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelBackFanHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelBackFanHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelBackFanHelp, "？");
    lv_obj_set_style_text_color(labelBackFanHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBackFanHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBackFanHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBackFanHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    sliderBackFan = lv_slider_create(panelFans);
    lv_slider_set_value(sliderBackFan, 20, LV_ANIM_OFF);
    if (lv_slider_get_mode(sliderBackFan) == LV_SLIDER_MODE_RANGE) {
        lv_slider_set_left_value(sliderBackFan, 0, LV_ANIM_OFF);
    }
    lv_obj_set_width(sliderBackFan, 383);
    lv_obj_set_height(sliderBackFan, 16);
    lv_obj_align(sliderBackFan, LV_ALIGN_TOP_LEFT, 62, 312);
    lv_obj_set_style_radius(sliderBackFan, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderBackFan, lv_color_hex(0x616367), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderBackFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderBackFan, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderBackFan, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderBackFan, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(sliderBackFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(sliderBackFan, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(sliderBackFan, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(sliderBackFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(sliderBackFan, 2, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(sliderBackFan, 8, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(sliderBackFan, 8, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(sliderBackFan, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(sliderBackFan, 0, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(sliderBackFan, 25);
    labelBackFanPercent = lv_label_create(panelFans);
    lv_obj_set_width(labelBackFanPercent, 70);
    lv_obj_set_height(labelBackFanPercent, 30);
    lv_obj_align(labelBackFanPercent, LV_ALIGN_TOP_LEFT, 455, 302);
    lv_label_set_text(labelBackFanPercent, "");
    lv_obj_set_style_text_color(labelBackFanPercent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBackFanPercent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBackFanPercent, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFanHelp = lv_obj_create(ui_screen_AxisMove);
    lv_obj_set_width(panelFanHelp, 800);
    lv_obj_set_height(panelFanHelp, 480);
    lv_obj_set_x(panelFanHelp, 0);
    lv_obj_set_y(panelFanHelp, 0);
    lv_obj_add_flag(panelFanHelp, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelFanHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFanHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFanHelp, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFanHelp, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelFanHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelFanHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFanHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFanHelp, LV_OBJ_FLAG_HIDDEN);
    panelFanHelpBox = lv_obj_create(panelFanHelp);
    lv_obj_set_width(panelFanHelpBox, 680);
    lv_obj_set_height(panelFanHelpBox, 391);
    lv_obj_set_align(panelFanHelpBox, LV_ALIGN_CENTER);
    lv_obj_add_flag(panelFanHelpBox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelFanHelpBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFanHelpBox, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFanHelpBox, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFanHelpBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelFanHelpBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelFanHelpBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFanHelpBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    const lv_img_dsc_t *printer = NULL;
    if (deviceModel == 1015) {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
            printer = &ui_img_AxisMove_327x363_2;
        } else {
            printer = &ui_img_AxisMove_350x363;
        }
    } else if (deviceModel == 1014) {
        if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            printer = &ui_img_AxisMove_327x363_1;
        } else {
            printer = &ui_img_AxisMove_327x363_3;
        }
    } else if (deviceModel == 1017) {
        printer = &ui_img_AxisMove_352x335;
    } else if (deviceModel == 1018) {
        printer = &ui_img_AxisMove_327x351;
    } else {
        printer = &ui_img_AxisMove_335x363;
    }
    imageFanHelp = lv_img_create(panelFanHelpBox);
    lv_img_set_src(imageFanHelp, printer);
    lv_obj_set_width(imageFanHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFanHelp, LV_SIZE_CONTENT);
    lv_obj_set_x(imageFanHelp, -70);
    lv_obj_set_y(imageFanHelp, 0);
    lv_obj_set_align(imageFanHelp, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageFanHelp, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFanHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageFanHelp, LV_OBJ_FLAG_CLICKABLE);
    buttonFanHelpClose = lv_btn_create(panelFanHelpBox);
    lv_obj_set_width(buttonFanHelpClose, 120);
    lv_obj_set_height(buttonFanHelpClose, 50);
    lv_obj_set_x(buttonFanHelpClose, 0);
    lv_obj_set_y(buttonFanHelpClose, 5);
    lv_obj_set_align(buttonFanHelpClose, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(buttonFanHelpClose, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonFanHelpClose, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonFanHelpClose, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonFanHelpClose, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonFanHelpClose, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonFanHelpClose, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonFanHelpClose, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFanHelpClose = lv_img_create(buttonFanHelpClose);
    lv_obj_set_width(imageFanHelpClose, 23);
    lv_obj_set_height(imageFanHelpClose, 23);
    lv_obj_set_x(imageFanHelpClose, 0);
    lv_obj_set_y(imageFanHelpClose, 0);
    lv_obj_set_align(imageFanHelpClose, LV_ALIGN_TOP_RIGHT);
    lv_obj_clear_flag(imageFanHelpClose, LV_OBJ_FLAG_SCROLLABLE);
    lv_img_set_src(imageFanHelpClose, &ui_img_shared_23x23);
    labelHelpModelFan = lv_label_create(panelFanHelpBox);
    lv_obj_set_width(labelHelpModelFan, 240);
    lv_obj_set_height(labelHelpModelFan, LV_SIZE_CONTENT);
    lv_obj_align_to(labelHelpModelFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -105);
    lv_label_set_text(labelHelpModelFan, textModelFan_2[GetLanguage()]);
    lv_obj_set_style_text_color(labelHelpModelFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHelpModelFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHelpModelFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHelpModelFan, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelHelpModelFan, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelHelpSideFan = lv_label_create(panelFanHelpBox);
    lv_obj_set_width(labelHelpSideFan, 240);
    lv_obj_set_height(labelHelpSideFan, LV_SIZE_CONTENT);
    lv_obj_align_to(labelHelpSideFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -40);
    lv_label_set_text(labelHelpSideFan, textBackFan[GetLanguage()]);
    lv_obj_set_style_text_color(labelHelpSideFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHelpSideFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHelpSideFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHelpSideFan, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelHelpSideFan, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelHelpBackFan = lv_label_create(panelFanHelpBox);
    lv_obj_set_width(labelHelpBackFan, 240);
    lv_obj_set_height(labelHelpBackFan, LV_SIZE_CONTENT);
    lv_obj_align_to(labelHelpBackFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, 40);
    lv_obj_set_style_text_color(labelHelpBackFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelHelpBackFan, textSideFan[GetLanguage()]);
    lv_obj_set_style_text_opa(labelHelpBackFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHelpBackFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHelpBackFan, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelHelpBackFan, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel == 1014) {
        labelHelpPtcFan = lv_label_create(panelFanHelpBox);
        lv_obj_set_width(labelHelpPtcFan, 240);
        lv_obj_set_height(labelHelpPtcFan, LV_SIZE_CONTENT);
        lv_obj_align_to(labelHelpPtcFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, 40);
        lv_obj_set_style_text_color(labelHelpPtcFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelHelpPtcFan, textPTCFanAuto[GetLanguage()]);
        lv_obj_set_style_text_opa(labelHelpPtcFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelHelpPtcFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelHelpPtcFan, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_line_space(labelHelpPtcFan, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_add_event_cb(sliderModelFan, ui_event_fanSlider, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(sliderSideFan, ui_event_fanSlider, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(sliderBackFan, ui_event_fanSlider, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelModelFanHelp, ui_event_fanHelp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelSideFanHelp, ui_event_fanHelp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBackFanHelp, ui_event_fanHelp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelFanHelp, ui_event_fanHelpClose, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelFanHelpBox, ui_event_fanHelpClose, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageFanHelp, ui_event_fanHelpClose, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFanHelpClose, ui_event_fanHelpClose, LV_EVENT_ALL, NULL);
    lv_slider_set_range(sliderModelFan, 0, 100);
    lv_slider_set_range(sliderSideFan, 0, 100);
    lv_slider_set_range(sliderBackFan, 0, 100);
    lv_obj_add_event_cb(buttonHome, ui_event_navigation, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFiles, ui_event_navigation, LV_EVENT_ALL, (void *)2);
    lv_obj_add_event_cb(buttonSettings, ui_event_navigation, LV_EVENT_ALL, (void *)3);
    lv_obj_add_event_cb(buttonService, ui_event_navigation, LV_EVENT_ALL, (void *)4);
    lv_obj_add_event_cb(panelNozzle, ui_event_nozzle, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBed, ui_event_bed, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelNozzleHeating, ui_event_nozzle, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBedHeating, ui_event_bed, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelFanButton, ui_event_fans, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(panelAxisTab, ui_event_tab, LV_EVENT_ALL, "0");
    lv_obj_add_event_cb(panelFilamentTab, ui_event_tab, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(panelSettingsTab, ui_event_tab, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(panelCalibrationTab, ui_event_tab, LV_EVENT_ALL, "3");
    lv_obj_add_event_cb(panelMotorsOff, ui_event_motorsOff, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStep1, ui_event_step1, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStep10, ui_event_step10, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonStep30, ui_event_step30, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonXMinus, ui_event_xMinus, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonXPlus, ui_event_xPlus, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonYPlus, ui_event_yPlus, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonYMinus, ui_event_yMinus, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonHomeXY, ui_event_homeXY, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelZUpper, ui_event_zUpper, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelHomeZ, ui_event_homeZ, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelZLower, ui_event_zLower, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelRetract, ui_event_extruder, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(panelExtrude, ui_event_extruder, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(ui_screen_AxisMove, ui_event_screen_AxisMove, LV_EVENT_ALL, NULL);
    panelSettings = lv_obj_create(ui_screen_AxisMove);
    lv_obj_set_width(panelSettings, 720);
    lv_obj_set_height(panelSettings, 430);
    lv_obj_set_x(panelSettings, 80);
    lv_obj_set_y(panelSettings, 50);
    lv_obj_clear_flag(panelSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSettings, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSettings, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSettings, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSettingsBox = lv_obj_create(panelSettings);
    lv_obj_set_width(panelSettingsBox, 696);
    lv_obj_set_height(panelSettingsBox, 403);
    lv_obj_align(panelSettingsBox, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelSettingsBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSettingsBox, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSettingsBox, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSettingsBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelSettingsBox, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSettingsBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDetection = lv_label_create(panelSettingsBox);
    lv_obj_set_width(labelDetection, LV_SIZE_CONTENT);
    lv_obj_set_height(labelDetection, LV_SIZE_CONTENT);
    lv_obj_align(labelDetection, LV_ALIGN_TOP_LEFT, 25, 21);
    lv_label_set_recolor(labelDetection, 1);
    lv_label_set_text(labelDetection, textAIBasedDetection[GetLanguage()]);
    lv_obj_set_style_text_color(labelDetection, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDetection, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDetection, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    switchDetection = lv_switch_create(panelSettingsBox);
    lv_obj_set_width(switchDetection, 74);
    lv_obj_set_height(switchDetection, 36);
    lv_obj_align(switchDetection, LV_ALIGN_TOP_RIGHT, -25, 23);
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
    labelDetectionHint = lv_label_create(panelSettingsBox);
    lv_obj_set_width(labelDetectionHint, 623);
    lv_obj_set_height(labelDetectionHint, LV_SIZE_CONTENT);
    lv_obj_align(labelDetectionHint, LV_ALIGN_TOP_LEFT, 43, 64);
    lv_label_set_text(labelDetectionHint, textAIBasedFailureDetectionDuringPrinting[GetLanguage()]);
    lv_obj_set_style_text_color(labelDetectionHint, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDetectionHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDetectionHint, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSensitivity = lv_obj_create(panelSettingsBox);
    lv_obj_set_width(panelSensitivity, 609);
    lv_obj_set_height(panelSensitivity, 39);
    lv_obj_align_to(panelSensitivity, labelDetectionHint, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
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
    checkboxPause = lv_checkbox_create(panelSettingsBox);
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
    lv_obj_add_flag(checkboxPause, LV_OBJ_FLAG_HIDDEN);
    panelPressureAdvance = lv_obj_create(panelSettingsBox);
    lv_obj_set_width(panelPressureAdvance, 634);
    lv_obj_set_height(panelPressureAdvance, 40);
    lv_obj_align_to(panelPressureAdvance, panelSensitivity, LV_ALIGN_OUT_BOTTOM_LEFT, -21, 35);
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
    lv_obj_align(labelPressureAdvance, LV_ALIGN_TOP_LEFT, 0, 5);
    lv_label_set_text(labelPressureAdvance, textAutoPressureAdvance[GetLanguage()]);
    lv_obj_set_style_text_color(labelPressureAdvance, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPressureAdvance, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPressureAdvance, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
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
    panelFlowRatio = lv_obj_create(panelSettingsBox);
    lv_obj_set_width(panelFlowRatio, 634);
    lv_obj_set_height(panelFlowRatio, 40);
    lv_obj_align_to(panelFlowRatio, panelPressureAdvance, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 26);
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
    panelBedWait = lv_obj_create(panelSettingsBox);
    lv_obj_set_width(panelBedWait, 634);
    lv_obj_set_height(panelBedWait, 40);
    lv_obj_align_to(panelBedWait, panelFlowRatio, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 26);
    lv_obj_clear_flag(panelBedWait, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBedWait, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBedWait, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBedWait, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBedWait, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBedWait, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBedWait, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBedWait = lv_label_create(panelBedWait);
    lv_obj_set_width(labelBedWait, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedWait, LV_SIZE_CONTENT);
    lv_obj_align_to(labelBedWait, panelBedWait, LV_ALIGN_TOP_LEFT, 0, 5);
    lv_label_set_text(labelBedWait, "热床形变校准");
    lv_obj_set_style_text_color(labelBedWait, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedWait, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedWait, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBedWaitHelp = lv_obj_create(panelBedWait);
    lv_obj_set_width(panelBedWaitHelp, 30);
    lv_obj_set_height(panelBedWaitHelp, 30);
    lv_obj_align_to(panelBedWaitHelp, labelBedWait, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(panelBedWaitHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBedWaitHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBedWaitHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBedWaitHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBedWaitHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBedWaitHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBedWaitHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBedWaitHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBedWaitHelp, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(panelBedWaitHelp, 15);
    labelBedWaitHelp = lv_label_create(panelBedWaitHelp);
    lv_obj_set_width(labelBedWaitHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBedWaitHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelBedWaitHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelBedWaitHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelBedWaitHelp, "？");
    lv_obj_set_style_text_color(labelBedWaitHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedWaitHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedWaitHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedWaitHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelBedWaitHelp, LV_OBJ_FLAG_EVENT_BUBBLE);
    switchBedWait = lv_switch_create(panelBedWait);
    lv_obj_set_width(switchBedWait, 76);
    lv_obj_set_height(switchBedWait, 36);
    lv_obj_align(switchBedWait, LV_ALIGN_TOP_RIGHT, 0, 5);
    lv_obj_add_flag(switchBedWait, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchBedWait, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchBedWait, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchBedWait, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchBedWait, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchBedWait, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(switchBedWait, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchBedWait, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchBedWait, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchBedWait, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchBedWait, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchBedWait, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchBedWait, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    panelWaste = lv_obj_create(panelSettingsBox);
    lv_obj_set_width(panelWaste, 634);
    lv_obj_set_height(panelWaste, 40);
    lv_obj_align_to(panelWaste, panelBedWait, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 26);
    lv_obj_clear_flag(panelWaste, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelWaste, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelWaste, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelWaste, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelWaste, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelWaste, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelWaste, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    labelWaste = lv_label_create(panelWaste);
    lv_obj_set_width(labelWaste, LV_SIZE_CONTENT);
    lv_obj_set_height(labelWaste, LV_SIZE_CONTENT);
    lv_obj_align(labelWaste, LV_ALIGN_TOP_LEFT, 0, 5);
    lv_label_set_text(labelWaste, textWasteChuteBlockageDetection[GetLanguage()]);
    lv_obj_set_style_text_color(labelWaste, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelWaste, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelWaste, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelWaste, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    switchWaste = lv_switch_create(panelWaste);
    lv_obj_set_width(switchWaste, 76);
    lv_obj_set_height(switchWaste, 36);
    lv_obj_align(switchWaste, LV_ALIGN_TOP_RIGHT, 0, 5);
    lv_obj_add_flag(switchWaste, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchWaste, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchWaste, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchWaste, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchWaste, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchWaste, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(switchWaste, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchWaste, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchWaste, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchWaste, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchWaste, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchWaste, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchWaste, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    panelBedWaitTips = lv_obj_create(panelSettings);
    lv_obj_set_width(panelBedWaitTips, 696);
    lv_obj_set_height(panelBedWaitTips, 403);
    lv_obj_align(panelBedWaitTips, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelBedWaitTips, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBedWaitTips, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBedWaitTips, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBedWaitTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBedWaitTips, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBedWaitTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBedWaitTips, LV_OBJ_FLAG_HIDDEN);
    panelBedWaitTipsBox = lv_obj_create(panelBedWaitTips);
    lv_obj_set_width(panelBedWaitTipsBox, 654);
    lv_obj_set_height(panelBedWaitTipsBox, LV_SIZE_CONTENT);
    lv_obj_clear_flag(panelBedWaitTipsBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBedWaitTipsBox, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBedWaitTipsBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBedWaitTipsBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBedWaitTipsBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBedWaitTipsBox,
                    LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    imageBedWaitTipsArrow = lv_img_create(panelBedWaitTipsBox);
    lv_obj_set_width(imageBedWaitTipsArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageBedWaitTipsArrow, LV_SIZE_CONTENT);
    char pathArrow[256] = {0};
    if (deviceModel == 1017 || deviceModel == 1015) {
        snprintf(pathArrow, sizeof(pathArrow), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_dir_up.png");
    } else {
        snprintf(pathArrow, sizeof(pathArrow), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "ui_img_dir_down.png");
    }
    lv_img_set_src(imageBedWaitTipsArrow, pathArrow);
    lv_obj_add_flag(imageBedWaitTipsArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBedWaitTipsArrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageBedWaitTipsArrow, LV_OBJ_FLAG_EVENT_BUBBLE);
    labelBedWaitTips = lv_label_create(panelBedWaitTipsBox);
    lv_obj_set_width(labelBedWaitTips, 654);
    lv_obj_set_height(labelBedWaitTips, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(labelBedWaitTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelBedWaitTips, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelBedWaitTips, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(labelBedWaitTips, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBedWaitTips, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBedWaitTips, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBedWaitTips, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelBedWaitTips, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelBedWaitTips, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(labelBedWaitTips, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelBedWaitTips, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel == 1017 || deviceModel == 1015) {
        lv_obj_set_align(labelBedWaitTips, LV_ALIGN_BOTTOM_LEFT);
        lv_obj_set_y(labelBedWaitTips, -2);
    } else {
        lv_obj_set_align(labelBedWaitTips, LV_ALIGN_TOP_LEFT);
        lv_obj_set_y(labelBedWaitTips, 2);
    }
    lv_obj_set_style_min_height(labelBedWaitTips, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(
        labelBedWaitTips,
        "启用后，打印时若勾选此选项，热床将在升温完成后进入约 5 分钟的稳定阶段。该过程有助于热床形变量趋于稳定，为自动调平提供平整基准，提高首层打印质量。");
    lv_obj_add_flag(labelBedWaitTips, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_event_cb(switchDetection, ui_event_switchDetection, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchPressureAdvance, ui_event_switchPressureAdvance, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchWaste, ui_event_switchWaste, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchFlowRatio, ui_event_switchFlowRatio, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(checkboxPause, ui_event_checkboxPause, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelSensitivity, ui_event_sensitivity, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBedWaitTips, ui_event_bedWaitTips, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchBedWait, ui_event_switchBedWait, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBedWaitHelp, ui_event_bedWaitHelp, LV_EVENT_ALL, NULL);
    panelFilament = lv_obj_create(ui_screen_AxisMove);
    lv_obj_set_width(panelFilament, 720);
    lv_obj_set_height(panelFilament, 430);
    lv_obj_set_x(panelFilament, 80);
    lv_obj_set_y(panelFilament, 50);
    lv_obj_clear_flag(panelFilament, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFilament, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilament, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilament, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilament, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFilamentTemps = lv_obj_create(panelFilament);
    lv_obj_set_width(panelFilamentTemps, 424);
    lv_obj_set_height(panelFilamentTemps, 406);
    lv_obj_set_x(panelFilamentTemps, -9);
    lv_obj_set_y(panelFilamentTemps, -12);
    lv_obj_clear_flag(panelFilamentTemps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFilamentTemps, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilamentTemps, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilamentTemps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilamentTemps, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTarget = lv_obj_create(panelFilamentTemps);
    lv_obj_set_width(panelTarget, 424);
    lv_obj_set_height(panelTarget, 110);
    lv_obj_set_x(panelTarget, -22);
    lv_obj_set_y(panelTarget, 54);
    lv_obj_clear_flag(panelTarget, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTarget, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTarget, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTarget, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTargetTitle = lv_label_create(panelTarget);
    lv_obj_set_width(labelTargetTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTargetTitle, 30);
    lv_obj_align(labelTargetTitle, LV_ALIGN_TOP_MID, 0, -5);
    lv_label_set_text(labelTargetTitle, textNozzleTemp_1[GetLanguage()]);
    lv_obj_set_style_text_color(labelTargetTitle, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTargetTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTargetTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTargetTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonTargetMinus = lv_btn_create(panelTarget);
    lv_obj_set_width(buttonTargetMinus, 52);
    lv_obj_set_height(buttonTargetMinus, 52);
    lv_obj_set_x(buttonTargetMinus, 38);
    lv_obj_set_y(buttonTargetMinus, 33);
    lv_obj_add_flag(buttonTargetMinus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonTargetMinus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonTargetMinus, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonTargetMinus, &ui_img_shared_52x52_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonTargetMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonTargetMinus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonTargetPlus = lv_btn_create(panelTarget);
    lv_obj_set_width(buttonTargetPlus, 52);
    lv_obj_set_height(buttonTargetPlus, 52);
    lv_obj_set_x(buttonTargetPlus, 290);
    lv_obj_set_y(buttonTargetPlus, 33);
    lv_obj_add_flag(buttonTargetPlus, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonTargetPlus, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonTargetPlus, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonTargetPlus, &ui_img_shared_52x52_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonTargetPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonTargetPlus, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTargetTemp = lv_obj_create(panelTarget);
    lv_obj_set_width(panelTargetTemp, 146);
    lv_obj_set_height(panelTargetTemp, 54);
    lv_obj_set_x(panelTargetTemp, 117);
    lv_obj_set_y(panelTargetTemp, 32);
    lv_obj_clear_flag(panelTargetTemp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTargetTemp, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTargetTemp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTargetTemp, 128, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTargetTemp, lv_color_hex(0x5E6166), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTargetTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTargetTemp, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTargetTemp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTargetTemp = lv_label_create(panelTargetTemp);
    lv_obj_set_width(labelTargetTemp, 50);
    lv_obj_set_height(labelTargetTemp, 28);
    lv_obj_align(labelTargetTemp, LV_ALIGN_CENTER, 0, -5);
    char heat[10] = {0};
    if (isModel1007) {
        filamentHeat = 220;
    }
    sprintf(heat, "%d", filamentHeat);
    lv_label_set_text(labelTargetTemp, heat);
    lv_obj_set_style_text_color(labelTargetTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTargetTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTargetTemp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTargetTemp, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTargetUnit = lv_label_create(panelTargetTemp);
    lv_obj_set_width(labelTargetUnit, 26);
    lv_obj_set_height(labelTargetUnit, 22);
    lv_obj_align_to(labelTargetUnit, labelTargetTemp, LV_ALIGN_OUT_RIGHT_BOTTOM, 0, 2);
    lv_label_set_text(labelTargetUnit, "°C");
    lv_obj_set_style_text_color(labelTargetUnit, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTargetUnit, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTargetUnit, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFilamentHeating = lv_obj_create(panelFilamentTemps);
    lv_obj_set_width(panelFilamentHeating, 424);
    lv_obj_set_height(panelFilamentHeating, 115);
    lv_obj_set_x(panelFilamentHeating, -22);
    lv_obj_set_y(panelFilamentHeating, 72);
    lv_obj_clear_flag(panelFilamentHeating, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFilamentHeating, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilamentHeating, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilamentHeating, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilamentHeating, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFilamentHeating = lv_img_create(panelFilamentHeating);
    lv_img_set_src(imageFilamentHeating, &ui_img_AxisMove_74x75_1);
    lv_obj_set_width(imageFilamentHeating, 74);
    lv_obj_set_height(imageFilamentHeating, 75);
    lv_obj_set_x(imageFilamentHeating, 153);
    lv_obj_set_y(imageFilamentHeating, -22);
    lv_obj_add_flag(imageFilamentHeating, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFilamentHeating, LV_OBJ_FLAG_SCROLLABLE);
    labelFilamentTemp = lv_label_create(panelFilamentHeating);
    lv_obj_set_width(labelFilamentTemp, 80);
    lv_obj_set_height(labelFilamentTemp, 30);
    lv_obj_set_x(labelFilamentTemp, 91);
    lv_obj_set_y(labelFilamentTemp, 59);
    lv_label_set_text(labelFilamentTemp, "240°C");
    lv_obj_set_style_text_color(labelFilamentTemp, lv_color_hex(0xFA6D31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFilamentTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFilamentTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFilamentTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFilamentTarget = lv_label_create(panelFilamentHeating);
    lv_obj_set_width(labelFilamentTarget, 80);
    lv_obj_set_height(labelFilamentTarget, 30);
    lv_obj_set_x(labelFilamentTarget, 210);
    lv_obj_set_y(labelFilamentTarget, 59);
    lv_label_set_text(labelFilamentTarget, "240°C");
    lv_obj_set_style_text_color(labelFilamentTarget, lv_color_hex(0xFA6D31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFilamentTarget, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFilamentTarget, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFilamentTarget, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFilamentArrow = lv_img_create(panelFilamentHeating);
    lv_img_set_src(imageFilamentArrow, &ui_img_shared_16x15);
    lv_obj_set_width(imageFilamentArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFilamentArrow, LV_SIZE_CONTENT);
    lv_obj_set_x(imageFilamentArrow, 0);
    lv_obj_set_y(imageFilamentArrow, 38);
    lv_obj_set_align(imageFilamentArrow, LV_ALIGN_CENTER);
    lv_obj_add_flag(imageFilamentArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFilamentArrow, LV_OBJ_FLAG_SCROLLABLE);
    panelFilamentReady = lv_obj_create(panelFilamentTemps);
    lv_obj_set_width(panelFilamentReady, 424);
    lv_obj_set_height(panelFilamentReady, 115);
    lv_obj_set_x(panelFilamentReady, -22);
    lv_obj_set_y(panelFilamentReady, 72);
    lv_obj_clear_flag(panelFilamentReady, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFilamentReady, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilamentReady, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilamentReady, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilamentReady, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFilamentReady = lv_img_create(panelFilamentReady);
    lv_img_set_src(imageFilamentReady, &ui_img_AxisMove_74x75_2);
    lv_obj_set_width(imageFilamentReady, 74);
    lv_obj_set_height(imageFilamentReady, 75);
    lv_obj_set_x(imageFilamentReady, 153);
    lv_obj_set_y(imageFilamentReady, -22);
    lv_obj_add_flag(imageFilamentReady, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFilamentReady, LV_OBJ_FLAG_SCROLLABLE);
    labelFilamentReadyTemp = lv_label_create(panelFilamentReady);
    lv_obj_set_width(labelFilamentReadyTemp, 80);
    lv_obj_set_height(labelFilamentReadyTemp, 30);
    lv_obj_set_x(labelFilamentReadyTemp, 150);
    lv_obj_set_y(labelFilamentReadyTemp, 60);
    lv_label_set_text(labelFilamentReadyTemp, "240°C");
    lv_obj_set_style_text_color(labelFilamentReadyTemp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFilamentReadyTemp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFilamentReadyTemp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFilamentReadyTemp, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelLoad = lv_obj_create(panelFilamentTemps);
    lv_obj_set_width(panelLoad, 424);
    lv_obj_set_height(panelLoad, 64);
    lv_obj_set_x(panelLoad, -22);
    lv_obj_set_y(panelLoad, 299);
    lv_obj_clear_flag(panelLoad, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLoad, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelLoad, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLoad, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelLoad, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonLoad = lv_btn_create(panelLoad);
    lv_obj_set_width(buttonLoad, 116);
    lv_obj_set_height(buttonLoad, 60);
    lv_obj_set_x(buttonLoad, 38);
    lv_obj_set_y(buttonLoad, -20);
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
    buttonUnload = lv_btn_create(panelLoad);
    lv_obj_set_width(buttonUnload, 116);
    lv_obj_set_height(buttonUnload, 60);
    lv_obj_set_x(buttonUnload, 226);
    lv_obj_set_y(buttonUnload, -20);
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
    panelFilamentSteps = lv_obj_create(panelFilament);
    lv_obj_set_width(panelFilamentSteps, 266);
    lv_obj_set_height(panelFilamentSteps, 406);
    lv_obj_set_x(panelFilamentSteps, 424);
    lv_obj_set_y(panelFilamentSteps, -12);
    lv_obj_clear_flag(panelFilamentSteps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFilamentSteps, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilamentSteps, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilamentSteps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFilamentSteps, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFilamentSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFilamentStepsLine = lv_obj_create(panelFilamentSteps);
    lv_obj_set_width(panelFilamentStepsLine, 256);
    lv_obj_set_height(panelFilamentStepsLine, 1);
    lv_obj_align(panelFilamentStepsLine, LV_ALIGN_TOP_MID, 0, 60);
    lv_obj_clear_flag(panelFilamentStepsLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFilamentStepsLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFilamentStepsLine, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFilamentStepsLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelFilamentStepsLine, lv_color_hex(0x55585C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelFilamentStepsLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelFilamentStepsLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrompt = lv_label_create(panelFilamentSteps);
    lv_obj_set_width(labelPrompt, 240);
    lv_obj_set_height(labelPrompt, 30);
    lv_obj_align(labelPrompt, LV_ALIGN_TOP_MID, 0, 12);
    lv_label_set_text(labelPrompt, "提示");
    lv_obj_set_style_text_color(labelPrompt, lv_color_hex(0x40BDD8), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrompt, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPrompt, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrompt, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelHeatHint = lv_label_create(panelFilamentSteps);
    lv_obj_set_width(labelHeatHint, 229);
    lv_obj_set_height(labelHeatHint, 300);
    lv_obj_align(labelHeatHint, LV_ALIGN_TOP_MID, 0, 79);
    lv_label_set_text(labelHeatHint, "进退料前温度将自动加热");
    lv_obj_set_style_text_color(labelHeatHint, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHeatHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHeatHint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStepsTitle = lv_label_create(panelFilamentSteps);
    lv_obj_set_width(labelStepsTitle, 240);
    lv_obj_set_height(labelStepsTitle, 30);
    lv_obj_align(labelStepsTitle, LV_ALIGN_TOP_MID, 0, 12);
    lv_label_set_text(labelStepsTitle, "");
    lv_obj_set_style_text_color(labelStepsTitle, lv_color_hex(0x40BDD8), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelStepsTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelStepsTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStepsTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPhases = lv_obj_create(panelFilamentSteps);
    lv_obj_set_width(panelPhases, 266);
    lv_obj_set_height(panelPhases, 330);
    lv_obj_align(panelPhases, LV_ALIGN_TOP_MID, 0, 62);
    lv_obj_clear_flag(panelPhases, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPhases, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPhases, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPhases, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPhases, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPhase1 = lv_btn_create(panelPhases);
    lv_obj_set_width(buttonPhase1, 30);
    lv_obj_set_height(buttonPhase1, 30);
    lv_obj_set_x(buttonPhase1, -4);
    lv_obj_set_y(buttonPhase1, -1);
    lv_obj_add_flag(buttonPhase1, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPhase1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPhase1, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPhase1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPhase1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPhase1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPhase1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhase1 = lv_label_create(buttonPhase1);
    lv_obj_set_width(labelPhase1, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPhase1, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPhase1, LV_ALIGN_CENTER);
    lv_label_set_text(labelPhase1, "1");
    lv_obj_set_style_text_font(labelPhase1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhaseText1 = lv_label_create(panelPhases);
    lv_obj_set_width(labelPhaseText1, 200);
    lv_obj_set_height(labelPhaseText1, 50);
    lv_obj_set_x(labelPhaseText1, 34);
    lv_obj_set_y(labelPhaseText1, -1);
    lv_label_set_text(labelPhaseText1, "");
    lv_obj_set_style_text_color(labelPhaseText1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPhaseText1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPhaseText1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPhaseLine1 = lv_obj_create(panelPhases);
    lv_obj_set_width(panelPhaseLine1, 3);
    lv_obj_set_height(panelPhaseLine1, 59);
    lv_obj_set_x(panelPhaseLine1, 10);
    lv_obj_set_y(panelPhaseLine1, 29);
    lv_obj_clear_flag(panelPhaseLine1, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPhaseLine1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPhaseLine1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPhaseLine1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelPhaseLine1, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelPhaseLine1, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPhaseLine1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPhaseLine1, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPhase2 = lv_btn_create(panelPhases);
    lv_obj_set_width(buttonPhase2, 30);
    lv_obj_set_height(buttonPhase2, 30);
    lv_obj_set_x(buttonPhase2, -4);
    lv_obj_set_y(buttonPhase2, 88);
    lv_obj_add_flag(buttonPhase2, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPhase2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPhase2, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPhase2, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPhase2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPhase2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPhase2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhase2 = lv_label_create(buttonPhase2);
    lv_obj_set_width(labelPhase2, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPhase2, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPhase2, LV_ALIGN_CENTER);
    lv_label_set_text(labelPhase2, "2");
    lv_obj_set_style_text_font(labelPhase2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhaseText2 = lv_label_create(panelPhases);
    lv_obj_set_width(labelPhaseText2, 200);
    lv_obj_set_height(labelPhaseText2, 30);
    lv_obj_set_x(labelPhaseText2, 34);
    lv_obj_set_y(labelPhaseText2, 88);
    lv_label_set_text(labelPhaseText2, "");
    lv_obj_set_style_text_color(labelPhaseText2, lv_color_hex(0x9A9DA0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPhaseText2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPhaseText2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPhaseLine2 = lv_obj_create(panelPhases);
    lv_obj_set_width(panelPhaseLine2, 3);
    lv_obj_set_height(panelPhaseLine2, 59);
    lv_obj_set_x(panelPhaseLine2, 10);
    lv_obj_set_y(panelPhaseLine2, 118);
    lv_obj_clear_flag(panelPhaseLine2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPhaseLine2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPhaseLine2, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPhaseLine2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelPhaseLine2, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelPhaseLine2, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPhaseLine2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPhaseLine2, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPhase3 = lv_btn_create(panelPhases);
    lv_obj_set_width(buttonPhase3, 30);
    lv_obj_set_height(buttonPhase3, 30);
    lv_obj_set_x(buttonPhase3, -4);
    lv_obj_set_y(buttonPhase3, 177);
    lv_obj_add_flag(buttonPhase3, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPhase3, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPhase3, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPhase3, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPhase3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPhase3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPhase3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhase3 = lv_label_create(buttonPhase3);
    lv_obj_set_width(labelPhase3, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPhase3, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPhase3, LV_ALIGN_CENTER);
    lv_label_set_text(labelPhase3, "3");
    lv_obj_set_style_text_font(labelPhase3, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhaseText3 = lv_label_create(panelPhases);
    lv_obj_set_width(labelPhaseText3, 200);
    lv_obj_set_height(labelPhaseText3, 30);
    lv_obj_set_x(labelPhaseText3, 34);
    lv_obj_set_y(labelPhaseText3, 177);
    lv_label_set_text(labelPhaseText3, textFinish_1[GetLanguage()]);
    lv_obj_set_style_text_color(labelPhaseText3, lv_color_hex(0x9A9DA0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPhaseText3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPhaseText3, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPhaseLine3 = lv_obj_create(panelPhases);
    lv_obj_set_width(panelPhaseLine3, 3);
    lv_obj_set_height(panelPhaseLine3, 59);
    lv_obj_set_x(panelPhaseLine3, 10);
    lv_obj_set_y(panelPhaseLine3, 207);
    lv_obj_clear_flag(panelPhaseLine3, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPhaseLine3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPhaseLine3, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPhaseLine3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelPhaseLine3, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelPhaseLine3, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPhaseLine3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPhaseLine3, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPhase4 = lv_btn_create(panelPhases);
    lv_obj_set_width(buttonPhase4, 30);
    lv_obj_set_height(buttonPhase4, 30);
    lv_obj_set_x(buttonPhase4, -4);
    lv_obj_set_y(buttonPhase4, 266);
    lv_obj_add_flag(buttonPhase4, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPhase4, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPhase4, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPhase4, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPhase4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPhase4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPhase4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhase4 = lv_label_create(buttonPhase4);
    lv_obj_set_width(labelPhase4, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPhase4, LV_SIZE_CONTENT);
    lv_obj_set_x(labelPhase4, -2);
    lv_obj_set_y(labelPhase4, -1);
    lv_obj_set_align(labelPhase4, LV_ALIGN_CENTER);
    lv_label_set_text(labelPhase4, "4");
    lv_obj_set_style_text_font(labelPhase4, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPhaseText4 = lv_label_create(panelPhases);
    lv_obj_set_width(labelPhaseText4, 230);
    lv_obj_set_height(labelPhaseText4, 60);
    lv_obj_set_x(labelPhaseText4, 34);
    lv_obj_set_y(labelPhaseText4, 266);
    lv_obj_set_style_text_letter_space(labelPhaseText4, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelPhaseText4, "");
    lv_obj_set_style_text_color(labelPhaseText4, lv_color_hex(0x9A9DA0), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPhaseText4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPhaseText4, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    CreateSpeedBox();
    panelCalibration = lv_obj_create(ui_screen_AxisMove);
    lv_obj_set_width(panelCalibration, 720);
    lv_obj_set_height(panelCalibration, 430);
    lv_obj_set_x(panelCalibration, 80);
    lv_obj_set_y(panelCalibration, 50);
    lv_obj_clear_flag(panelCalibration, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelCalibration, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelCalibration, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCalibration, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelCalibration, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCalibrationBox = lv_obj_create(panelCalibration);
    lv_obj_set_width(panelCalibrationBox, 694);
    lv_obj_set_height(panelCalibrationBox, 403);
    lv_obj_align(panelCalibrationBox, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelCalibrationBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelCalibrationBox, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelCalibrationBox, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCalibrationBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelCalibrationBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCalibrationBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    checkboxLeveling = lv_checkbox_create(panelCalibrationBox);
    lv_checkbox_set_text(checkboxLeveling, textAutoLeveling_2[GetLanguage()]);
    lv_obj_set_width(checkboxLeveling, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxLeveling, 33);
    lv_obj_align(checkboxLeveling, LV_ALIGN_TOP_LEFT, 25, 27);
    lv_obj_add_flag(checkboxLeveling, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxLeveling, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxLeveling, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxLeveling, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxLeveling, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxLeveling, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxLeveling, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxLeveling, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxLeveling, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxLeveling, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxLeveling, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(checkboxLeveling, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxLeveling, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxLeveling, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    checkboxBelts = lv_checkbox_create(panelCalibrationBox);
    lv_checkbox_set_text(checkboxBelts, textBeltTension[GetLanguage()]);
    lv_obj_set_width(checkboxBelts, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxBelts, 33);
    lv_obj_align_to(checkboxBelts, checkboxLeveling, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 28);
    lv_obj_add_flag(checkboxBelts, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxBelts, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxBelts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxBelts, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxBelts, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxBelts, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxBelts, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxBelts, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxBelts, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxBelts, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxBelts, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(checkboxBelts, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxBelts, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxBelts, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    panelBeltsHelp = lv_obj_create(panelCalibrationBox);
    lv_obj_set_width(panelBeltsHelp, 30);
    lv_obj_set_height(panelBeltsHelp, 30);
    lv_obj_align_to(panelBeltsHelp, checkboxBelts, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(panelBeltsHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBeltsHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBeltsHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBeltsHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBeltsHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBeltsHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBeltsHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBeltsHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBeltsHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(panelBeltsHelp, 15);
    labelBeltsHelp = lv_label_create(panelBeltsHelp);
    lv_obj_set_width(labelBeltsHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBeltsHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelBeltsHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelBeltsHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelBeltsHelp, "？");
    lv_obj_set_style_text_color(labelBeltsHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBeltsHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBeltsHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBeltsHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    checkboxCutter = lv_checkbox_create(panelCalibrationBox);
    lv_checkbox_set_text(checkboxCutter, textCutterCalibration[GetLanguage()]);
    lv_obj_set_width(checkboxCutter, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxCutter, 33);
    lv_obj_align_to(checkboxCutter, checkboxBelts, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 28);
    lv_obj_add_flag(checkboxCutter, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxCutter, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxCutter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxCutter, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxCutter, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxCutter, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxCutter, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxCutter, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxCutter, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxCutter, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxCutter, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(checkboxCutter, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxCutter, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxCutter, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    panelCutterHelp = lv_obj_create(panelCalibrationBox);
    lv_obj_set_width(panelCutterHelp, 30);
    lv_obj_set_height(panelCutterHelp, 30);
    lv_obj_align_to(panelCutterHelp, checkboxCutter, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(panelCutterHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelCutterHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelCutterHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCutterHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCutterHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelCutterHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelCutterHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelCutterHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelCutterHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(panelCutterHelp, 15);
    labelCutterHelp = lv_label_create(panelCutterHelp);
    lv_obj_set_width(labelCutterHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCutterHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelCutterHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelCutterHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelCutterHelp, "？");
    lv_obj_set_style_text_color(labelCutterHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCutterHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCutterHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCutterHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    checkboxShaping = lv_checkbox_create(panelCalibrationBox);
    lv_checkbox_set_text(checkboxShaping, textInputShaping_1[GetLanguage()]);
    lv_obj_set_width(checkboxShaping, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxShaping, 33);
    lv_obj_align_to(checkboxShaping, checkboxCutter, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 28);
    lv_obj_add_flag(checkboxShaping, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxShaping, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxShaping, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxShaping, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxShaping, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxShaping, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxShaping, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxShaping, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxShaping, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxShaping, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxShaping, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(checkboxShaping, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxShaping, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxShaping, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    panelShapingHelp = lv_obj_create(panelCalibrationBox);
    lv_obj_set_width(panelShapingHelp, 30);
    lv_obj_set_height(panelShapingHelp, 30);
    lv_obj_align_to(panelShapingHelp, checkboxShaping, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(panelShapingHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelShapingHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelShapingHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelShapingHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelShapingHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelShapingHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelShapingHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelShapingHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelShapingHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(panelShapingHelp, 15);
    labelShapingHelp = lv_label_create(panelShapingHelp);
    lv_obj_set_width(labelShapingHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelShapingHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelShapingHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelShapingHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelShapingHelp, "？");
    lv_obj_set_style_text_color(labelShapingHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelShapingHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelShapingHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelShapingHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStart = lv_btn_create(panelCalibrationBox);
    lv_obj_set_width(buttonStart, 140);
    lv_obj_set_height(buttonStart, 60);
    lv_obj_align(buttonStart, LV_ALIGN_BOTTOM_RIGHT, -20, -15);
    lv_obj_add_flag(buttonStart, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonStart, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonStart, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonStart, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonStart, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStart = lv_label_create(buttonStart);
    lv_obj_set_width(labelStart, LV_SIZE_CONTENT);
    lv_obj_set_height(labelStart, LV_SIZE_CONTENT);
    lv_obj_set_align(labelStart, LV_ALIGN_CENTER);
    lv_label_set_text(labelStart, textStart_2[GetLanguage()]);
    lv_obj_set_style_text_color(labelStart, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStart, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonStart, ui_event_buttonStart, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(checkboxBelts, ui_event_checkboxBelts, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(checkboxLeveling, ui_event_calibrationChoice, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(checkboxCutter, ui_event_calibrationChoice, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(checkboxShaping, ui_event_calibrationChoice, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(panelBeltsHelp, ui_event_checkHelp, LV_EVENT_CLICKED, panelCalibrationBox);
    lv_obj_add_event_cb(panelCutterHelp, ui_event_checkHelp, LV_EVENT_CLICKED, panelCalibrationBox);
    lv_obj_add_event_cb(panelShapingHelp, ui_event_checkHelp, LV_EVENT_CLICKED, panelCalibrationBox);
    labelDuration = lv_label_create(panelCalibrationBox);
    lv_obj_set_width(labelDuration, 660);
    lv_obj_set_height(labelDuration, LV_SIZE_CONTENT);
    lv_label_set_recolor(labelDuration, 1);
    lv_label_set_text_fmt(labelDuration, textTheSelfCheckProcessIsExpected[GetLanguage()], 15);
    lv_obj_set_style_text_opa(labelDuration, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDuration, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelDuration, buttonStart, LV_ALIGN_OUT_TOP_RIGHT, 9, -10);
    lv_obj_set_style_text_color(labelDuration, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonLoad, ui_event_buttonLoad, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonUnload, ui_event_buttonLoad, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonTargetPlus, ui_event_target, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonTargetMinus, ui_event_target, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelTargetTemp, ui_event_targetTemp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelSpeed, ui_event_speed, LV_EVENT_SHORT_CLICKED, NULL);
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
        deviceModel == 1017 || deviceModel == 1018) {
        ColorBoxCreate(ui_screen_AxisMove);
        lv_obj_add_flag(panelFilament, LV_OBJ_FLAG_HIDDEN);
    }
    ShowFilamentTemps(0);
    ShowFilamentSteps(0);
    ShowDuration();
    if (deviceModel == 1015 || deviceModel == 1017) {
        lv_obj_add_flag(panelPressureAdvance, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelFlowRatio, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelWaste, LV_OBJ_FLAG_HIDDEN);
    }
    PlaceSettings();
    if (deviceModel == 1017) {
        PlaceTemps();
        HideDetection();
        PlaceFanHelp();
        HideOtherFans();
    }
    if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
        lv_obj_add_flag(checkboxBelts, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelBeltsHelp, LV_OBJ_FLAG_HIDDEN);
        lv_obj_align_to(checkboxCutter, checkboxLeveling, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 28);
        lv_obj_align_to(checkboxShaping, checkboxCutter, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 28);
    }
    Step1Pressed(NULL);
    lv_obj_add_flag(panelFilament, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelSettings, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelCalibration, LV_OBJ_FLAG_HIDDEN);
    SelectTab(1);
}

void AxisMoveLoad(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:4075", "load the axismove page");
    lv_disp_load_scr(ui_screen_AxisMove);
}

void AxisMoveOpenFilament(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:4084", "load the axismove page");
    SelectTab(2);
    lv_disp_load_scr(ui_screen_AxisMove);
}

static void NozzlePressed(lv_event_t *e)
{
    (void)e;
    if (panelFans != NULL && lv_obj_is_visible(panelFans)) {
        lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
    }
    char title[300] = {0};
    int maximum = GetUpdataPara().nozzleTemp;
    snprintf(title, sizeof(title), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 1559647, 0, maximum);
    ShowNumberKeys(title, maximum, 0, NozzleTempEntered, PrintHomeTouchTone, 320, 0, 0);
}

static void BedPressed(lv_event_t *e)
{
    (void)e;
    if (panelFans != NULL && lv_obj_is_visible(panelFans)) {
        lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
    }
    char title[300] = {0};
    int maximum = GetUpdataPara().bedTemp;
    snprintf(title, sizeof(title), "%s #%x %d-%d#", textInputRange_2[GetLanguage()], 1559647, 0, maximum);
    ShowNumberKeys(title, maximum, 0, BedTempEntered, PrintHomeTouchTone, 320, 0, 0);
}

static void ChamberPressed(lv_event_t *e)
{
    (void)e;
    if (panelFans != NULL && lv_obj_is_visible(panelFans)) {
        lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
    }
    char title[300] = {0};
    int maximum = GetUpdataPara().chamberTemp;
    snprintf(title, sizeof(title), "%s #%x %d-%d#", textInputRange_2[GetLanguage()], 1559647, 0, maximum);
    ShowNumberKeys(title, maximum, 0, ChamberTempEntered, PrintHomeTouchTone, 320, 0, 0);
}

static void MotorsOffPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if (panelFans != NULL && lv_obj_is_visible(panelFans)) {
        lv_obj_add_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
    }
    CmdMotorsOff();
}

static void ModelFanPressed(lv_event_t *e)
{
    (void)e;
    char percent = 'd';
    if (modelFanOn != 0) {
        percent = 0;
    }
    CmdSetModelFan(percent);
}

static void Step1Pressed(lv_event_t *e)
{
    (void)e;
    stepChoice = 0;
    ShowStep();
}

static void Step10Pressed(lv_event_t *e)
{
    (void)e;
    stepChoice = 1;
    ShowStep();
}

static void Step30Pressed(lv_event_t *e)
{
    (void)e;
    stepChoice = 2;
    ShowStep();
}

static void MoveAxis(unsigned int axis, float distance, int positive)
{
    if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
         deviceModel == 1017 || deviceModel == 1018) &&
        !systemState.motorLoss) {
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
        return;
    }
    float way = distance;
    float current = 0.0f;
    float minimum = 0.0f;
    float maximum = 0.0f;
    int speed = 0;
    if (!movesAllowed) {
        logcImpl(2, "k1_horizontal_ui/ui_screen_AxisMove.c:4215", "Currently Homing, command not allowed,%d",
                 movesAllowed);
        return;
    }
    if (positive == 0) {
        way = -way;
    }
    int margin;
    switch (axis) {
    case 1:
        current = (float)GetDeviceState().position.x / 1000.0f;
        speed = speedXY;
        minimum = (float)systemState.xMin;
        maximum = (float)systemState.xMax;
        break;
    case 2:
        current = (float)GetDeviceState().position.y / 1000.0f;
        speed = speedXY;
        minimum = (float)systemState.yMin;
        maximum = (float)systemState.yMax;
        break;
    case 3:
        margin = 0;
        if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1018) {
            margin = 10;
        }
        current = (float)GetDeviceState().position.z / 1000.0f;
        speed = speedZ;
        minimum = (float)(systemState.zMin + margin);
        maximum = (float)(systemState.zMax - margin);
        break;
    default:
        logcImpl(3, "k1_horizontal_ui/ui_screen_AxisMove.c:4256", "don't have axis data");
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:4259",
             "Axis:%d dis:%f, position:%f, limitmin:%f, limitmax:%f, %d,direction:%d", axis, way, current, minimum,
             maximum, GetDeviceState().position.z, positive);
    if (maximum >= current + way && minimum <= current + way) {
        CmdMoveAxis(axis, positive != 0, way, speed);
        return;
    }
    if (minimum > current + way) {
        if (current - minimum <= 0.1f) {
            ShowMsgbox(textAlreadyMinimumValue[GetLanguage()], NULL, 1000, lv_layer_top());
        } else {
            distance = (float)(int)((current - minimum) * 100.0f) / 100.0f;
            if (way < 0.0f) {
                distance = 0.0f - distance;
            }
            CmdMoveAxis(axis, positive != 0, distance, speed);
        }
        return;
    }
    if (maximum < current + way) {
        if (maximum - current <= 0.1f) {
            ShowMsgbox(textAlreadyTheMaximumValue[GetLanguage()], NULL, 1000, lv_layer_top());
            return;
        }
        distance = (float)(int)((maximum - current) * 100.0f) / 100.0f;
        CmdMoveAxis(axis, positive != 0, distance, speed);
    }
}

static void XMinusPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle() && !IsPrintPaused()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 1) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "X%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 2) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Y%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 4) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Z%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    float step = GetStep();
    MoveAxis(1, step, 0);
}

static void XPlusPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle() && !IsPrintPaused()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 1) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "X%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 2) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Y%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 4) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Z%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    float step = GetStep();
    MoveAxis(1, step, 1);
}

static void YPlusPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle() && !IsPrintPaused()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 1) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "X%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 2) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Y%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 4) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Z%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    float step = GetStep();
    MoveAxis(2, step, 1);
}

static void YMinusPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle() && !IsPrintPaused()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 1) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "X%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 2) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Y%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 4) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Z%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    float step = GetStep();
    MoveAxis(2, step, 0);
}

static void HomeXYPressed(lv_event_t *e)
{
    (void)e;
    if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
         deviceModel == 1017 || deviceModel == 1018) &&
        !systemState.motorLoss) {
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
        return;
    }
    if (!IsPrintIdle()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    homingAxes |= 3;
    homingKind = 1;
    CmdHome(1, 1, 0);
}

static void ZUpperPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle() && !IsPrintPaused()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 4) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Z%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    float step = GetStep();
    MoveAxis(3, step, zDirection == 0);
}

static void HomeZPressed(lv_event_t *e)
{
    (void)e;
    if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
         deviceModel == 1017 || deviceModel == 1018) &&
        !systemState.motorLoss) {
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
        return;
    }
    if (!IsPrintIdle()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    homingAxes |= 4;
    homingKind = 2;
    CmdHome(0, 0, 1);
}

static void ZLowerPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle() && !IsPrintPaused()) {
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    if ((homedAxes & 4) == 0) {
        char text[256] = {0};
        snprintf(text, sizeof(text), "Z%s", textAxisNotZeroedMovementNotAllowed[GetLanguage()]);
        ShowMsgbox(text, NULL, 2000, lv_scr_act());
        return;
    }
    if (IsFilamentMoving()) {
        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
        return;
    }
    float step = GetStep();
    MoveAxis(3, step, zDirection != 0);
}

static void NozzleTempEntered(void *digits)
{
    void *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = 0;
        }
        CmdSetHeaterTemp(atoi(text), 1);
    }
}

static void BedTempEntered(void *digits)
{
    void *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = 0;
        }
        CmdSetHeaterTemp(atoi(text), 0);
    }
}

static void ChamberTempEntered(void *digits)
{
    void *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = 0;
        }
        int temp = atoi(text);
        if (temp > 40 && PrintHomeIsLowTempFilament()) {
            ShowMsgbox(textForLowTemperatureFilamentsChamberTemperature[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        extern int UndeclaredCmdSetChamberTemp() __asm__("CmdSetChamberTemp");
        UndeclaredCmdSetChamberTemp(atoi(text));
    }
}

static void NozzleTempPressed(lv_event_t *e)
{
    (void)e;
    char title[300] = {0};
    int maximum = GetUpdataPara().nozzleTemp;
    snprintf(title, sizeof(title), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 1559647, 0, maximum);
    ShowNumberKeys(title, maximum, 0, NozzleTempEntered, PrintHomeTouchTone, 240, 0, 0);
}

static void BedTempPressed(lv_event_t *e)
{
    (void)e;
    char title[300] = {0};
    int maximum = GetUpdataPara().bedTemp;
    snprintf(title, sizeof(title), "%s #%x %d~%d#", textInputRange_2[GetLanguage()], 1559647, 0, maximum);
    ShowNumberKeys(title, maximum, 0, BedTempEntered, PrintHomeTouchTone, 240, 0, 0);
}

static void ShowNozzleHeating(bool heating)
{
    if (heating == showsNozzleHeating) {
        return;
    }
    showsNozzleHeating = heating;
    if (heating) {
        lv_obj_add_flag(panelNozzle, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelNozzleHeating, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(panelNozzleHeating, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelNozzle, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowBedHeating(bool heating)
{
    if (heating == showsBedHeating) {
        return;
    }
    showsBedHeating = heating;
    if (heating) {
        lv_obj_add_flag(panelBed, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelBedHeating, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(panelBedHeating, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelBed, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowChamberHeating(bool heating)
{
    if (deviceModel == 1017) {
        return;
    }
    if (heating == showsChamberHeating) {
        return;
    }
    showsChamberHeating = heating;
    if (heating != 0) {
        lv_obj_add_flag(panelChamber, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelChamber, LV_OBJ_FLAG_HIDDEN);
    }
}

void AxisMoveShowNozzleTemp(short current, short target)
{
    nozzleNow = current;
    nozzleTargetNow = target;
    if (!IsAxisMoveShown()) {
        return;
    }
    ShowNozzleHeating(IsNozzleHeating() != 0);
    char *shownTemp = lv_label_get_text(labelNozzle);
    char *shownTarget = lv_label_get_text(labelNozzleTarget);
    if (atoi(shownTemp) == current && atoi(shownTarget) == target) {
        return;
    }
    char text[10] = {0};
    char tempMoves = 0;
    LV_UNUSED(tempMoves);
    char targetMoves = 0;
    LV_UNUSED(targetMoves);
    sprintf(text, "%d", current);
    if (strlen(shownTemp) != strlen(text)) {
        tempMoves = 1;
    }
    lv_label_set_text(labelNozzleHeatingTemp, text);
    lv_label_set_text(labelNozzle, text);
    sprintf(text, "%d", target);
    if (strlen(shownTarget) != strlen(text)) {
        targetMoves = 1;
    }
    lv_label_set_text(labelNozzleTarget, text);
}

void AxisMoveShowBedTemp(short current, short target)
{
    bedTargetNow = target;
    bedNow = current;
    if (!IsAxisMoveShown()) {
        return;
    }
    ShowBedHeating(IsBedHeating() != 0);
    char *shownTemp = lv_label_get_text(labelBed);
    char *shownTarget = lv_label_get_text(labelBedTarget);
    if (atoi(shownTemp) == current && atoi(shownTarget) == target) {
        return;
    }
    char text[10] = {0};
    sprintf(text, "%d", current);
    char tempMoves = 0;
    LV_UNUSED(tempMoves);
    char targetMoves = 0;
    LV_UNUSED(targetMoves);
    if (strlen(shownTemp) != strlen(text)) {
        tempMoves = 1;
    }
    lv_label_set_text(labelBed, text);
    lv_label_set_text(labelBedHeatingTemp, text);
    sprintf(text, "%d", target);
    if (strlen(shownTarget) != strlen(text)) {
        targetMoves = 1;
    }
    lv_label_set_text(labelBedTarget, text);
}

void AxisMoveShowChamberCurrentTemp(short current)
{
    if (!IsAxisMoveShown()) {
        return;
    }
    if (labelChamber != NULL) {
        char *shownTemp = lv_label_get_text(labelChamber);
        if (atoi(shownTemp) == current) {
            return;
        }
        char tempMoves = 0;
        LV_UNUSED(tempMoves);
        char text[10] = {0};
        sprintf(text, "%d", current);
        lv_label_set_text_fmt(labelChamber, "%d", current);
        if (strlen(shownTemp) != strlen(text)) {
            tempMoves = 1;
        }
    }
}

void AxisMoveShowChamberTemp(short current, short target)
{
    chamberNow = current;
    chamberTarget = target;
    if (!IsAxisMoveShown()) {
        return;
    }
    bool heating = IsChamberHeating() != 0;
    if (deviceModel == 1015 || deviceModel == 1017) {
        heating = 0;
    }
    ShowChamberHeating(heating);
    char *shownTemp = lv_label_get_text(labelChamber);
    char *shownTarget = lv_label_get_text(labelChamberTarget);
    if (atoi(shownTemp) == current && atoi(shownTarget) == target) {
        return;
    }
    char text[10] = {0};
    sprintf(text, "%d", current);
    char tempMoves = 0;
    LV_UNUSED(tempMoves);
    char targetMoves = 0;
    LV_UNUSED(targetMoves);
    if (strlen(shownTemp) != strlen(text)) {
        tempMoves = 1;
    }
    lv_label_set_text(labelChamber, text);
    lv_label_set_text(labelChamberHeatingTemp, text);
    sprintf(text, "%d", target);
    if (strlen(shownTarget) != strlen(text)) {
        targetMoves = 1;
    }
    lv_label_set_text(labelChamberTarget, text);
}

static float GetStep(void)
{
    float step = 1.0f;
    switch (stepChoice) {
    case 0:
        step = 1.0f;
        break;
    case 1:
        step = 10.0f;
        break;
    case 2:
        step = 30.0f;
        break;
    default:
        break;
    }
    return step;
}

static void ShowStep(void)
{
    lv_obj_set_style_bg_color(buttonStep1, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStep1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonStep1, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonStep1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonStep1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStep10, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStep10, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonStep10, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonStep10, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonStep10, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStep30, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStep30, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonStep30, lv_color_hex(0x434549), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonStep30, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonStep30, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *button = buttonStep1;
    switch (stepChoice) {
    case 0:
        button = buttonStep1;
        break;
    case 1:
        button = buttonStep10;
        break;
    case 2:
        button = buttonStep30;
        break;
    default:
        break;
    }
    if (button != NULL) {
        lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(button, 26, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void AxisMoveShowHomedAxes(bool x, bool y, bool z)
{
    int before __attribute__((unused)) = homingAxes;
    if (x) {
        if ((homingAxes & 1) != 0) {
            homingAxes = homingAxes & ~1;
        }
        homedAxes |= 1;
    } else {
        unsigned char bitX = 1;
        homedAxes = homedAxes & ~bitX;
    }
    if (y) {
        if ((homingAxes & 2) != 0) {
            homingAxes = homingAxes & ~2;
        }
        homedAxes |= 2;
    } else {
        unsigned char bitY = 2;
        homedAxes = homedAxes & ~bitY;
    }
    if (z) {
        if ((homingAxes & 4) != 0) {
            homingAxes = homingAxes & ~4;
        }
        homedAxes |= 4;
    } else {
        unsigned char bitZ = 4;
        homedAxes = homedAxes & ~bitZ;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5083", "refresh home flag %0x", homedAxes);
}

void AxisMoveAllowAxes(char axes)
{
    if ((axes & 1) != 0) {
        lv_obj_add_flag(buttonXPlus, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(buttonXMinus, LV_OBJ_FLAG_CLICKABLE);
    } else {
        lv_obj_clear_flag(buttonXPlus, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(buttonXMinus, LV_OBJ_FLAG_CLICKABLE);
    }
    if ((axes & 2) != 0) {
        lv_obj_add_flag(buttonYPlus, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(buttonYMinus, LV_OBJ_FLAG_CLICKABLE);
    } else {
        lv_obj_clear_flag(buttonYPlus, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(buttonYMinus, LV_OBJ_FLAG_CLICKABLE);
    }
    if ((axes & 4) != 0) {
        lv_obj_add_flag(panelZUpper, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(panelZLower, LV_OBJ_FLAG_CLICKABLE);
    } else {
        lv_obj_clear_flag(panelZUpper, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(panelZLower, LV_OBJ_FLAG_CLICKABLE);
    }
}

void AxisMoveSetMoveState(int state)
{
    if (state == 2) {
        movesAllowed = 0;
    } else {
        movesAllowed = 1;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5135", "xyz state: %d, flag: %d", state, movesAllowed);
}

void AxisMoveSetExtruderState(int state)
{
    char still = 0;
    if (state == 2) {
        still = 0;
    } else {
        still = 1;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5146", "set e state:%d", still);
    if (still != 0) {
        ShowExtruder(!IsFilamentSensorEmpty());
    }
}

static void HomingTimedOut(lv_timer_t *timer)
{
    (void)timer;
    if (homingKind != 0) {
        homingKind = 0;
        CancelMsgbox();
    }
}

void AxisMoveShowHomeResult(char result)
{
    unsigned char language = GetLanguage();
    if (result == '2') {
        ShowMsgbox(textReturningToZeroPleaseWait[language], NULL, 0, lv_scr_act());
        if (homingKind == 1 || homingKind == 2) {
            lv_timer_t *timer = lv_timer_create(HomingTimedOut, homingKind == 1 ? 30000 : 120000, NULL);
            lv_timer_set_repeat_count(timer, 1);
        }
    } else {
        ShowMsgbox(textReturningToZeroPleaseWait[language], NULL, 500, lv_scr_act());
        homingKind = 0;
    }
}

void AxisMoveLockButtons(void)
{
    char lockMoves = 1;
    char lockExtruder = 1;
    char lockMotorsOff = 1;
    char lockHomeXY = 1;
    char lockHomeZ = 1;
    if (IsPrintIdle()) {
        lockHomeXY = 0;
        lockHomeZ = 0;
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5199", "axis home flag %0x", homedAxes);
        lockMoves = 0;
        lockMotorsOff = 0;
        if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
            deviceModel == 1017 || deviceModel == 1018) {
            if (!IsFilamentMoving()) {
                lockExtruder = 0;
            }
        } else if (filamentAction == 0) {
            lockExtruder = 0;
        }
    } else if (IsPrintPaused()) {
        if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
            deviceModel == 1017 || deviceModel == 1018) {
            if (!IsFilamentMoving()) {
                lockExtruder = 0;
            }
        } else if (filamentAction == 0) {
            lockExtruder = 0;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5240", "axis move paused home flag %0x", homedAxes);
        lockMoves = 0;
    }
    if (lockMoves != 0) {
        lv_obj_add_state(buttonXPlus, LV_STATE_DISABLED);
        lv_obj_add_state(buttonXMinus, LV_STATE_DISABLED);
        lv_obj_add_state(buttonYPlus, LV_STATE_DISABLED);
        lv_obj_add_state(buttonYMinus, LV_STATE_DISABLED);
        lv_obj_add_state(panelZUpper, LV_STATE_DISABLED);
        lv_obj_add_state(panelZLower, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(buttonXPlus, LV_STATE_DISABLED);
        lv_obj_clear_state(buttonXMinus, LV_STATE_DISABLED);
        lv_obj_clear_state(buttonYPlus, LV_STATE_DISABLED);
        lv_obj_clear_state(buttonYMinus, LV_STATE_DISABLED);
        lv_obj_clear_state(panelZUpper, LV_STATE_DISABLED);
        lv_obj_clear_state(panelZLower, LV_STATE_DISABLED);
    }
    if (lockHomeXY != 0) {
        lv_obj_add_state(buttonHomeXY, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(buttonHomeXY, LV_STATE_DISABLED);
    }
    if (lockHomeZ != 0) {
        lv_obj_add_state(panelHomeZ, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(panelHomeZ, LV_STATE_DISABLED);
    }
    if (lockExtruder != 0) {
        lv_obj_add_state(panelRetract, LV_STATE_DISABLED);
        lv_obj_add_state(panelExtrude, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(panelRetract, LV_STATE_DISABLED);
        lv_obj_clear_state(panelExtrude, LV_STATE_DISABLED);
    }
    if (lockMotorsOff != 0) {
        lv_obj_add_state(panelMotorsOff, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(panelMotorsOff, LV_STATE_DISABLED);
    }
}

void AxisMoveShowPrintState(void)
{
}

void AxisMoveShowLanguage(void)
{
    unsigned char language = GetLanguage();
    int space = 0;
    if (language == 8) {
        space = -1;
    }
    if (labelAxisTab != NULL) {
        lv_obj_set_style_text_letter_space(labelAxisTab, space, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelAxisTab, textAxisTemp[GetLanguage()]);
        lv_obj_update_layout(labelAxisTab);
        FitButton(panelAxisTab, labelAxisTab, 0, 0, 120, 46);
    }
    if (labelCalibrationTab != NULL) {
        lv_obj_set_style_text_letter_space(labelCalibrationTab, space, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelCalibrationTab, textCalibration_2[GetLanguage()]);
        FitLabel(labelCalibrationTab, lv_font25.font, 0, 0, 150, 0);
        lv_obj_update_layout(labelCalibrationTab);
        FitButton(panelCalibrationTab, labelCalibrationTab, 0, 0, 110, 46);
    }
    if (labelSettingsTab != NULL) {
        lv_obj_set_style_text_letter_space(labelSettingsTab, space, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelSettingsTab, textPrintSettings[GetLanguage()]);
        FitLabel(labelSettingsTab, lv_font25.font, space, 0, 200, 0);
        lv_obj_update_layout(labelSettingsTab);
        FitButton(panelSettingsTab, labelSettingsTab, 0, 0, 110, 46);
    }
    if (labelFilamentTab != NULL) {
        lv_obj_set_style_text_letter_space(labelFilamentTab, space, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
            deviceModel == 1017 || deviceModel == 1018) {
            lv_label_set_text(labelFilamentTab, textFilament_1[GetLanguage()]);
        } else {
            lv_label_set_text(labelFilamentTab, textExtrudeRetract[GetLanguage()]);
        }
        lv_obj_update_layout(labelFilamentTab);
        FitButton(panelFilamentTab, labelFilamentTab, 0, 0, 110, 46);
    }
    if (labelDetection != NULL) {
        lv_label_set_text(labelDetection, textAIBasedDetection[GetLanguage()]);
    }
    if (labelDetectionHint != NULL) {
        lv_label_set_text(labelDetectionHint, textAIBasedFailureDetectionDuringPrinting[GetLanguage()]);
    }
    if (labelBedWait != NULL) {
        if (language == 3) {
            lv_obj_set_style_text_letter_space(labelBedWait, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_letter_space(labelBedWait, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        lv_label_set_text(labelBedWait, textHeatedBedDeformationCalibration[language]);
    }
    if (labelBedWaitTips != NULL) {
        lv_obj_set_height(panelBedWaitTipsBox, LV_SIZE_CONTENT);
        lv_label_set_text(labelBedWaitTips, textWhenEnabledAndSelectedForPrinting[language]);
        lv_obj_update_layout(labelBedWaitTips);
        int height = 0;
        if (imageBedWaitTipsArrow != NULL) {
            height += lv_obj_get_height(imageBedWaitTipsArrow);
        }
        if (labelBedWaitTips != NULL) {
            height += lv_obj_get_height(labelBedWaitTips);
        }
        lv_obj_set_height(panelBedWaitTipsBox, height - 1);
    }
    if (labelWaste != NULL) {
        lv_label_set_text(labelWaste, textWasteChuteBlockageDetection[GetLanguage()]);
    }
    if (checkboxPause != NULL) {
        lv_checkbox_set_text(checkboxPause, textPausePrintingUponErrors[GetLanguage()]);
    }
    if (labelPressureAdvance != NULL) {
        lv_label_set_text(labelPressureAdvance, textAutoPressureAdvance[GetLanguage()]);
    }
    if (labelSensitivity != NULL) {
        lv_label_set_text(labelSensitivity, textSensitivity[GetLanguage()]);
    }
    if (labelFlowRatio != NULL) {
        lv_label_set_text(labelFlowRatio, textFlowRatioCalibration[GetLanguage()]);
    }
    if (aiState.flowSwitch == 1) {
        lv_label_set_text(labelSensitivityNow, textNormal_1[GetLanguage()]);
    } else {
        lv_label_set_text(labelSensitivityNow, textPro[GetLanguage()]);
    }
    if (checkboxLeveling != NULL) {
        lv_checkbox_set_text(checkboxLeveling, textAutoLeveling_2[language]);
    }
    if (checkboxBelts != NULL) {
        lv_checkbox_set_text(checkboxBelts, textBeltTension[language]);
        lv_obj_align_to(panelBeltsHelp, checkboxBelts, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
    if (checkboxCutter != NULL) {
        lv_checkbox_set_text(checkboxCutter, textCutterCalibration[language]);
        lv_obj_align_to(panelCutterHelp, checkboxCutter, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
    if (checkboxShaping != NULL) {
        lv_checkbox_set_text(checkboxShaping, textInputShaping_1[language]);
        lv_obj_align_to(panelShapingHelp, checkboxShaping, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
    if (labelStart != NULL) {
        lv_label_set_text(labelStart, textStart_2[language]);
        FitLabel(labelStart, lv_font24.font, 0, 0, 240, 0);
        lv_obj_update_layout(buttonStart);
        FitButton(buttonStart, labelStart, 10, 0, 116, 60);
    }
    if (labelDuration != NULL) {
        lv_label_set_text_fmt(labelDuration, textTheSelfCheckProcessIsExpected[language], 15);
        lv_obj_align_to(labelDuration, buttonStart, LV_ALIGN_OUT_TOP_RIGHT, 9, -10);
    }
    PlaceSettings();
    ShowDuration();
    ColorBoxShowGuideLanguage();
    ColorBoxShowRefillLanguage();
}

void AxisMoveSetZDirection(unsigned char direction)
{
    zDirection = direction;
}

static void ui_event_fanSlider(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_RELEASED) {
        char percent;
        percent = lv_slider_get_value(target);
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5485", "fans value change:%d", percent);
        if (target == sliderModelFan) {
            CmdSetModelFan(percent);
        } else if (target == sliderSideFan) {
            CmdSetAuxiliaryFan(percent);
        } else {
            CmdSetCaseFan(percent);
        }
    }
}

void AxisMoveShowModelFan(unsigned char percent)
{
    if (percent > 100) {
        percent = 100;
    }
    if (percent != modelFan) {
        modelFan = percent;
        if (IsAxisMoveShown()) {
            ShowModelFan(modelFan);
        }
    }
}

static void ShowModelFan(char percent)
{
    char text[5] = {0};
    sprintf(text, "%d%%", percent);
    lv_label_set_text(labelModelFanPercent, text);
    lv_slider_set_value(sliderModelFan, percent, LV_ANIM_OFF);
}

void AxisMoveShowAuxiliaryFan(unsigned char percent)
{
    if (percent > 100) {
        percent = 100;
    }
    if (percent != sideFan) {
        sideFan = percent;
        if (IsAxisMoveShown()) {
            ShowSideFan(sideFan);
        }
    }
}

static void ShowSideFan(char percent)
{
    char text[5] = {0};
    sprintf(text, "%d%%", percent);
    lv_label_set_text(labelSideFanPercent, text);
    lv_slider_set_value(sliderSideFan, percent, LV_ANIM_OFF);
}

void AxisMoveShowCaseFan(unsigned char percent)
{
    if (percent > 100) {
        percent = 100;
    }
    if (percent != backFan) {
        backFan = percent;
        if (IsAxisMoveShown()) {
            ShowBackFan(backFan);
        }
    }
}

static void ShowBackFan(char percent)
{
    char text[5] = {0};
    sprintf(text, "%d%%", percent);
    lv_label_set_text(labelBackFanPercent, text);
    lv_slider_set_value(sliderBackFan, percent, LV_ANIM_OFF);
}

void AxisMoveShowFanLanguage(void)
{
    if (labelModelFan != NULL) {
        lv_label_set_text(labelModelFan, textModelFan_2[GetLanguage()]);
        if (panelModelFanHelp != NULL) {
            lv_obj_align_to(panelModelFanHelp, labelModelFan, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        }
    }
    if (labelSideFan != NULL) {
        lv_label_set_text(labelSideFan, textSideFan[GetLanguage()]);
        if (panelSideFanHelp != NULL) {
            lv_obj_align_to(panelSideFanHelp, labelSideFan, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        }
    }
    if (labelBackFan != NULL) {
        lv_label_set_text(labelBackFan, textBackFan[GetLanguage()]);
        if (panelBackFanHelp != NULL) {
            lv_obj_align_to(panelBackFanHelp, labelBackFan, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
        }
    }
    if (labelHelpModelFan != NULL) {
        lv_label_set_text(labelHelpModelFan, textModelFan_2[GetLanguage()]);
        if (imageFanHelp != NULL) {
            if (deviceModel == 1015) {
                lv_obj_align_to(labelHelpModelFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -60);
            } else if (deviceModel == 1014) {
                lv_obj_align_to(labelHelpModelFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -60);
            } else {
                lv_obj_align_to(labelHelpModelFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -105);
            }
        }
    }
    if (labelHelpSideFan != NULL) {
        lv_label_set_text(labelHelpSideFan, textSideFan[GetLanguage()]);
        if (imageFanHelp != NULL) {
            if (deviceModel == 1015) {
                lv_obj_align_to(labelHelpSideFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, 5);
            } else if (deviceModel == 1014) {
                lv_obj_align_to(labelHelpSideFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, 5);
            } else {
                lv_obj_align_to(labelHelpSideFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, 40);
            }
        }
    }
    if (labelHelpBackFan != NULL) {
        lv_label_set_text(labelHelpBackFan, textBackFan[GetLanguage()]);
        if (imageFanHelp != NULL) {
            if (deviceModel == 1015) {
                lv_obj_align_to(labelHelpBackFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -125);
            } else if (deviceModel == 1014) {
                lv_obj_align_to(labelHelpBackFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -125);
            } else {
                lv_obj_align_to(labelHelpBackFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -40);
            }
        }
    }
    if (labelHelpPtcFan != NULL) {
        lv_label_set_text(labelHelpPtcFan, textPTCFanAuto[GetLanguage()]);
        if (imageFanHelp != NULL && deviceModel == 1014) {
            lv_obj_align_to(labelHelpPtcFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, 70);
        }
    }
    if (deviceModel == 1018) {
        lv_obj_align_to(labelHelpModelFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -130);
        lv_obj_align_to(labelHelpSideFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -46);
        lv_obj_align_to(labelHelpBackFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, 40);
    }
}

static void ui_event_buttonLoad(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        ShowFilamentSteps(1);
        if (filamentHeat <= 179) {
            filamentHeat = 180;
        }
        filamentMoves = 0;
        targetBefore = atoi(nozzleTargetText);
        char text[30] = {0};
        if (target == buttonLoad) {
            filamentAction = 1;
            logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5698", "extrude filament,the last targettemp is:%d",
                     targetBefore);
            snprintf(text, sizeof(text), "1%d", filamentHeat);
        } else {
            filamentAction = 2;
            logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5704", "retract filament,the last targettemp is:%d",
                     targetBefore);
            snprintf(text, sizeof(text), "2%d", filamentHeat);
        }
        SetPrinterItem(UI_SET_IN_AND_OUT_MATERIAL, strlen(text), text);
        LockFilamentButtons(1);
        timerFilament = lv_timer_create(FilamentTimedOut, 3000, NULL);
        lv_timer_set_repeat_count(timerFilament, 1);
    }
}

static void ui_event_target(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5720", "change the FilamentTarget temp");
        if (target == buttonTargetPlus) {
            int maximum = isModel1009 ? 320 : 300;
            if (isModel1015 || isModel1014 || isModel1017) {
                maximum = 300;
            }
            if (isModel1013 || isModel1018) {
                maximum = 350;
            }
            if (isModel1016) {
                maximum = 350;
            }
            if (maximum <= filamentHeat) {
                ShowMsgbox(textMaxTemperatureReached[GetLanguage()], NULL, 2000, lv_scr_act());
            } else {
                filamentHeat += 10;
                char text[10] = {0};
                sprintf(text, "%d", filamentHeat);
                lv_label_set_text(labelTargetTemp, text);
            }
        } else {
            if (filamentHeat <= 180) {
                ShowMsgbox(textAlreadyMinimumTemperature[GetLanguage()], NULL, 2000, lv_scr_act());
                return;
            }
            filamentHeat -= 10;
            char text[10] = {0};
            sprintf(text, "%d", filamentHeat);
            lv_label_set_text(labelTargetTemp, text);
        }
    }
}

static void ui_event_targetTemp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        char title[300] = {0};
        int maximum = GetUpdataPara().nozzleTemp;
        snprintf(title, sizeof(title), "%s #%x %d~%d#", textInputRange_1[GetLanguage()], 1559647, 180, maximum);
        ShowNumberKeys(title, maximum, 180, FilamentHeatEntered, PrintHomeTouchTone, 320, 0, 0);
    }
}

static void FilamentTimedOut(lv_timer_t *timer)
{
    (void)timer;
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:5771", "out of time,stop the filament option.");
    LockFilamentButtons(0);
}

static void FilamentHeatEntered(void *digits)
{
    void *text = digits;
    if (text != NULL) {
        char *point = strchr(text, '.');
        if (point != NULL) {
            *point = 0;
        }
        filamentHeat = atoi(text);
        lv_label_set_text(labelTargetTemp, text);
    }
}

static void ShowFilamentTemps(int state)
{
    lv_obj_add_flag(panelFilamentHeating, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelFilamentReady, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelTarget, LV_OBJ_FLAG_HIDDEN);
    switch (state) {
    case 2:
        lv_obj_clear_flag(panelFilamentReady, LV_OBJ_FLAG_HIDDEN);
        break;
    case 1:
        lv_obj_clear_flag(panelFilamentHeating, LV_OBJ_FLAG_HIDDEN);
        break;
    default:
        lv_obj_clear_flag(panelTarget, LV_OBJ_FLAG_HIDDEN);
        break;
    }
}

static void ShowFilamentSteps(char show)
{
    lv_obj_add_flag(labelPrompt, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelHeatHint, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelStepsTitle, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelPhases, LV_OBJ_FLAG_HIDDEN);
    if (show != 0) {
        lv_obj_clear_flag(labelStepsTitle, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelPhases, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(labelPrompt, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(labelHeatHint, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowLoadPhase(unsigned int phase)
{
    ShowFilamentSteps(1);
    SetPhaseTexts(1);
    switch (phase) {
    case 0:
        MarkPhaseButton(buttonPhase1, 1);
        MarkPhaseButton(buttonPhase2, 0);
        MarkPhaseButton(buttonPhase3, 0);
        MarkPhaseText(labelPhaseText1, 1);
        MarkPhaseText(labelPhaseText2, 0);
        MarkPhaseText(labelPhaseText3, 0);
        MarkPhaseLine(panelPhaseLine1, 1);
        MarkPhaseLine(panelPhaseLine2, 0);
        ShowFilamentTemps(1);
        LockFilamentButtons(1);
        break;
    case 1:
        MarkPhaseButton(buttonPhase1, 1);
        MarkPhaseButton(buttonPhase2, 1);
        MarkPhaseButton(buttonPhase3, 0);
        MarkPhaseText(labelPhaseText1, 1);
        MarkPhaseText(labelPhaseText2, 1);
        MarkPhaseText(labelPhaseText3, 0);
        MarkPhaseLine(panelPhaseLine1, 2);
        MarkPhaseLine(panelPhaseLine2, 1);
        ShowFilamentTemps(2);
        LockFilamentButtons(1);
        break;
    case 2:
        MarkPhaseButton(buttonPhase1, 1);
        MarkPhaseButton(buttonPhase2, 1);
        MarkPhaseButton(buttonPhase3, 1);
        MarkPhaseText(labelPhaseText1, 1);
        MarkPhaseText(labelPhaseText2, 1);
        MarkPhaseText(labelPhaseText3, 1);
        MarkPhaseLine(panelPhaseLine1, 2);
        MarkPhaseLine(panelPhaseLine2, 2);
        ShowFilamentTemps(0);
        if (IsPrintOver() || IsPrintInPause()) {
            LockFilamentButtons(0);
        }
        filamentAction = 0;
        filamentMoves = 0;
        CmdSetHeaterTemp(targetBefore, 1);
        break;
    }
}

static void ShowUnloadPhase(int phase)
{
    ShowFilamentSteps(1);
    SetPhaseTexts(0);
    switch (phase) {
    case 0:
        MarkPhaseButton(buttonPhase1, 1);
        MarkPhaseButton(buttonPhase2, 0);
        MarkPhaseButton(buttonPhase3, 0);
        MarkPhaseButton(buttonPhase4, 0);
        MarkPhaseText(labelPhaseText1, 1);
        MarkPhaseText(labelPhaseText2, 0);
        MarkPhaseText(labelPhaseText3, 0);
        MarkPhaseText(labelPhaseText4, 0);
        MarkPhaseLine(panelPhaseLine1, 1);
        MarkPhaseLine(panelPhaseLine2, 0);
        MarkPhaseLine(panelPhaseLine3, 0);
        ShowFilamentTemps(1);
        LockFilamentButtons(1);
        break;
    case 1:
        MarkPhaseButton(buttonPhase1, 1);
        MarkPhaseButton(buttonPhase2, 1);
        MarkPhaseButton(buttonPhase3, 0);
        MarkPhaseButton(buttonPhase4, 0);
        MarkPhaseText(labelPhaseText1, 1);
        MarkPhaseText(labelPhaseText2, 1);
        MarkPhaseText(labelPhaseText3, 0);
        MarkPhaseText(labelPhaseText4, 0);
        MarkPhaseLine(panelPhaseLine1, 2);
        MarkPhaseLine(panelPhaseLine2, 1);
        MarkPhaseLine(panelPhaseLine3, 0);
        ShowFilamentTemps(2);
        LockFilamentButtons(1);
        break;
    case 2:
        MarkPhaseButton(buttonPhase1, 1);
        MarkPhaseButton(buttonPhase2, 1);
        MarkPhaseButton(buttonPhase3, 1);
        MarkPhaseButton(buttonPhase4, 0);
        MarkPhaseText(labelPhaseText1, 1);
        MarkPhaseText(labelPhaseText2, 1);
        MarkPhaseText(labelPhaseText3, 1);
        MarkPhaseText(labelPhaseText4, 0);
        MarkPhaseLine(panelPhaseLine1, 2);
        MarkPhaseLine(panelPhaseLine2, 2);
        MarkPhaseLine(panelPhaseLine3, 1);
        ShowFilamentTemps(2);
        LockFilamentButtons(1);
        break;
    case 3:
        MarkPhaseButton(buttonPhase1, 1);
        MarkPhaseButton(buttonPhase2, 1);
        MarkPhaseButton(buttonPhase3, 1);
        MarkPhaseButton(buttonPhase4, 1);
        MarkPhaseText(labelPhaseText1, 1);
        MarkPhaseText(labelPhaseText2, 1);
        MarkPhaseText(labelPhaseText3, 1);
        MarkPhaseText(labelPhaseText4, 1);
        MarkPhaseLine(panelPhaseLine1, 2);
        MarkPhaseLine(panelPhaseLine2, 2);
        MarkPhaseLine(panelPhaseLine3, 2);
        ShowFilamentTemps(0);
        if (IsPrintOver() || IsPrintInPause()) {
            LockFilamentButtons(0);
        }
        filamentAction = 0;
        filamentMoves = 0;
        CmdSetHeaterTemp(targetBefore, 1);
        break;
    default:
        break;
    }
}

static void MarkPhaseButton(lv_obj_t *button, char reached)
{
    if (button != NULL) {
        if (reached != 0) {
            lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_bg_color(button, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

static void MarkPhaseText(lv_obj_t *label, char reached)
{
    if (label != NULL) {
        if (reached != 0) {
            lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_color(label, lv_color_hex(0x9A9DA0), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

static void MarkPhaseLine(lv_obj_t *line, unsigned int state)
{
    if (line == NULL) {
        return;
    }
    switch (state) {
    case 0:
        lv_obj_set_style_bg_color(line, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_dir(line, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 1:
        lv_obj_set_style_bg_color(line, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_dir(line, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
        break;
    case 2:
        lv_obj_set_style_bg_color(line, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_grad_dir(line, LV_GRAD_DIR_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void SetPhaseTexts(char load)
{
    if (load != 0) {
        lv_obj_add_flag(buttonPhase4, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(labelPhaseText4, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelPhaseLine3, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelPhaseText1, textNozzleHeating_2[GetLanguage()]);
        lv_label_set_text(labelStepsTitle, textLoad[GetLanguage()]);
        lv_label_set_text(labelPhaseText2, textExtruding[GetLanguage()]);
        lv_label_set_text(labelPhaseText3, textFinish_1[GetLanguage()]);
    } else {
        lv_obj_clear_flag(buttonPhase4, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(labelPhaseText4, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelPhaseLine3, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelPhaseText1, textNozzleHeating_2[GetLanguage()]);
        lv_label_set_text(labelStepsTitle, textUnload[GetLanguage()]);
        lv_label_set_text(labelPhaseText2, textPrepare[GetLanguage()]);
        lv_label_set_text(labelPhaseText3, textRetracting[GetLanguage()]);
        lv_label_set_text(labelPhaseText4, textFinish_2[GetLanguage()]);
    }
}

static void LockFilamentButtons(bool lock)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6061", "refresh the filament state:%d.", lock);
    if (lock) {
        lv_obj_add_state(buttonLoad, LV_STATE_DISABLED);
        lv_obj_add_state(buttonUnload, LV_STATE_DISABLED);
        lv_obj_add_state(labelLoad, LV_STATE_DISABLED);
        lv_obj_add_state(labelUnload, LV_STATE_DISABLED);
    } else {
        lv_obj_clear_state(buttonLoad, LV_STATE_DISABLED);
        lv_obj_clear_state(buttonUnload, LV_STATE_DISABLED);
        lv_obj_clear_state(labelLoad, LV_STATE_DISABLED);
        lv_obj_clear_state(labelUnload, LV_STATE_DISABLED);
    }
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
        deviceModel == 1017 || deviceModel == 1018) {
        ColorBoxBlockButtons(lock);
    }
}

void AxisMoveNextFilamentStep(int result)
{
    if (filamentAction == 1) {
        if (result == 2) {
            if (filamentMoves != 0) {
                ShowLoadPhase(2);
            }
        } else if (result == 1) {
            ShowLoadPhase(2);
        }
    } else if (filamentAction == 2) {
        if (result == 2) {
            if (filamentMoves == 1) {
                ShowUnloadPhase(2);
                CmdMoveAxis(4, 0, 110.0f, 300);
                filamentMoves = 2;
            } else if (filamentMoves > 1) {
                ShowUnloadPhase(3);
            }
        } else if (result == 1) {
            ShowUnloadPhase(3);
        }
    }
}

void AxisMoveRefreshFilament(void)
{
    if (systemState.printState == 1) {
        LockFilamentButtons(1);
    } else if (systemState.printState == 2 || IsPrintIdle()) {
        if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
            deviceModel == 1017 || deviceModel == 1018) {
            if (!IsFilamentMoving()) {
                LockFilamentButtons(0);
            }
        } else if (filamentAction == 0 && filamentMoves == 0) {
            LockFilamentButtons(0);
        }
        if (systemState.preparing) {
            LockFilamentButtons(1);
        }
    } else if (1) {
        LockFilamentButtons(1);
    }
}

void AxisMoveShowFilamentTemp(const char *current, const char *target)
{
    if (!IsAxisMoveShown()) {
        return;
    }
    if (labelFilamentTemp != NULL && *current != '\0') {
        lv_label_set_text_fmt(labelFilamentTemp, "%s°C", current);
    }
    if (labelFilamentTarget != NULL && *target != '\0') {
        lv_label_set_text_fmt(labelFilamentTarget, "%s°C", target);
        lv_label_set_text_fmt(labelFilamentReadyTemp, "%s°C", target);
    }
    ColorBoxSetNozzleTemp(atoi(current), atoi(target));
}

void AxisMoveShowFilamentStep(int action, int step)
{
    if (!IsPrintOver() && !IsPrintInPause()) {
        return;
    }
    if (action == 1) {
        switch (step) {
        case 2:
            if (timerFilament != NULL) {
                lv_timer_set_repeat_count(timerFilament, 0);
            }
            ShowLoadPhase(0);
            break;
        case 4:
            ShowLoadPhase(1);
            break;
        case 100:
            ShowLoadPhase(2);
            break;
        default:
            break;
        }
    }
    if (action == 2) {
        switch (step) {
        case 2:
            if (timerFilament != NULL) {
                lv_timer_set_repeat_count(timerFilament, 0);
            }
            ShowUnloadPhase(0);
            break;
        case 4:
            ShowUnloadPhase(1);
            break;
        case 5:
            ShowUnloadPhase(2);
            break;
        case 100:
            ShowUnloadPhase(3);
        }
    }
}

void AxisMoveShowFilamentLanguage(void)
{
    if (labelHeatHint != NULL) {
        if (isModel1007) {
            lv_label_set_text(labelHeatHint, text220IsOnlySuitableForPLA[GetLanguage()]);
        } else {
            lv_label_set_text(labelHeatHint, textTemperatureWillHeatUpTo240[GetLanguage()]);
        }
    }
    if (labelPrompt != NULL) {
        lv_label_set_text(labelPrompt, textPrompt[GetLanguage()]);
    }
    if (labelLoad != NULL) {
        lv_label_set_text(labelLoad, textLoad[GetLanguage()]);
        FitLabel(labelLoad, lv_font25.font, 0, 0, 220, 0);
        lv_obj_update_layout(buttonLoad);
        FitButton(buttonLoad, labelLoad, 10, 0, 116, 60);
    }
    if (labelUnload != NULL) {
        lv_label_set_text(labelUnload, textUnload[GetLanguage()]);
        FitLabel(labelUnload, lv_font25.font, 0, 0, 220, 0);
        lv_obj_update_layout(buttonUnload);
        FitButton(buttonUnload, labelUnload, 10, 0, 116, 60);
    }
    if (labelTargetTitle != NULL) {
        lv_label_set_text(labelTargetTitle, textNozzleTemp_1[GetLanguage()]);
    }
    if (labelPhaseText1 != NULL) {
        lv_label_set_text(labelPhaseText1, textNozzleHeating_2[GetLanguage()]);
    }
    if (labelStepsTitle != NULL) {
        for (int i = 0; i <= 10; i++) {
            if (strcmp(lv_label_get_text(labelStepsTitle), textLoad[i]) == 0) {
                lv_label_set_text(labelStepsTitle, textLoad[GetLanguage()]);
                break;
            }
            if (strcmp(lv_label_get_text(labelStepsTitle), textUnload[i]) == 0) {
                lv_label_set_text(labelStepsTitle, textUnload[GetLanguage()]);
                break;
            }
        }
    }
    if (labelPhaseText2 != NULL) {
        for (int i = 0; i <= 10; i++) {
            if (strcmp(lv_label_get_text(labelPhaseText2), textExtruding[i]) == 0) {
                lv_label_set_text(labelPhaseText2, textExtruding[GetLanguage()]);
                break;
            }
            if (strcmp(lv_label_get_text(labelPhaseText2), textPrepare[i]) == 0) {
                lv_label_set_text(labelPhaseText2, textPrepare[GetLanguage()]);
                break;
            }
        }
    }
    if (labelPhaseText3 != NULL) {
        for (int i = 0; i <= 10; i++) {
            if (strcmp(lv_label_get_text(labelPhaseText3), textFinish_1[i]) == 0) {
                lv_label_set_text(labelPhaseText3, textFinish_1[GetLanguage()]);
                break;
            }
            if (strcmp(lv_label_get_text(labelPhaseText3), textRetracting[i]) == 0) {
                lv_label_set_text(labelPhaseText3, textRetracting[GetLanguage()]);
                break;
            }
        }
    }
    if (labelPhaseText4 != NULL) {
        lv_label_set_text(labelPhaseText4, textFinish_2[GetLanguage()]);
    }
    if (labelSpeed != NULL && speedChoice == 3) {
        lv_obj_set_style_text_font(labelSpeed, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(labelSpeed, textSilent[GetLanguage()]);
    }
    if (labelSpeedTitle != NULL) {
        for (int i = 0; i <= 3; i++) {
            char text[256] = {0};
            switch (i) {
            case 0:
                snprintf(text, sizeof(text), "%s", textUltrafast125[GetLanguage()]);
                break;
            case 1:
                snprintf(text, sizeof(text), "%s", textStandard100[GetLanguage()]);
                break;
            case 2:
                snprintf(text, sizeof(text), "%s", textStable50[GetLanguage()]);
                break;
            case 3:
                snprintf(text, sizeof(text), "%s", textSilent[GetLanguage()]);
                break;
            default:
                break;
            }
            lv_checkbox_set_text(checkboxesSpeed[i], text);
            lv_label_set_text(labelSpeedTitle, textPrintSpeed[GetLanguage()]);
            lv_obj_align_to(panelSpeedModes, labelSpeedTitle, LV_ALIGN_OUT_BOTTOM_MID, 10, 20);
        }
    }
}

int AxisMoveGetFilamentAction(void)
{
    return filamentAction;
}

static void PlaceSpeed(char silent)
{
    if (silent != 0) {
        lv_obj_add_flag(imageSpeed, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_font(labelSpeed, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_center(labelSpeed);
    } else {
        lv_obj_clear_flag(imageSpeed, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_style_text_font(labelSpeed, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(labelSpeed, LV_ALIGN_RIGHT_MID, 0, 0);
    }
}

static void ui_event_speedChoice(lv_event_t *e)
{
    uint32_t *chosen = lv_event_get_user_data(e);
    lv_obj_t *currentTarget = lv_event_get_current_target(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *child = lv_obj_get_child(currentTarget, *chosen);
    if (target == currentTarget) {
        return;
    }
    lv_obj_clear_state(child, LV_STATE_CHECKED);
    lv_obj_add_state(target, LV_STATE_CHECKED);
    *chosen = lv_obj_get_index(target);
    lv_obj_add_flag(lv_obj_get_child(child, 0), LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(lv_obj_get_child(target, 0), LV_OBJ_FLAG_HIDDEN);
    if (*chosen == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6359", "set speed 125 percent");
        PlaceSpeed(0);
        lv_label_set_text_fmt(labelSpeed, "%d#83868b %%#", 125);
        CmdSetQuietMode(0);
        CmdSetPrintSpeed(125);
        CmdGetQuietMode();
    } else if (*chosen == 1) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6366", "set speed 100 percent");
        PlaceSpeed(0);
        lv_label_set_text_fmt(labelSpeed, "%d#83868b %%#", 100);
        CmdSetQuietMode(0);
        CmdSetPrintSpeed(100);
        CmdGetQuietMode();
    } else if (*chosen == 2) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6373", "set speed 50 percent");
        PlaceSpeed(0);
        lv_label_set_text_fmt(labelSpeed, "%d#83868b %%#", 50);
        CmdSetQuietMode(0);
        CmdSetPrintSpeed(50);
        CmdGetQuietMode();
    } else if (*chosen == 3) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6380", "open the silent mode");
        PlaceSpeed(1);
        lv_label_set_text(labelSpeed, textSilent[GetLanguage()]);
        CmdSetQuietMode(1);
        CmdGetQuietMode();
    }
    lv_obj_add_flag(panelSpeedBack, LV_OBJ_FLAG_HIDDEN);
    if (lv_layer_top() != NULL) {
        lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6391", "speed Selected radio buttons: %d\n", speedChoice);
}

static void AddSpeedLine(lv_obj_t *parent, lv_obj_t *panel, unsigned short x, unsigned short y, unsigned short width,
                         unsigned short height, lv_color_t color)
{
    panel = lv_obj_create(parent);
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
}

static lv_obj_t *AddSpeedChoice(lv_obj_t *parent, unsigned short x, unsigned short y, const char *text)
{
    lv_obj_t *checkbox = lv_checkbox_create(parent);
    lv_obj_set_pos(checkbox, x, y);
    lv_obj_set_width(checkbox, LV_SIZE_CONTENT);
    lv_obj_set_height(checkbox, LV_SIZE_CONTENT);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_radius(checkbox, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_checkbox_set_text(checkbox, text);
    lv_obj_set_style_text_font(checkbox, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x9B9FA5), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkbox, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkbox, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_img_src(checkbox, NULL, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_pad_column(checkbox, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    return checkbox;
}

static lv_obj_t *AddSpeedDot(lv_obj_t *parent)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_style_radius(panel, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panel, 17, 17);
    lv_obj_set_pos(panel, 8, 8);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    return panel;
}

static void ui_event_speedBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowSpeedBox(0);
    }
}

static void CreateSpeedBox(void)
{
    char scratch[64] __attribute__((unused)) = {0};
    panelSpeedBack = lv_obj_create(lv_scr_act());
    lv_obj_set_width(panelSpeedBack, 720);
    lv_obj_set_height(panelSpeedBack, 480);
    lv_obj_set_align(panelSpeedBack, LV_ALIGN_RIGHT_MID);
    lv_obj_clear_flag(panelSpeedBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSpeedBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSpeedBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSpeedBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelSpeedBack, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_pad_all(panelSpeedBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSpeedBox = lv_obj_create(panelSpeedBack);
    lv_obj_set_width(panelSpeedBox, 462);
    lv_obj_set_height(panelSpeedBox, 480);
    lv_obj_clear_flag(panelSpeedBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSpeedBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSpeedBox, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSpeedBox, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSpeedBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelSpeedBox, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_t *panel = lv_obj_create(panelSpeedBox);
    lv_obj_set_width(panel, 370);
    lv_obj_set_height(panel, 450);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
    panelSpeedModes = lv_obj_create(panel);
    lv_obj_set_size(panelSpeedModes, 330, 400);
    lv_obj_set_style_radius(panelSpeedModes, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelSpeedModes, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(panelSpeedModes, ui_event_speedChoice, LV_EVENT_CLICKED, &speedChoice);
    lv_obj_set_style_border_width(panelSpeedModes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSpeedModes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSpeedModes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSpeedModes, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (int i = 0; i <= 3; i++) {
        char text[256] = {0};
        switch (i) {
        case 0:
            snprintf(text, sizeof(text), "%s%s", textUltrafast125[GetLanguage()], speedTexts[i]);
            break;
        case 1:
            snprintf(text, sizeof(text), "%s%s", textStandard100[GetLanguage()], speedTexts[i]);
            break;
        case 2:
            snprintf(text, sizeof(text), "%s%s", textStable50[GetLanguage()], speedTexts[i]);
            break;
        case 3:
            snprintf(text, sizeof(text), "%s", textSilent[GetLanguage()]);
            break;
        default:
            break;
        }
        checkboxesSpeed[i] = AddSpeedChoice(panelSpeedModes, 0, i * 75, text);
        panelsSpeedDot[i] = AddSpeedDot(checkboxesSpeed[i]);
    }
    for (int i = 0; i <= 2; i++) {
        AddSpeedLine(panelSpeedModes, panelsSpeedLine[i], 15, i * 75 + 31, 2, 44, lv_color_hex(0x9B9FA5));
    }
    lv_obj_add_state(checkboxesSpeed[1], LV_STATE_CHECKED);
    lv_obj_clear_flag(panelsSpeedDot[1], LV_OBJ_FLAG_HIDDEN);
    speedChoice = 1;
    labelSpeedTitle = lv_label_create(panel);
    lv_obj_set_width(labelSpeedTitle, 200);
    lv_obj_set_height(labelSpeedTitle, LV_SIZE_CONTENT);
    lv_label_set_text(labelSpeedTitle, textPrintSpeed[GetLanguage()]);
    lv_obj_align(labelSpeedTitle, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_set_style_text_color(labelSpeedTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSpeedTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSpeedTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSpeedTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panelSpeedBack, ui_event_speedBack, LV_EVENT_ALL, NULL);
    lv_obj_align_to(panelSpeedModes, labelSpeedTitle, LV_ALIGN_OUT_BOTTOM_MID, 10, 20);
}

static void ShowSpeedBox(char show)
{
    if (panelSpeedBack == NULL) {
        return;
    }
    if (show != 0) {
        lv_obj_clear_flag(panelSpeedBack, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_parent(panelSpeedBack, lv_scr_act());
    } else {
        lv_obj_add_flag(panelSpeedBack, LV_OBJ_FLAG_HIDDEN);
    }
}

void AxisMoveShowPrintSpeed(void)
{
    lv_obj_clear_state(checkboxesSpeed[speedChoice], LV_STATE_CHECKED);
    lv_obj_add_flag(panelsSpeedDot[speedChoice], LV_OBJ_FLAG_HIDDEN);
    if (systemState.filamentSensor != 0) {
        PlaceSpeed(1);
        lv_label_set_text(labelSpeed, textSilent[GetLanguage()]);
        speedChoice = 3;
    } else {
        PlaceSpeed(0);
        if (atoi(printSpeedText) == 125) {
            lv_label_set_text_fmt(labelSpeed, "%d#83868b %%#", 125);
            speedChoice = 0;
        } else if (atoi(printSpeedText) == 100) {
            lv_label_set_text_fmt(labelSpeed, "%d#83868b %%#", 100);
            speedChoice = 1;
        } else if (atoi(printSpeedText) == 50) {
            lv_label_set_text_fmt(labelSpeed, "%d#83868b %%#", 50);
            speedChoice = 2;
        }
    }
    lv_obj_add_state(checkboxesSpeed[speedChoice], LV_STATE_CHECKED);
    lv_obj_clear_flag(panelsSpeedDot[speedChoice], LV_OBJ_FLAG_HIDDEN);
}

void AxisMoveShowAiSwitches(AiState state)
{
    if (systemState.modelCamera == 0) {
        logcImpl(2, "k1_horizontal_ui/ui_screen_AxisMove.c:6667", "don't exist camera");
    }
    if (state.aiSwitch != 0) {
        if (!lv_obj_has_state(switchDetection, LV_STATE_CHECKED)) {
            lv_obj_add_state(switchDetection, LV_STATE_CHECKED);
        }
    } else if (lv_obj_has_state(switchDetection, LV_STATE_CHECKED)) {
        lv_obj_clear_state(switchDetection, LV_STATE_CHECKED);
    }
    if (state.flowCalibration != 0) {
        if (!lv_obj_has_state(switchPressureAdvance, LV_STATE_CHECKED)) {
            lv_obj_add_state(switchPressureAdvance, LV_STATE_CHECKED);
        }
    } else if (lv_obj_has_state(switchPressureAdvance, LV_STATE_CHECKED)) {
        lv_obj_clear_state(switchPressureAdvance, LV_STATE_CHECKED);
    }
    if (state.faultEndstop != 0) {
        if (!lv_obj_has_state(checkboxPause, LV_STATE_CHECKED)) {
            lv_obj_add_state(checkboxPause, LV_STATE_CHECKED);
        }
    } else if (lv_obj_has_state(checkboxPause, LV_STATE_CHECKED)) {
        lv_obj_clear_state(checkboxPause, LV_STATE_CHECKED);
    }
    if (state.flowSwitch == 1) {
        lv_label_set_text(labelSensitivityNow, textNormal_1[GetLanguage()]);
    } else {
        lv_label_set_text(labelSensitivityNow, textPro[GetLanguage()]);
    }
    if (state.flowPercent != 0) {
        if (!lv_obj_has_state(switchFlowRatio, LV_STATE_CHECKED)) {
            lv_obj_add_state(switchFlowRatio, LV_STATE_CHECKED);
        }
    } else if (lv_obj_has_state(switchFlowRatio, LV_STATE_CHECKED)) {
        lv_obj_clear_state(switchFlowRatio, LV_STATE_CHECKED);
    }
    if (state.wasteSwitch != 0) {
        if (!lv_obj_has_state(switchWaste, LV_STATE_CHECKED)) {
            lv_obj_add_state(switchWaste, LV_STATE_CHECKED);
        }
    } else if (lv_obj_has_state(switchWaste, LV_STATE_CHECKED)) {
        lv_obj_clear_state(switchWaste, LV_STATE_CHECKED);
    }
}

void AxisMoveEmpty(void)
{
    lv_obj_clear_flag(panelFans, LV_OBJ_FLAG_HIDDEN);
}

void AxisMoveShowFanSwitch(bool on)
{
    if (on == fanSwitchOn) {
        return;
    }
    fanSwitchOn = on;
    if (IsAxisMoveShown()) {
        ShowFanButton(fanSwitchOn != 0);
    }
}

void AxisMoveShowBedWait(bool on)
{
    if (on) {
        lv_obj_add_state(switchBedWait, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(switchBedWait, LV_STATE_CHECKED);
    }
}

static void ShowFanButton(bool on)
{
    if (imageFanButton == NULL) {
        return;
    }
    char path[256] = {0};
    if (on) {
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "axiscoolpagefan_open.png");
    } else {
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "axiscoolpagefan.png");
    }
    lv_img_set_src(imageFanButton, path);
}

static void PlaceSettings(void)
{
    signed char language = GetLanguage();
    if (language == 0 || language == 9 || language == 10) {
        if (deviceModel == 1017) {
            if (panelSensitivity != NULL) {
                lv_obj_align(panelSensitivity, LV_ALIGN_TOP_LEFT, 25, 21);
            }
        } else if (panelSensitivity != NULL && labelDetectionHint != NULL) {
            lv_obj_align_to(panelSensitivity, labelDetectionHint, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
        }
        int gap = 20;
        if (lv_obj_has_flag(panelBedWait, LV_OBJ_FLAG_HIDDEN)) {
            gap = 30;
        }
        if (panelPressureAdvance != NULL && panelSensitivity != NULL) {
            lv_obj_align_to(panelPressureAdvance, panelSensitivity, LV_ALIGN_OUT_BOTTOM_LEFT, -21, gap);
        }
        if (panelFlowRatio != NULL && panelPressureAdvance != NULL) {
            lv_obj_align_to(panelFlowRatio, panelPressureAdvance, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
        }
        if (deviceModel == 1017) {
            if (panelBedWait != NULL && !lv_obj_has_flag(panelBedWait, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_align(panelBedWait, LV_ALIGN_TOP_LEFT, 25, 21);
            }
        } else if (deviceModel == 1015) {
            if (panelBedWait != NULL && panelSensitivity != NULL) {
                lv_obj_align_to(panelBedWait, panelSensitivity, LV_ALIGN_OUT_BOTTOM_LEFT, -21, gap);
            }
        } else if (panelBedWait != NULL && panelFlowRatio != NULL) {
            lv_obj_align_to(panelBedWait, panelFlowRatio, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
        }
        if (lv_obj_has_flag(panelBedWait, LV_OBJ_FLAG_HIDDEN)) {
            if (panelWaste != NULL && panelBedWait != NULL) {
                lv_obj_align_to(panelWaste, panelFlowRatio, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
            }
        } else if (panelWaste != NULL && panelBedWait != NULL) {
            lv_obj_align_to(panelWaste, panelBedWait, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
        }
    } else {
        if (deviceModel == 1017) {
            if (panelSensitivity != NULL) {
                lv_obj_align(panelSensitivity, LV_ALIGN_TOP_LEFT, 25, 21);
            }
        } else if (panelSensitivity != NULL && labelDetectionHint != NULL) {
            lv_obj_align_to(panelSensitivity, labelDetectionHint, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 8);
        }
        int gapSmall = 10;
        if (lv_obj_has_flag(panelBedWait, LV_OBJ_FLAG_HIDDEN)) {
            gapSmall = 25;
        }
        if (panelPressureAdvance != NULL && panelSensitivity != NULL) {
            lv_obj_align_to(panelPressureAdvance, panelSensitivity, LV_ALIGN_OUT_BOTTOM_LEFT, -21, gapSmall);
        }
        if (panelFlowRatio != NULL && panelPressureAdvance != NULL) {
            lv_obj_align_to(panelFlowRatio, panelPressureAdvance, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gapSmall);
        }
        if (deviceModel == 1017) {
            if (panelBedWait != NULL && !lv_obj_has_flag(panelBedWait, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_align(panelBedWait, LV_ALIGN_TOP_LEFT, 25, 21);
            }
        } else if (deviceModel == 1015) {
            if (panelBedWait != NULL && panelSensitivity != NULL) {
                lv_obj_align_to(panelBedWait, panelSensitivity, LV_ALIGN_OUT_BOTTOM_LEFT, -21, gapSmall);
            }
        } else if (panelBedWait != NULL && panelFlowRatio != NULL) {
            lv_obj_align_to(panelBedWait, panelFlowRatio, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gapSmall);
        }
        if (lv_obj_has_flag(panelBedWait, LV_OBJ_FLAG_HIDDEN)) {
            if (panelWaste != NULL && panelBedWait != NULL) {
                lv_obj_align_to(panelWaste, panelFlowRatio, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gapSmall);
            }
        } else if (panelWaste != NULL && panelBedWait != NULL) {
            lv_obj_align_to(panelWaste, panelBedWait, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gapSmall);
        }
    }
    if (labelBedWait != NULL && panelBedWaitHelp != NULL) {
        lv_obj_align_to(panelBedWaitHelp, labelBedWait, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
    if (deviceModel == 1017 || deviceModel == 1015) {
        if (panelBedWaitTipsBox != NULL && panelBedWait != NULL) {
            lv_obj_align_to(panelBedWaitTipsBox, panelBedWait, LV_ALIGN_OUT_BOTTOM_LEFT, 0, -2);
        }
        if (imageBedWaitTipsArrow != NULL && panelBedWaitHelp != NULL) {
            lv_obj_align_to(imageBedWaitTipsArrow, panelBedWaitHelp, LV_ALIGN_OUT_BOTTOM_MID, 0, 2);
        }
    } else {
        if (panelBedWaitTipsBox != NULL && panelBedWait != NULL) {
            lv_obj_align_to(panelBedWaitTipsBox, panelBedWait, LV_ALIGN_OUT_TOP_LEFT, 0, 2);
        }
        if (imageBedWaitTipsArrow != NULL && panelBedWaitHelp != NULL) {
            lv_obj_align_to(imageBedWaitTipsArrow, panelBedWaitHelp, LV_ALIGN_OUT_TOP_MID, 0, -2);
        }
    }
}

static void ui_event_checkTips(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6967", "close manualchecktipsBg");
        HideCheckTips();
    }
}

static void HideCheckTips(void)
{
    if (panelCheckTips != NULL && !lv_obj_has_flag(panelCheckTips, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_add_flag(panelCheckTips, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowCheckTips(const lv_obj_t *anchor, int number, const lv_obj_t *box)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_AxisMove.c:6980", "create manualcheck tips, tipsnumber:%d", number);
    if (panelCheckTips == NULL) {
        panelCheckTips = lv_obj_create(ui_screen_AxisMove);
        lv_obj_set_width(panelCheckTips, 800);
        lv_obj_set_height(panelCheckTips, 480);
        lv_obj_add_flag(panelCheckTips, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(panelCheckTips, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelCheckTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panelCheckTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(panelCheckTips, ui_event_checkTips, LV_EVENT_CLICKED, NULL);
        labelCheckTips = lv_label_create(panelCheckTips);
        lv_obj_set_width(labelCheckTips, 646);
        lv_obj_set_height(labelCheckTips, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_all(labelCheckTips, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(labelCheckTips, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_text_color(labelCheckTips, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelCheckTips, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelCheckTips, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelCheckTips, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(labelCheckTips, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(labelCheckTips, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(labelCheckTips, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
        imageCheckTipsArrow = lv_img_create(panelCheckTips);
        lv_obj_set_width(imageCheckTipsArrow, LV_SIZE_CONTENT);
        lv_obj_set_height(imageCheckTipsArrow, LV_SIZE_CONTENT);
        char path[256] = {0};
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_dir_up.png");
        lv_img_set_src(imageCheckTipsArrow, path);
        lv_obj_add_flag(imageCheckTipsArrow, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageCheckTipsArrow, LV_OBJ_FLAG_SCROLLABLE);
    }
    if (panelCheckTips != NULL) {
        lv_obj_clear_flag(panelCheckTips, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelCheckTips != NULL) {
        switch (number) {
        case 2:
            lv_label_set_text(labelCheckTips, textMeasuresTheOptimalBeltTensionAuto[GetLanguage()]);
            lv_obj_update_layout(labelCheckTips);
            FitLabel(labelCheckTips, lv_font24.font, 0, 0, 600, 0);
            lv_obj_update_layout(labelCheckTips);
            lv_obj_set_size(labelCheckTips, lv_obj_get_width(labelCheckTips) + 30,
                            lv_obj_get_height(labelCheckTips) + 20);
            lv_obj_align_to(labelCheckTips, box, LV_ALIGN_TOP_MID, 0, 136);
            break;
        case 3:
            lv_label_set_text(labelCheckTips, textMeasuresTheOptimalCuttingPositionOf[GetLanguage()]);
            lv_obj_update_layout(labelCheckTips);
            FitLabel(labelCheckTips, lv_font24.font, 0, 0, 600, 0);
            lv_obj_update_layout(labelCheckTips);
            lv_obj_set_size(labelCheckTips, lv_obj_get_width(labelCheckTips) + 30,
                            lv_obj_get_height(labelCheckTips) + 20);
            if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
                lv_obj_align_to(labelCheckTips, box, LV_ALIGN_TOP_MID, 0, 136);
                break;
            }
            lv_obj_align_to(labelCheckTips, box, LV_ALIGN_TOP_MID, 0, 195);
            break;
        case 4:
            lv_label_set_text(labelCheckTips, textMeasuresThePrintersOptimumResonanceFrequency[GetLanguage()]);
            lv_obj_update_layout(labelCheckTips);
            FitLabel(labelCheckTips, lv_font24.font, 0, 0, 600, 0);
            lv_obj_update_layout(labelCheckTips);
            lv_obj_set_size(labelCheckTips, lv_obj_get_width(labelCheckTips) + 30,
                            lv_obj_get_height(labelCheckTips) + 20);
            if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
                lv_obj_align_to(labelCheckTips, box, LV_ALIGN_TOP_MID, 0, 195);
                break;
            }
            lv_obj_align_to(labelCheckTips, box, LV_ALIGN_TOP_MID, 0, 260);
            break;
        default:
            break;
        }
    }
    if (imageCheckTipsArrow != NULL && anchor != NULL) {
        lv_obj_align_to(imageCheckTipsArrow, anchor, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
    }
}

void AxisMoveCheckLeveling(void)
{
    if (checkboxLeveling != NULL) {
        lv_obj_add_state(checkboxLeveling, LV_STATE_CHECKED);
        ShowDuration();
    }
}

void AxisMoveCheckBeltTension(void)
{
    if (checkboxBelts != NULL) {
        lv_obj_add_state(checkboxBelts, LV_STATE_CHECKED);
        ShowDuration();
    }
}

void AxisMoveCheckCutter(void)
{
    if (checkboxCutter != NULL) {
        lv_obj_add_state(checkboxCutter, LV_STATE_CHECKED);
        ShowDuration();
    }
}

void AxisMoveCheckInputShaping(void)
{
    if (checkboxShaping != NULL) {
        lv_obj_add_state(checkboxShaping, LV_STATE_CHECKED);
        ShowDuration();
    }
}

void AxisMoveUncheckAll(void)
{
    if (checkboxLeveling != NULL) {
        lv_obj_clear_state(checkboxLeveling, LV_STATE_CHECKED);
    }
    if (checkboxBelts != NULL) {
        lv_obj_clear_state(checkboxBelts, LV_STATE_CHECKED);
    }
    if (checkboxCutter != NULL) {
        lv_obj_clear_state(checkboxCutter, LV_STATE_CHECKED);
    }
    if (checkboxShaping != NULL) {
        lv_obj_clear_state(checkboxShaping, LV_STATE_CHECKED);
    }
    ShowDuration();
}

static void ShowDuration(void)
{
    char minutes = 0;
    if (checkboxLeveling != NULL && !lv_obj_has_flag(checkboxLeveling, LV_OBJ_FLAG_HIDDEN) &&
        lv_obj_has_state(checkboxLeveling, LV_STATE_CHECKED)) {
        minutes += 8;
    }
    if (checkboxBelts != NULL && hasBeltTension && !lv_obj_has_flag(checkboxBelts, LV_OBJ_FLAG_HIDDEN) &&
        lv_obj_has_state(checkboxBelts, LV_STATE_CHECKED)) {
        minutes++;
    }
    if (checkboxCutter != NULL && !lv_obj_has_flag(checkboxCutter, LV_OBJ_FLAG_HIDDEN) &&
        lv_obj_has_state(checkboxCutter, LV_STATE_CHECKED)) {
        minutes++;
    }
    if (checkboxShaping != NULL && !lv_obj_has_flag(checkboxShaping, LV_OBJ_FLAG_HIDDEN) &&
        lv_obj_has_state(checkboxShaping, LV_STATE_CHECKED)) {
        minutes += 5;
    }
    if (labelDuration != NULL) {
        lv_label_set_text_fmt(labelDuration, textTheSelfCheckProcessIsExpected[GetLanguage()], minutes);
        lv_obj_align_to(labelDuration, buttonStart, LV_ALIGN_OUT_TOP_RIGHT, 9, -10);
    }
}

static bool IsAxisMoveShown(void)
{
    if (lv_scr_act() == ui_screen_AxisMove) {
        return 1;
    }
    return 0;
}

void AxisMoveShowNozzleFilament(bool full)
{
    if (!IsAxisMoveShown() || imageExtruder == NULL) {
        return;
    }
    ColorBoxShowNozzleFilament(full);
    ShowExtruder(full);
}

static void ShowExtruder(bool full)
{
    char path[256] = {0};
    if (full) {
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "EstateNormal.png");
    } else {
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "EstateRunout.png");
    }
    if (imageExtruder != NULL) {
        lv_img_set_src(imageExtruder, path);
    }
}

static void ShowExtruderMoves(char extrude)
{
    char path[256] = {0};
    bool empty = IsFilamentSensorEmpty();
    if (extrude != 0) {
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 empty ? "EstateRunoutIn.png" : "EstateIn.png");
    } else {
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 empty ? "EstateRunoutOut.png" : "EstateOut.png");
    }
    if (imageExtruder != NULL) {
        lv_img_set_src(imageExtruder, path);
    }
}

bool IsFilamentSensorEmpty(void)
{
    return filamentSensorState == '4';
}

static void PlaceTemps(void)
{
    lv_coord_t height = (lv_obj_get_height(panelTemps) - 9) / 5;
    int top = 0;
    int line = 2;
    if (panelChamber != NULL) {
        lv_obj_add_flag(panelChamber, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelChamberHeating != NULL) {
        lv_obj_add_flag(panelChamberHeating, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelLine3 != NULL) {
        lv_obj_add_flag(panelLine3, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelNozzle != NULL) {
        lv_obj_set_height(panelNozzle, height);
    }
    if (panelNozzleHeating != NULL) {
        lv_obj_set_height(panelNozzleHeating, height);
    }
    int row = 1;
    if (panelLine1 != NULL) {
        lv_obj_set_y(panelLine1, height * row + top + line * (row - 1));
    }
    if (panelBed != NULL) {
        lv_obj_set_height(panelBed, height);
        lv_obj_set_y(panelBed, height * row + top + line * row);
    }
    if (panelBedHeating != NULL) {
        lv_obj_set_height(panelBedHeating, height);
        lv_obj_set_y(panelBedHeating, height * row + top + line * row);
    }
    row++;
    if (panelLine2 != NULL) {
        lv_obj_set_y(panelLine2, height * row + top + line * (row - 1));
    }
    if (panelSpeed != NULL) {
        lv_obj_set_height(panelSpeed, height);
        lv_obj_set_y(panelSpeed, height * row + top + line * row);
    }
    row++;
    if (panelLine4 != NULL) {
        lv_obj_set_y(panelLine4, height * row + top + line * (row - 1));
    }
    if (panelMotorsOff != NULL) {
        lv_obj_set_height(panelMotorsOff, height);
        lv_obj_set_y(panelMotorsOff, height * row + top + line * row);
    }
    row++;
    if (panelLine5 != NULL) {
        lv_obj_set_y(panelLine5, height * row + top + line * (row - 1));
    }
    if (panelFanButton != NULL) {
        lv_obj_set_height(panelFanButton, height);
        lv_obj_set_y(panelFanButton, height * row + top + line * row);
    }
}

static void HideDetection(void)
{
    lv_obj_add_flag(labelDetection, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(switchDetection, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(labelDetectionHint, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelSensitivity, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(checkboxPause, LV_OBJ_FLAG_HIDDEN);
}

void AxisMoveHideSettings(void)
{
    if (imageSettingsLeft != NULL) {
        lv_obj_add_flag(imageSettingsLeft, LV_OBJ_FLAG_HIDDEN);
    }
    if (imageSettingsRight != NULL) {
        lv_obj_add_flag(imageSettingsRight, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelSettingsTab != NULL) {
        lv_obj_add_flag(panelSettingsTab, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelSettings != NULL) {
        lv_obj_add_flag(panelSettings, LV_OBJ_FLAG_HIDDEN);
    }
}

static void PlaceFanHelp(void)
{
    if (labelHelpModelFan != NULL && imageFanHelp != NULL) {
        lv_obj_align_to(labelHelpModelFan, imageFanHelp, LV_ALIGN_OUT_LEFT_MID, -20, -70);
    }
    if (labelHelpSideFan != NULL) {
        lv_obj_add_flag(labelHelpSideFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelHelpBackFan != NULL) {
        lv_obj_add_flag(labelHelpBackFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelHelpPtcFan != NULL) {
        lv_obj_add_flag(labelHelpPtcFan, LV_OBJ_FLAG_HIDDEN);
    }
}

static void HideOtherFans(void)
{
    if (imageSideFan != NULL) {
        lv_obj_add_flag(imageSideFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelSideFan != NULL) {
        lv_obj_add_flag(labelSideFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelSideFanHelp != NULL) {
        lv_obj_add_flag(panelSideFanHelp, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelSideFanHelp != NULL) {
        lv_obj_add_flag(labelSideFanHelp, LV_OBJ_FLAG_HIDDEN);
    }
    if (sliderSideFan != NULL) {
        lv_obj_add_flag(sliderSideFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelSideFanPercent != NULL) {
        lv_obj_add_flag(labelSideFanPercent, LV_OBJ_FLAG_HIDDEN);
    }
    if (imageBackFan != NULL) {
        lv_obj_add_flag(imageBackFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelBackFan != NULL) {
        lv_obj_add_flag(labelBackFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (panelBackFanHelp != NULL) {
        lv_obj_add_flag(panelBackFanHelp, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelBackFanHelp != NULL) {
        lv_obj_add_flag(labelBackFanHelp, LV_OBJ_FLAG_HIDDEN);
    }
    if (sliderBackFan != NULL) {
        lv_obj_add_flag(sliderBackFan, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelBackFanPercent != NULL) {
        lv_obj_add_flag(labelBackFanPercent, LV_OBJ_FLAG_HIDDEN);
    }
}

static void SelectTab(int tab)
{
    if (tab == currentTab) {
        return;
    }
    if (tabPage != NULL) {
        lv_obj_add_flag(tabPage, LV_OBJ_FLAG_HIDDEN);
    }
    if (tabPanel != NULL) {
        lv_obj_set_style_bg_color(tabPanel, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLeft != NULL) {
        lv_obj_set_style_img_opa(tabLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabRight != NULL) {
        lv_obj_set_style_img_opa(tabRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLabel != NULL) {
        lv_obj_set_style_text_color(tabLabel, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    bool filament = 0;
    switch (tab) {
    case 2:
        tabPage = panelFilament;
        if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
            deviceModel == 1017 || deviceModel == 1018) {
            tabPage = NULL;
        }
        tabPanel = panelFilamentTab;
        tabLabel = labelFilamentTab;
        tabLeft = imageFilamentLeft;
        tabRight = imageFilamentRight;
        filament = 1;
        break;
    case 3:
        tabPage = panelSettings;
        tabPanel = panelSettingsTab;
        tabLabel = labelSettingsTab;
        tabLeft = imageSettingsLeft;
        tabRight = imageSettingsRight;
        break;
    case 4:
        tabPage = panelCalibration;
        tabPanel = panelCalibrationTab;
        tabLabel = labelCalibrationTab;
        tabLeft = imageCalibrationLeft;
        tabRight = imageCalibrationRight;
        break;
    default:
        tabPage = panelAxis;
        tabPanel = panelAxisTab;
        tabLabel = labelAxisTab;
        tabLeft = imageAxisLeft;
        tabRight = imageAxisRight;
        break;
    }
    if (tabPage != NULL) {
        lv_obj_clear_flag(tabPage, LV_OBJ_FLAG_HIDDEN);
    }
    if (tabPanel != NULL) {
        lv_obj_set_style_bg_color(tabPanel, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLeft != NULL) {
        lv_obj_set_style_img_opa(tabLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabRight != NULL) {
        lv_obj_set_style_img_opa(tabRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLabel != NULL) {
        lv_obj_set_style_text_color(tabLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
        deviceModel == 1017 || deviceModel == 1018) {
        ColorBoxOpen(ui_screen_AxisMove, filament);
    }
    currentTab = tab;
}
