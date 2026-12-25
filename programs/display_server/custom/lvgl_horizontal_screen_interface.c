/* One function per value that more than one page shows, called by commu_thread.c; lists of files are taken apart here.
 * display-server 1.1.8.0's custom/lvgl_horizontal_screen_interface.c (0x477c8-0x4b270), 1:1 reference. GPLv3. */
#include "lvgl_horizontal_screen_interface.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_screen_Adjustment.h"
#include "ui_Screen_AutoDrySetting.h"
#include "ui_screen_AxisMove.h"
#include "ui_screen_camera_settings.h"
#include "ui_screen_CameraList.h"
#include "ui_screen_cfs_consumable_parts_replacement.h"
#include "ui_screen_consumable_parts_replacement.h"
#include "ui_Screen_CustomerService.h"
#include "ui_screen_daily_maintenance.h"
#include "ui_screen_DetectionAI.h"
#include "ui_Screen_ExcludeObject.h"
#include "ui_Screen_ExpertMode.h"
#include "ui_screen_FileManage.h"
#include "ui_Screen_MachineBeltAutoTension.h"
#include "ui_Screen_MachineCleanNozzle.h"
#include "ui_Screen_MachinePrintRecordsTest.h"
#include "ui_Screen_ManualDrySetting.h"
#include "ui_screen_ModuleTest.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_OFF.h"
#include "ui_screen_Preview.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_SelftestAll.h"
#include "ui_Screen_SelftestClearArea.h"
#include "ui_Screen_SelftestPrivacyPolicy.h"
#include "ui_Screen_SelftestScrews.h"
#include "ui_Screen_Settings.h"
#include "ui_screen_smart_light_settings.h"
#include "ui_Screen_TimezoneSettings.h"
#include "ui_Screen_Widgets.h"

static bool maintenanceDue;
static unsigned char dueCalibrations;
static uint32_t calibrationAskedMs;
static unsigned short dueParts;
static char nozzleHeating;
static char bedHeating;
static char chamberHeating;
static signed char downloadPercent;
static signed char lastDownloadPercent;
static signed char downloadWatched;
static int nozzleSteady;
static int bedSteady;
static int chamberSteady;

static void WatchNozzleTemp(short current, short target);
static void WatchBedTemp(short current, short target);
static void WatchChamberTemp(short current, short target);

void ShowNozzleTemp(short current, short target)
{
    extern void UndeclaredModuleTestShowNozzleTemp() __asm__("ModuleTestShowNozzleTemp");
    WatchNozzleTemp(current, target);
    PrintHomeShowNozzleTemp(current, target);
    AxisMoveShowNozzleTemp(current, target);
    UndeclaredModuleTestShowNozzleTemp(current, target);
    if (IsMachineTest()) {
        MachineCleanNozzleShowTemp(current, target);
    }
}

void ShowBedTemp(short current, short target)
{
    WatchBedTemp(current, target);
    PrintHomeShowBedTemp(current, target);
    AxisMoveShowBedTemp(current, target);
}

void ShowChamberTemp(short current, short target)
{
    WatchChamberTemp(current, target);
    PrintHomeShowChamberTemp(current, target);
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
        deviceModel == 1017 || deviceModel == 1018) {
        AxisMoveShowChamberTemp(current, target);
    }
}

void ShowChamberCurrentTemp(short current)
{
    AxisMoveShowChamberCurrentTemp(current);
}

void ShowFans(unsigned char model, unsigned char auxiliary, unsigned char caseFan)
{
    bool on = 0;
    if (model != 0 || auxiliary != 0 || caseFan != 0) {
        on = 1;
    }
    AxisMoveShowFanSwitch(on);
    AxisMoveShowModelFan(model);
    AxisMoveShowAuxiliaryFan(auxiliary);
    AxisMoveShowCaseFan(caseFan);
}

void ShowLight(bool on)
{
    PrintHomeShowLight(on);
}

void ShowBedWait(bool on)
{
    AxisMoveShowBedWait(on);
}

void ShowWifiLevel(int level)
{
    PrintHomeShowWifiLevel(level);
}

void ShowPrintTimes(int printed, int remaining, signed char percent, int total)
{
    PrintHomeShowTimes(printed, remaining, percent, total);
}

void ShowPrintLayer(unsigned int layer, unsigned int layers)
{
    (void)layers;
    PrintHomeSetLayer(layer);
}

void ShowPrintFileName(char *text)
{
    logcImpl(1, "custom/lvgl_horizontal_screen_interface.c:116", "start set_print_file_name %p", text);
    PrintHomeSetFile(text);
}

static void ShowPrintPicture(char *picture, unsigned short start, unsigned short end, float height, float layer)
{
    logcImpl(1, "custom/lvgl_horizontal_screen_interface.c:124", "start set_filling_chart_info %p", picture);
    PreviewSetPicture(picture, start, end, height, layer);
}

void ShowPrintState(unsigned int state)
{
    PrintHomeShowState(state);
    AxisMoveShowPrintState();
    AxisMoveRefreshFilament();
}

void ShowPowerLoss(int state)
{
    PrintHomeShowPowerLoss(state);
}

void ShowFilamentSensor(bool empty)
{
    AxisMoveShowNozzleFilament(!empty & 1);
    ModuleTestShowNozzleFilament(empty);
    if (IsMachineTest()) {
        MachineCleanNozzleShowFilament(empty);
    }
    if (!IsCfsEnabled()) {
        PrintHomeSetFilamentRunout(empty, 1);
        SetRackEmpty(empty);
    } else if (IsCfsEnabled() && !IsCfsSlotLoaded() && !IsFilamentMoving()) {
        PrintHomeSetFilamentRunout(empty, 1);
        SetRackEmpty(empty);
    }
}

void ShowHomedAxes(bool x, bool y, bool z)
{
    AxisMoveShowHomedAxes(x, y, z);
}

void ShowHomeResult(char result)
{
    AxisMoveShowHomeResult(result);
}

void ShowNetwork(bool wifi, bool wired)
{
    SettingsSetNetwork(wifi, wired);
}

void ShowWifiChanged(bool changed)
{
    SettingsSearchNetworks(changed);
}

void ShowZOffset(float offset)
{
    AdjustmentShowZOffset(offset);
}

void ShowPrintSpeed(int percent)
{
    AdjustmentShowPrintSpeed(percent);
}

void ShowPrintFlow(int percent)
{
    AdjustmentShowPrintFlow(percent);
}

void ShowFilamentStep(int step)
{
    AxisMoveNextFilamentStep(step);
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
        deviceModel == 1017 || deviceModel == 1018) {
        ColorBoxSetStep(step);
    }
}

void ShowFileCount(int count)
{
    logcImpl(1, "custom/lvgl_horizontal_screen_interface.c:224", "cur path is 3mf : %d", PreviewIs3mf());
    if (PreviewIs3mf()) {
        PreviewSetPlateCount(count);
    } else {
        FileManageShowCount(count);
    }
}

static void ShowFilePage(FileInfo *files, int count)
{
    FileManageShowFiles(files, count);
}

static void ShowPrintedPage(PrintedFile *files, int count)
{
    FileManageShowPrintedFiles(files, count);
    MachinePrintRecordsTestShowFiles(files, count);
}

void ShowPrintedFileCount(int count)
{
    FileManageShowPrintedCount(count);
    MachinePrintRecordsTestShowCount(count);
}

void ShowUdisk(bool there)
{
    FileManageShowUdisk(there);
}

void ShowUdiskScan(signed char percent)
{
    FileManageShowUdiskScan(percent);
}

void ShowLocalScan(signed char percent)
{
    FileManageShowLocalScan(percent);
}

void UnusedInterface48110(char value)
{
    (void)value;
}

void ShowScreenOn(bool on)
{
    (void)on;
    ShowScreenOff();
}

void ShowFiles(char *text, unsigned short length)
{
    filesShown = 1;
    if (length == 0 || text == NULL) {
        ShowFilePage(NULL, 0);
        return;
    }
    unsigned char count = 0;
    unsigned char used = 0;
    unsigned char index;
    char copy[length + 1];
    memset(copy, 0, sizeof(copy));
    strncpy(copy, text, length);
    char *part = strtok(copy, "\t");
    char field[257] = {0};
    FileInfo files[8] = {0};
    while (part != NULL) {
        count++;
        if (count > 8) {
            break;
        }
        used = 0;
        index = 0;
        memset(field, 0, sizeof(field));
        while (*part != 0) {
            if (*part == 0) {
                break;
            }
            if (*part == ':') {
                switch (index) {
                case 0:
                    strncpy(files[count - 1].name, field, 255);
                    break;
                case 1:
                    strncpy(files[count - 1].picture, field, 255);
                    break;
                case 2:
                    files[count - 1].printTime = atoi(field);
                    break;
                case 3:
                    files[count - 1].weight = atoi(field);
                    break;
                case 6:
                    if (atoi(field) == 1) {
                        files[count - 1].kind = 1;
                    } else if (atoi(field) == 0) {
                        files[count - 1].kind = 2;
                    } else {
                        files[count - 1].kind = 3;
                    }
                    break;
                case 8:
                    files[count - 1].time = atol(field);
                    break;
                case 9:
                    strncpy(files[count - 1].materials, field, 63);
                    break;
                case 10:
                    files[count - 1].nozzleTemp = atoi(field);
                    break;
                case 11:
                    files[count - 1].bedTemp = atoi(field);
                    break;
                case 12:
                    files[count - 1].problem = atoi(field);
                    break;
                }
                index++;
                part++;
                used = 0;
                memset(field, 0, sizeof(field));
            } else {
                field[used++] = *part;
                part++;
            }
        }
        part = strtok(NULL, "\t");
    }
    if (count > 8) {
        count = 8;
    }
    for (int i = 0; i < 8; i++) {
    }
    if (PreviewIs3mf()) {
        PreviewShowPlate(files[0].name, files[0].printTime, files[0].weight, files[0].problem);
    } else {
        ShowFilePage(files, count);
    }
    logcImpl(1, "custom/lvgl_horizontal_screen_interface.c:399", "real file num %d", count);
}

void ShowFileDetails(char *text, unsigned short length)
{
    unsigned char index = 0;
    unsigned char used = 0;
    unsigned char count = 0;
    char start[10] = {0};
    char end[10] = {0};
    char height[10] = {0};
    char layer[10] = {0};
    char picture[257] = {0};
    if (length <= 2 || text == NULL) {
        startPixel = 2;
        endPixel = 298;
        ShowPrintPicture(picture, startPixel, endPixel, 0.0f, 0.0f);
        return;
    }
    char *at = text;
    while (*at != 0) {
        count++;
        if (*at == 0 || length < (unsigned short)count) {
            break;
        }
        if (*at == '\t') {
            index++;
            at++;
            used = 0;
            continue;
        }
        switch (index) {
        case 0:
            if (used <= 8) {
                start[used++] = *at++;
            }
            break;
        case 1:
            if (used <= 8) {
                end[used++] = *at++;
            }
            break;
        case 2:
            if (used <= 8) {
                height[used++] = *at++;
            }
            break;
        case 3:
            if (used <= 8) {
                layer[used++] = *at++;
            }
            break;
        case 4:
            picture[used++] = *at++;
            break;
        }
    }
    picture[used] = 0;
    startPixel = (int)atof(start);
    endPixel = (int)atof(end);
    ShowPrintPicture(picture, startPixel, endPixel, (float)atof(height), (float)atof(layer));
}

void ShowPrintedFiles(char *text, unsigned short length)
{
    if (length == 0 || text == NULL) {
        ShowPrintedPage(NULL, 0);
        return;
    }
    unsigned char count = 0;
    unsigned char used = 0;
    unsigned char index;
    char *part = strtok(text, "\t");
    char field[257] = {0};
    PrintedFile files[3] = {0};
    while (part != NULL) {
        count++;
        if (count > 3) {
            break;
        }
        used = 0;
        index = 0;
        while (*part != 0) {
            if (*part == 0) {
                break;
            }
            if (*part == ':') {
                switch (index) {
                case 0:
                    strncpy(files[count - 1].name, field, 255);
                    break;
                case 1:
                    strncpy(files[count - 1].picture, field, 255);
                    break;
                case 2:
                    files[count - 1].time = atol(field);
                    break;
                case 3:
                    files[count - 1].duration = atoi(field);
                    break;
                case 4:
                    files[count - 1].finished = atoi(field);
                    break;
                case 5:
                    files[count - 1].fileExists = atoi(field);
                    break;
                case 6:
                    files[count - 1].startWay = atoi(field);
                    break;
                }
                index++;
                part++;
                used = 0;
                memset(field, 0, sizeof(field));
            } else {
                field[used++] = *part;
                part++;
            }
        }
        part = strtok(NULL, "\t");
    }
    if (count > 3) {
        count = 3;
    }
    ShowPrintedPage(files, count);
}

void ShowVideoCount(int count)
{
    CameraListShowCount(count);
}

static void ShowVideoPage(VideoInfo *videos, int count)
{
    CameraListShowVideos(videos, count);
}

void ShowVideos(char *text, unsigned short length)
{
    int count = 0;
    VideoInfo videos[5] = {0};
    if (length == 0) {
        count = 0;
        goto out;
    }
    char unused __attribute__((unused)) = 0;
    unsigned char used = 0;
    unsigned char index;
    char *part = strtok(text, "\t");
    while (part != NULL) {
        count++;
        if (count > 5) {
            break;
        }
        used = 0;
        index = 0;
        char field[256] = {0};
        while (*part != 0) {
            if (*part == 0) {
                break;
            }
            if (*part == ':') {
                switch (index) {
                case 0:
                    strcpy(videos[count - 1].name, field);
                    break;
                case 1:
                    videos[count - 1].time = atol(field);
                    break;
                case 2:
                    videos[count - 1].printTime = atoi(field);
                    break;
                case 3:
                    videos[count - 1].duration = atoi(field);
                    break;
                case 4:
                    videos[count - 1].location = field[0] - '0';
                    break;
                case 5:
                    videos[count - 1].interval = atoi(field);
                    break;
                case 6:
                    videos[count - 1].frameRate = atoi(field);
                    break;
                case 7:
                    strcpy(videos[count - 1].picture, field);
                    break;
                }
                index++;
                part++;
                used = 0;
                memset(field, 0, sizeof(field));
            } else {
                if (used != 255) {
                    field[used++] = *part;
                }
                part++;
            }
        }
        part = strtok(NULL, "\t");
    }
out:
    for (int i = 0; i < 3; i++) {
    }
    if (count > 5) {
        count = 5;
    }
    ShowVideoPage(videos, count);
}

static void GoCalibrate(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
    AxisMoveSelectTab(4);
    ChangePage(1);
    dueCalibrations = 0;
}

void RebootPrinter(void)
{
    logcImpl(1, "custom/lvgl_horizontal_screen_interface.c:664", "reboot system after 1 second !!!\n\n");
    sleep(1);
    system("/etc/init.d/klipper stop");
    system("/usr/bin/mcu_reset.sh");
    system("sync && reboot -f");
}

static void ForgetCalibration(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void AskCalibration(unsigned char due)
{
    if (!hasBeltTension) {
        due &= ~4;
    }
    if (due == 0) {
        return;
    }
    dueCalibrations = due;
    if (IsSelftestAllShown() || isFirstStart) {
        return;
    }
    if (IsPrintNone()) {
        if (calibrationAskedMs != 0 && lv_tick_get() - calibrationAskedMs < 1000) {
            return;
        }
        signed char count = 0;
        for (int i = 0; i <= 2; i++) {
            if ((due >> i & 1) != 0) {
                count++;
            }
        }
        AxisMoveUncheckAll();
        char text[256] = {0};
        unsigned char language = GetLanguage();
        if (count == 1) {
            if ((due & 7) == 1) {
                snprintf(text, sizeof(text), "%s", textForBetterPrintQualityCutterShaping_1[language]);
                AxisMoveCheckCutter();
                CmdClearMaintenance("calibrate", "cut_calibration");
            } else if ((due & 7) == 2) {
                snprintf(text, sizeof(text), "%s", textForBetterPrintQualityInputShaping[language]);
                AxisMoveCheckInputShaping();
                CmdClearMaintenance("calibrate", "shaper_calibrate");
            } else {
                if ((due & 7) != 4) {
                    return;
                }
                if (!hasBeltTension) {
                    CmdClearMaintenance("calibrate", "belt_tensioning");
                    return;
                }
                snprintf(text, sizeof(text), "%s", textForBetterPrintQualityBeltTensioning[language]);
                AxisMoveCheckCutter();
                AxisMoveCheckInputShaping();
                AxisMoveCheckBeltTension();
                calibrationAskedMs = lv_tick_get();
                CmdClearMaintenance("calibrate", "cut_calibration");
                CmdClearMaintenance("calibrate", "shaper_calibrate");
                CmdClearMaintenance("calibrate", "belt_tensioning");
            }
        } else {
            calibrationAskedMs = lv_tick_get();
            if ((due & 7) == 3) {
                snprintf(text, sizeof(text), "%s", textForBetterPrintQualityCutterShaping_2[language]);
                AxisMoveCheckCutter();
                AxisMoveCheckInputShaping();
                CmdClearMaintenance("calibrate", "cut_calibration");
                CmdClearMaintenance("calibrate", "shaper_calibrate");
            } else {
                if ((due & 4) == 0) {
                    return;
                }
                if (!hasBeltTension) {
                    return;
                }
                snprintf(text, sizeof(text), "%s", textForBetterPrintQualityBeltTensioning[language]);
                AxisMoveCheckCutter();
                AxisMoveCheckInputShaping();
                AxisMoveCheckBeltTension();
                CmdClearMaintenance("calibrate", "cut_calibration");
                CmdClearMaintenance("calibrate", "shaper_calibrate");
                CmdClearMaintenance("calibrate", "belt_tensioning");
            }
        }
        void (*actions[2])(void) = {ForgetCalibration, GoCalibrate};
        ShowSelftestMsgbox(textTips[GetLanguage()], text, textForget_1[GetLanguage()], textGoCalibrate[GetLanguage()],
                           actions);
    }
}

unsigned char IsMaintenanceDue(void)
{
    return maintenanceDue;
}

void ShowMaintenance(const char *json)
{
    if (json == NULL) {
        logcImpl(2, "custom/lvgl_horizontal_screen_interface.c:822", "maintenance data is empty");
        return;
    }
    struct json_object *root = json_tokener_parse(json);
    if (root == NULL) {
        logcImpl(2, "custom/lvgl_horizontal_screen_interface.c:831", "maintenance data is error");
        return;
    }
    struct json_object *calibrate = json_object_object_get(root, "calibrate");
    struct json_object *routineMaintenance = json_object_object_get(root, "routine_maintenance");
    struct json_object *machineWearPartsReplacement = json_object_object_get(root, "machine_wear_parts_replacement");
    struct json_object *cfsWearPartsReplacement = json_object_object_get(root, "cfs_wear_parts_replacement");
    if (calibrate == NULL && routineMaintenance == NULL && cfsWearPartsReplacement == NULL &&
        machineWearPartsReplacement == NULL) {
        json_object_put(root);
        return;
    }
    maintenanceDue = 0;
    bool routineDue = 0;
    bool partsDue = 0;
    bool cfsPartsDue = 0;
    if (calibrate != NULL) {
        char calibrations = 0;
        struct json_object *cutCalibration = json_object_object_get(calibrate, "cut_calibration");
        struct json_object *shaperCalibrate = json_object_object_get(calibrate, "shaper_calibrate");
        struct json_object *beltTensioning = json_object_object_get(calibrate, "belt_tensioning");
        if (cutCalibration != NULL) {
            struct json_object *timeout = json_object_object_get(cutCalibration, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    calibrations |= 1;
                }
            }
        }
        if (shaperCalibrate != NULL) {
            struct json_object *timeout = json_object_object_get(shaperCalibrate, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    calibrations |= 2;
                }
            }
        }
        if (beltTensioning != NULL) {
            struct json_object *timeout = json_object_object_get(beltTensioning, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    if (hasBeltTension) {
                        calibrations |= 4;
                    } else {
                        calibrations &= ~4;
                        CmdClearMaintenance("calibrate", "belt_tensioning");
                    }
                }
            }
        }
        if (calibrations != 0) {
            AskCalibration(calibrations);
        }
    }
    if (routineMaintenance != NULL) {
        struct json_object *motionMechanismLubrication = json_object_object_get(routineMaintenance,
                                                                                "motion_mechanism_lubrication");
        struct json_object *cameraMaintenance = json_object_object_get(routineMaintenance, "camera_maintenance");
        struct json_object *fanInspection = json_object_object_get(routineMaintenance, "fan_inspection");
        if (motionMechanismLubrication != NULL) {
            struct json_object *timeout = json_object_object_get(motionMechanismLubrication, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    routineDue = 1;
                    dueParts |= 1;
                }
                if (IsPrintNone()) {
                    MaintenanceShowLubricationDue(isDue);
                }
            }
        }
        if (cameraMaintenance != NULL) {
            struct json_object *timeout = json_object_object_get(cameraMaintenance, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue && deviceModel != 1017) {
                    maintenanceDue = 1;
                    routineDue = 1;
                    dueParts |= 2;
                }
                if (IsPrintNone() && deviceModel != 1017) {
                    MaintenanceShowCameraDue(isDue);
                }
            }
        }
        if (fanInspection != NULL) {
            struct json_object *timeout = json_object_object_get(fanInspection, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    routineDue = 1;
                    dueParts |= 4;
                }
                if (IsPrintNone()) {
                    MaintenanceShowFanDue(isDue);
                }
            }
        }
    }
    if (machineWearPartsReplacement != NULL) {
        struct json_object *nozzle = json_object_object_get(machineWearPartsReplacement, "nozzle");
        struct json_object *cut = json_object_object_get(machineWearPartsReplacement, "cut");
        struct json_object *machineTeflonTube = json_object_object_get(machineWearPartsReplacement,
                                                                       "machine_teflon_tube");
        struct json_object *wipeMouthStrip = json_object_object_get(machineWearPartsReplacement, "wipe_mouth_strip");
        struct json_object *airFilter = json_object_object_get(machineWearPartsReplacement, "air_filter");
        if (nozzle != NULL) {
            struct json_object *timeout = json_object_object_get(nozzle, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    partsDue = 1;
                    dueParts |= 8;
                }
                if (IsPrintNone()) {
                    PartsShowNozzleDue(isDue);
                }
            }
        }
        if (cut != NULL) {
            struct json_object *timeout = json_object_object_get(cut, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    partsDue = 1;
                    dueParts |= 16;
                }
                if (IsPrintNone()) {
                    PartsShowCutterDue(isDue);
                }
            }
        }
        if (machineTeflonTube != NULL) {
            struct json_object *timeout = json_object_object_get(machineTeflonTube, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    partsDue = 1;
                    dueParts |= 32;
                }
                if (IsPrintNone()) {
                    PartsShowTubeDue(isDue);
                }
            }
        }
        if (wipeMouthStrip != NULL) {
            struct json_object *timeout = json_object_object_get(wipeMouthStrip, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    partsDue = 1;
                    dueParts |= 64;
                }
                if (IsPrintNone()) {
                    PartsShowNozzleWiperDue(isDue);
                }
            }
        }
        if (airFilter != NULL) {
            struct json_object *timeout = json_object_object_get(airFilter, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue && deviceModel != 1017) {
                    maintenanceDue = 1;
                    partsDue = 1;
                    dueParts |= 128;
                }
                if (IsPrintNone() && deviceModel != 1017) {
                    PartsShowAirFilterDue(isDue);
                }
            }
        }
    }
    if (cfsWearPartsReplacement != NULL) {
        struct json_object *cfsTeflonTube = json_object_object_get(cfsWearPartsReplacement, "cfs_teflon_tube");
        struct json_object *cfsDesiccant = json_object_object_get(cfsWearPartsReplacement, "cfs_desiccant");
        if (cfsTeflonTube != NULL) {
            struct json_object *timeout = json_object_object_get(cfsTeflonTube, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    cfsPartsDue = 1;
                    dueParts |= 256;
                }
                if (IsPrintNone()) {
                    CfsPartsShowTubeDue(isDue);
                }
            }
        }
        if (cfsDesiccant != NULL) {
            struct json_object *timeout = json_object_object_get(cfsDesiccant, "timeout");
            if (timeout != NULL) {
                bool isDue = json_object_get_boolean(timeout) != 0;
                if (isDue) {
                    maintenanceDue = 1;
                    cfsPartsDue = 1;
                    dueParts |= 512;
                }
                if (IsPrintNone()) {
                    CfsPartsShowDesiccantDue(isDue);
                }
            }
        }
    }
    json_object_put(root);
    if (IsPrintNone()) {
        CustomerServiceShowRoutineDue(routineDue);
        CustomerServiceShowPartsDue(partsDue);
        CustomerServiceShowCfsPartsDue(cfsPartsDue);
        CustomerServiceShowMaintenanceDue(maintenanceDue);
        if (CountOpenErrors() <= 0) {
            ShowSideBarMaintenance(maintenanceDue);
        }
        dueParts = 0;
    }
}

void ShowVideoLocation(unsigned char location)
{
    CameraSettingsShowLocation(location);
}

void ShowVideoInterval(unsigned char seconds)
{
    CameraSettingsShowInterval(seconds);
}

void ShowVideoSwitch(bool on)
{
    CameraSettingsShowSwitch(on);
}

void ShowVideoFrameRate(unsigned char frames)
{
    CameraSettingsShowFrameRate(frames);
}

void ShowLanguage(unsigned char language)
{
    if (language > 10) {
        return;
    }
    SetLanguage(language);
    if (isFirstStart) {
        if (ui_Screen_SelftestScrews != NULL) {
            SelftestScrewsShowLanguage();
            lv_obj_update_layout(ui_Screen_SelftestScrews);
        }
        if (ui_Screen_SelftestClearArea != NULL) {
            SelftestClearAreaShowLanguage();
            lv_obj_update_layout(ui_Screen_SelftestClearArea);
        }
    }
    SettingsSelectLanguage(language);
    SettingsShowLanguage();
    if (ui_Screen_Settings != NULL) {
        lv_obj_update_layout(ui_Screen_Settings);
    }
    AxisMoveShowLanguage();
    AxisMoveShowFilamentLanguage();
    AxisMoveShowFanLanguage();
    AdjustmentShowLanguage();
    FileManageShowLanguage();
    CustomerServiceShowLanguage();
    TimezoneSettingsShowLanguage();
    SelftestPrivacyPolicyShowLanguage();
    SelftestAllShowLanguage();
    DetectionAIShowLanguage();
    ExpertModeShowLanguage();
    ExcludeObjectShowLanguage();
    ColorBoxShowLanguage();
    MaintenanceShowLanguage();
    PartsShowLanguage();
    CfsPartsShowLanguage();
    PrintHomeShowLanguage();
    AutoDrySettingShowLanguage();
    ManualDrySettingShowLanguage();
}

void ShowAiSwitches(AiState state)
{
    AxisMoveShowAiSwitches(state);
}

void ShowAiPausePrint(bool value)
{
    DetectionAIShowPausePrint(value);
}

void ShowAiDetection(bool value)
{
    DetectionAIShowSwitch(value);
}

void ShowCfsFilamentDetect(bool on)
{
    ColorBoxShowFilamentDetect(on);
}

void ShowCfsCheckOnStart(bool on)
{
    ColorBoxShowCheckOnStart(on);
}

void ShowCfsCapacityUpdate(bool on)
{
    ColorBoxShowCapacityUpdate(on);
}

void ShowCfsAutoRefill(bool on)
{
    ColorBoxShowAutoRefill(on);
}

void ShowCfsHubs(unsigned char box, unsigned char slots)
{
    (void)box;
    ColorBoxShowHubs(slots);
}

void ShowBeltTensionResult(int result)
{
    extern void UndeclaredMachineBeltAutoTensionShowResult() __asm__("MachineBeltAutoTensionShowResult");
    int state __attribute__((unused)) = 0;
    if (result == 0 || result == 1) {
        state = 2;
        UndeclaredMachineBeltAutoTensionShowResult(result);
        if (result == 0) {
            SelftestAllCheckDone(CHECK_BELTS, 0);
        } else {
            SelftestAllCheckDone(CHECK_BELTS, 1);
        }
    } else if (1) {
        if (result == 2) {
            state = 1;
            MachineBeltAutoTensionShowRunning();
        }
    }
}

void ShowKlipperReady(bool ready)
{
    if (ready) {
        CmdGetCfs();
    }
}

void AskMaintenance(void)
{
    CmdGetMaintenance();
}

bool IsCalibrationDue(void)
{
    return dueCalibrations != 0;
}

bool IsPartDue(void)
{
    return dueParts != 0;
}

void ShowNozzleDiameter(float diameter)
{
    CustomerServiceShowNozzleDiameter(diameter);
}

unsigned char IsNozzleHeating(void)
{
    return nozzleHeating != 0;
}

unsigned char IsBedHeating(void)
{
    return bedHeating != 0;
}

unsigned char IsChamberHeating(void)
{
    return chamberHeating != 0;
}

static void WatchNozzleTemp(short current, short target)
{
    if (target == 0) {
        nozzleHeating = 0;
    } else if (current - target >= -2 && current - target <= 2) {
        nozzleSteady++;
        if (nozzleSteady > 19) {
            nozzleSteady = 0;
            nozzleHeating = 0;
        }
    } else if (1) {
        nozzleSteady = 0;
        nozzleHeating = 1;
    }
}

static void WatchBedTemp(short current, short target)
{
    if (target == 0) {
        bedHeating = 0;
    } else if (current - target >= -2 && current - target <= 2) {
        bedSteady++;
        if (bedSteady > 19) {
            bedSteady = 0;
            bedHeating = 0;
        }
    } else if (1) {
        bedSteady = 0;
        bedHeating = 1;
    }
}

static void WatchChamberTemp(short current, short target)
{
    if (target == 0) {
        chamberHeating = 0;
    } else if (current - target >= -2 && current - target <= 2) {
        chamberSteady++;
        if (chamberSteady > 19) {
            chamberSteady = 0;
            chamberHeating = 0;
        }
    } else if (1) {
        chamberSteady = 0;
        chamberHeating = 1;
    }
}

void ShowPrepareSteps(void)
{
    DeviceState state = GetDeviceState();
    PrintHomeShowPrepareSteps(state.prepareStep, state.prepareStepCount);
}

void ShowPrepareStep(short index)
{
    PrintHomeShowPrepareStep(index);
}

static void WatchDownload(lv_timer_t *timer)
{
    (void)timer;
    if (downloadPercent <= 99 && downloadWatched != 0) {
        logcImpl(1, "custom/lvgl_horizontal_screen_interface.c:1460", "-----cur loading %d, last loading %d",
                 downloadPercent, lastDownloadPercent);
        if (downloadPercent != lastDownloadPercent) {
            lastDownloadPercent = downloadPercent;
            lv_timer_t *next = lv_timer_create(WatchDownload, 10000, NULL);
            lv_timer_set_repeat_count(next, 1);
        } else {
            downloadPercent = 0;
            lastDownloadPercent = 0;
            downloadWatched = 0;
            CancelMsgbox();
        }
    }
}

void ShowDownload(int state, int percent)
{
    char text[100] = {0};
    switch (state) {
    case 0:
        ShowMsgbox(textDownloadSuccessfully[GetLanguage()], NULL, 1000, lv_scr_act());
        lastDownloadPercent = 0;
        downloadPercent = 0;
        downloadWatched = 0;
        break;
    case 1:
        if (downloadWatched == 0) {
            lv_timer_t *timer = lv_timer_create(WatchDownload, 10000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            lastDownloadPercent = 0;
            downloadWatched = 1;
        }
        downloadPercent = percent;
        if (percent <= 99 && percent > 0) {
            snprintf(text, sizeof(text), "%s : %d%%", textDownloading[GetLanguage()], percent);
            ShowMsgbox(text, NULL, 0, lv_scr_act());
        } else if (percent > 99) {
            snprintf(text, sizeof(text), "%s : %d%%", textDownloading[GetLanguage()], percent);
            ShowMsgbox(text, NULL, 1000, lv_scr_act());
        }
        break;
    case 2:
        ShowMsgbox(textDownloadFailed[GetLanguage()], NULL, 1000, lv_scr_act());
        lastDownloadPercent = 0;
        downloadPercent = 0;
        downloadWatched = 0;
        break;
    case 3:
        ShowMsgbox(textCancel_1[GetLanguage()], NULL, 1000, lv_scr_act());
        lastDownloadPercent = 0;
        downloadPercent = 0;
        downloadWatched = 0;
        break;
    default:
        break;
    }
}

void ShowSmartLight(bool on)
{
    SmartLightShowSwitch(on);
}

void ShowDarkUpgrade(bool on)
{
    SettingsShowDarkUpgrade(on);
}

void ShowFileChange(bool local, bool folder)
{
    FileManageFilesChanged(local, folder);
}

void ShowMesError(const char *text)
{
    if (text == NULL || *text == 0) {
        return;
    }
    ShowMsgbox(text, NULL, 3000, lv_scr_act());
}

unsigned long long NowMs(void)
{
    struct timespec now;
    clock_gettime(CLOCK_REALTIME, &now);
    unsigned long long ms = now.tv_sec * 1000ULL + now.tv_nsec / 1000000ULL;
    return ms;
}
