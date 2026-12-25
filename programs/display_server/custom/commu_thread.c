/* Between the message queue and the pages.
 * display-server 1.1.8.0's commu_thread.c (0x34578-0x43b60), 1:1 reference. GPLv3. */
#include "commu_thread.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_horizontal_screen_interface.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_AboutDevice.h"
#include "ui_screen_AxisMove.h"
#include "ui_Screen_BedMeshAdjust.h"
#include "ui_Screen_Changelanguage.h"
#include "ui_Screen_CustomerService.h"
#include "ui_Screen_Devicebinding.h"
#include "ui_Screen_ExcludeObject.h"
#include "ui_screen_ExpertBedPid.h"
#include "ui_screen_ExpertHotPid.h"
#include "ui_screen_ExpertTraffic.h"
#include "ui_screen_ExpertZoffset.h"
#include "ui_Screen_Exportlog.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_screen_FileManage.h"
#include "ui_Screen_HotBedManualAdjust.h"
#include "ui_Screen_LaserTest.h"
#include "ui_Screen_MachineAxisTwistPres.h"
#include "ui_Screen_MachineBeltMdl.h"
#include "ui_Screen_MachineCleanNozzle.h"
#include "ui_Screen_MachineCutDubug.h"
#include "ui_Screen_MachineServerSwitch.h"
#include "ui_screen_ModuleTest.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_NetworkInfo.h"
#include "ui_screen_Preview.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_RootAccountInfo.h"
#include "ui_Screen_SelftestAll.h"
#include "ui_Screen_SelftestCompleted.h"
#include "ui_Screen_SelftestDevicebinding.h"
#include "ui_Screen_SelftestNetwork.h"
#include "ui_Screen_SelftestVersionCheck.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_TimezoneSettings.h"
#include "ui_Screen_Updateversion.h"
#include "ui_screen_VedioInfo.h"
#include "ui_Screen_VersionCheck.h"
#include "ui_Screen_Widgets.h"

char printSpeedText[4] = "100";
static char printFlowText[4] = "100";
static int shownPrintState = 1;
bool wifiErrorShown = 0;

char nozzleTempText[4];
char nozzleTargetText[4];
char bedTempText[4];
char bedTargetText[4];
char chamberTempText[4];
char chamberTargetText[4];
char chamberOtherText[4];

char positionXText[8];
void *commuThreadUnused4;
char positionYText[8];
char positionZText[8];
char originXText[8] = {0};
char originYText[8] = {0};
char originZText[8] = {0};
char zOffsetText[8] = {0};

char preheatNozzlePlaText[4];
char preheatBedPlaText[4];
char preheatNozzleAbsText[4];
char preheatBedAbsText[4];
char preheatNozzle3Text[4];
char commuThreadUnused1[48];
char preheatBed3Text[4];

bool isModelFanOn;
bool isLightOn;
bool isAutoPowerOffOn;
char soundSizeText[3] = {0};
bool isPowerLossOn;
bool isSelfTestOn;
bool isSoundOn;
char soundEffect = 0;
bool isFullScreen = 0;
char screensaverText[4] = {0};
char brightnessText[3] = {0};
unsigned char themeMode;
char filamentSensorState = 0;

char wifiState;
char wifiName[33];
char wifiIp[16];
char wifiLevelText[16];
char wiredState;
char wiredIp[16];
char wiredGateway[17];
char wiredSubnetMask[17];
char wiredDns[17];

char levelPoints;
int levelPercent;

char stepsXText[7];
char stepsYText[7];
char stepsZText[7];
char stepsEText[7];
char accelXText[6];
void *commuThreadUnused5[2];
char accelYText[6];
char accelZText[6];
char accelEText[6];
char jerkXText[6];
char jerkYText[6];
char jerkZText[6];
char jerkEText[6];
char maxSpeedXText[5];
char maxSpeedYText[5];
char maxSpeedZText[5];
void *commuThreadUnused12;
char maxSpeedEText[5];
char commuThreadUnused8[24];

char nozzlePidTempText[4];
char nozzlePidTimesText[3];
char bedPidTempText[4];
char bedPidTimesText[3];
int pidPercent;
char nozzlePText[9];
char commuThreadUnused2[36];
char nozzleIText[9];
char nozzleDText[9];
char bedPText[9];
char bedIText[9];
char bedDText[9];

char printSecondsText[17];
void *commuThreadUnused7;
char remainingSecondsText[17];
char progressText[5];
char repeatTimesText[3];
char bedLengthText[4];
char bedWidthText[4];
unsigned int currentLanguage;

char machineTypeText[21];
char hardwareVersionText[21];
char printerFirmwareText[21];
char firmwareVersion[21];
char printTimeText[21];
char macText[21];
char websiteText[21];

char errorCodeText[12];
char k1ErrorCodeText[12];
char beltTensionXText[6];
char beltTensionYText[6];
char commuThreadUnused13[24];

bool videoSwitch;
bool videoLocation;
char videoIntervalText[4];
char videoFrameRateText[4];

unsigned int fileCount;
int startPixel;
bool filesShown;
int endPixel;
unsigned int filePages;
int filePage;
int fileIndex;
unsigned int printedFileCount;
unsigned int printedFilePages;
void *commuThreadUnused3;
int printedFilePage;
int printedFileIndex;
unsigned int videoCount;
bool commuThreadUnused9;
bool commuThreadUnused10;
bool commuThreadUnused11;
unsigned int videoPages;
int videoPage;
void *commuThreadUnused6;
int videoIndex;

void RefreshPrinterItem(unsigned char value)
{
    SetPrinterRefresh(value);
}

void PlayTouchTone(unsigned char tone)
{
    SetPrinterBuzzer(tone);
}

void GetPrinterItem(GetItem item, size_t length, const char *data)
{
    GetPrinter(item, length, data);
}

static void OnWifiErrorClosed(void)
{
    wifiErrorShown = 0;
}

void ShowPrinterState(int item, unsigned int length, char *text)
{
    if (!pagesReady) {
        return;
    }
    /* stock calls these without their prototypes */
    extern int UndeclaredExpertHotPidShowTemp() __asm__("ExpertHotPidShowTemp");
    extern int UndeclaredModuleTestShowFilamentStep() __asm__("ModuleTestShowFilamentStep");
    extern int UndeclaredSelftestVersionCheckShowProgress() __asm__("SelftestVersionCheckShowProgress");
    extern int UndeclaredMachineCutDubugShowCutter() __asm__("MachineCutDubugShowCutter");
    extern int UndeclaredModuleTestShowCutter() __asm__("ModuleTestShowCutter");
    extern int UndeclaredMachineAxisTwistPresShowState() __asm__("MachineAxisTwistPresShowState");
    extern int UndeclaredModuleTestShowAxisTwist() __asm__("ModuleTestShowAxisTwist");
    unsigned char i;
    char start; /* where the current part begins; with the network state the last character read */
    switch (item) {
    case UI_GET_DEV_GCODE_FILE_PATH:
        if (*text == '1') {
            text++;
            if (*text == '0') {
                char countText[4];
                for (i = 0; length > i; i++) {
                    if (i > 2) {
                        break;
                    }
                    countText[i] = text[i + 2];
                }
                countText[i] = 0;
                fileCount = atoi(countText);
                logcImpl(1, "custom/commu_thread.c:114", "file count : %d", fileCount);
                if (fileCount != 0) {
                    filePages = fileCount / 6;
                    if (fileCount - fileCount / 6 * 6 != 0) {
                        filePages++;
                    }
                    filePage = 0;
                    fileIndex = 0;
                    switch (deviceModel) {
                    case 1002:
                        break;
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        ShowFileCount(fileCount);
                        break;
                    }
                } else {
                    filePages = fileCount / 6;
                    switch (deviceModel) {
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        ShowFileCount(0);
                        break;
                    }
                }
            } else if (*text == '1') {
                if (text[1] == '\t') {
                    text += 2;
                    switch (deviceModel) {
                    case 1002:
                        break;
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        ShowFiles(text, length - 2);
                        break;
                    }
                }
            } else if (*text == '2') {
                text += 2;
                switch (deviceModel) {
                case 1002:
                    break;
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    ShowFileDetails(text, length - 3);
                    break;
                }
            } else if (*text == '3') {
                char fileName[256] = {0};
                char stateText[20] = {0};
                sscanf(&text[1], "\t%s\t%s", stateText, fileName);
                logcImpl(1, "custom/commu_thread.c:204", "powerloss filename:%s,state:%d", fileName, atoi(stateText));
                switch (deviceModel) {
                case 1002:
                    break;
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    ShowPowerLoss(atoi(stateText));
                    break;
                }
            } else if (*text == '5') {
                text++;
                char *part = strtok(text, "\t");
                int field = 0;
                memset(&currentPrint, 0, 800);
                while (part != NULL) {
                    switch (field) {
                    case 0:
                        strcpy(currentPrint.name, part);
                        break;
                    case 1:
                        currentPrint.startPixel = atoi(part);
                        break;
                    case 2:
                        currentPrint.endPixel = atoi(part);
                        break;
                    case 3:
                        currentPrint.modelHeight = atof(part);
                        break;
                    case 4:
                        currentPrint.layerHeight = atof(part);
                        break;
                    case 5:
                        strcpy(currentPrint.picture, part);
                        break;
                    case 6:
                        strcpy(currentPrint.software, part);
                        break;
                    }
                    field++;
                    part = strtok(NULL, "\t");
                }
                switch (deviceModel) {
                case 1002:
                    break;
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    PrintHomeSetFile(currentPrint.name);
                    PrintHomeSetPicture(currentPrint.picture, currentPrint.startPixel, currentPrint.endPixel,
                                        (float)currentPrint.modelHeight, (float)currentPrint.layerHeight);
                    break;
                }
            } else if (*text == '6') {
                char *part = strtok(text, "\t");
                part = strtok(NULL, "\t");
                logcImpl(1, "custom/commu_thread.c:286", "PreparePrint content:%s", part);
                int stage = atoi(part);
                if (stage <= 99 && stage > 0) {
                    systemState.preparing = 1;
                } else {
                    systemState.preparing = 0;
                }
                switch (deviceModel) {
                case 1002:
                    break;
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    PrintHomeShowPrepare(stage);
                    break;
                }
            } else if (*text == 'a') {
                char *part = strtok(text, "\t");
                part = strtok(NULL, "\t");
                bool localDisk = atoi(part) != 0;
                part = strtok(NULL, "\t");
                bool subDir = atoi(part) != 0;
                part = strtok(NULL, "\t");
                logcImpl(1, "custom/commu_thread.c:320", "local disk : %d, sub dir : %d, change gcodeChangeFlag: %s",
                         localDisk, subDir, part);
                char changed = atoi(part);
                switch (deviceModel) {
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    if (changed != 0) {
                        ShowFileChange(localDisk, subDir);
                    }
                    break;
                case 1002:
                case 1003:
                case 1004:
                    break;
                }
            } else if (*text == '8') {
                char *part = strtok(text, "\t");
                part = strtok(NULL, "\t");
                logcImpl(1, "custom/commu_thread.c:345", "printStepsCount: %s", part);
                short stepCount = atoi(part);
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                    break;
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    if (stepCount >= 0) {
                        ShowPrepareSteps();
                    }
                    break;
                }
            } else if (*text == '9') {
                char *part = strtok(text, "\t");
                part = strtok(NULL, "\t");
                logcImpl(1, "custom/commu_thread.c:373", "printStepindex: %s", part);
                short step = atoi(part);
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                    break;
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    ShowPrepareStep(step);
                    break;
                }
            }
        } else if (*text == '2') {
            text++;
            if (*text == '0') {
                text += 2;
                printedFileCount = atoi(text);
                if (printedFileCount != 0) {
                    printedFilePages = printedFileCount / 3;
                    if (printedFileCount - printedFileCount / 3 * 3 != 0) {
                        printedFilePages++;
                    }
                    printedFilePage = 0;
                    printedFileIndex = 0;
                    switch (deviceModel) {
                    case 1002:
                        break;
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        ShowPrintedFileCount(printedFileCount);
                        break;
                    }
                } else {
                    printedFilePages = printedFileCount / 3;
                    switch (deviceModel) {
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        ShowPrintedFileCount(0);
                        break;
                    }
                }
            } else if (*text == '1') {
                text += 2;
                switch (deviceModel) {
                case 1002:
                    break;
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    ShowPrintedFiles(text, length);
                    break;
                }
            } else {
                bool found;
                if (*text == '2') {
                    char copy[2048] = {0};
                    if (text != NULL) {
                        memcpy(copy, text, length);
                    }
                    char *part = strtok(copy, "\t");
                    if (part == NULL) {
                        logcImpl(2, "custom/commu_thread.c:473", "Analytical data Error");
                        return;
                    }
                    part = strtok(NULL, "\t");
                    int field = 0;
                    FileDetails details = {0};
                    while (part != NULL) {
                        switch (field) {
                        case 0:
                            strcpy(details.name, part);
                            break;
                        case 1:
                            strcpy(details.bedTemp, part);
                            break;
                        case 2:
                            strcpy(details.nozzleTemp, part);
                            break;
                        case 3:
                            strcpy(details.printTime, part);
                            break;
                        case 4:
                            strcpy(details.weight, part);
                            break;
                        case 5:
                            strcpy(details.picture, part);
                            break;
                        case 6:
                            strcpy(details.id, part);
                            break;
                        case 7:
                            strcpy(details.materials, part);
                            break;
                        case 8:
                            details.problem = atoi(part);
                            break;
                        default:
                            logcImpl(2, "custom/commu_thread.c:512", "data error, i:%d", field);
                            break;
                        }
                        field++;
                        part = strtok(NULL, "\t");
                    }
                    logcImpl(1, "custom/commu_thread.c:522", "result %s,%s,%s,%s,%s,%s,%s,%s, %d.", details.name,
                             details.bedTemp, details.nozzleTemp, details.printTime, details.weight, details.picture,
                             details.id, details.materials, details.problem);
                    found = 0;
                    found = 1;
                    switch (deviceModel) {
                    case 1002:
                        break;
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        PreviewShowDetails(found, details);
                        break;
                    }
                }
            }
        } else if (*text == '3') {
            text++;
            if (*text == '0') {
                text += 2;
                videoCount = atoi(text);
                if (videoCount != 0) {
                    videoPages = videoCount / 5;
                    if (videoCount - videoCount / 5 * 5 != 0) {
                        videoPages++;
                    }
                    videoPage = 0;
                    videoIndex = 0;
                    switch (deviceModel) {
                    case 1002:
                        break;
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        ShowVideoCount(videoCount);
                        break;
                    }
                } else {
                    videoPages = videoCount / 5;
                    switch (deviceModel) {
                    case 1003:
                    case 1004:
                    case 1013:
                    case 1014:
                    case 1015:
                    case 1016:
                    case 1017:
                    case 1018:
                        ShowVideoCount(videoCount);
                        break;
                    }
                }
            } else if (*text == '1') {
                text += 2;
                switch (deviceModel) {
                case 1002:
                    break;
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    ShowVideos(text, length);
                    break;
                }
            }
        }
        break;
    case UI_GET_DEV_AXIS_RECOUP_DATA: {
        for (i = 0; length > i; i++) {
            if (i > 6) {
                break;
            }
            zOffsetText[i] = text[i];
            if (text[i] == 0) {
                break;
            }
        }
        zOffsetText[i] = 0;
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            ShowZOffset((float)atof(zOffsetText));
            ExpertZoffsetShowOffset(atof(zOffsetText));
            break;
        }
        break;
    }
    case UI_GET_CUR_HOTEND_BED_TEMP:
        sscanf(text, "%s\t%s\t%s\t%s\t%s\t%s\t%s", nozzleTempText, bedTempText, nozzleTargetText, bedTargetText,
               chamberTempText, chamberTargetText, chamberOtherText);
        systemState.nozzleTemp = atoi(nozzleTempText);
        systemState.nozzleTarget = atoi(nozzleTargetText);
        systemState.bedTemp = atoi(bedTempText);
        systemState.bedTarget = atoi(bedTargetText);
        if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
            systemState.chamberTemp = atoi(chamberOtherText);
        } else {
            systemState.chamberTemp = atoi(chamberTempText);
        }
        systemState.chamberTarget = atoi(chamberTargetText);
        systemState.chamberTempOther = atoi(chamberOtherText);
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            ShowNozzleTemp(systemState.nozzleTemp, systemState.nozzleTarget);
            ShowBedTemp(systemState.bedTemp, systemState.bedTarget);
            ShowChamberTemp(systemState.chamberTemp, systemState.chamberTarget);
            ShowChamberCurrentTemp(systemState.chamberTemp);
            AxisMoveShowFilamentTemp(nozzleTempText, nozzleTargetText);
            SelftestAllShowTemp(systemState.nozzleTemp, systemState.bedTemp, systemState.bedTarget);
            UndeclaredExpertHotPidShowTemp(systemState.nozzleTemp, systemState.nozzleTarget);
            if (IsFactoryTest()) {
                FactoryTestShowBedTemp(atoi(bedTempText));
                FactoryTestShowChamberTemp(systemState.chamberTemp);
            }
            if (IsMachineTest()) {
                LaserTestShowTemp(atoi(nozzleTempText), atoi(bedTempText));
            }
            break;
        }
        break;
    case UI_GET_CUR_NOZZLE_XYZ_LOCAL: {
        start = 0;
        for (i = 0; length > i; i++) {
            if (i > 6) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            positionXText[i] = text[i];
        }
        positionXText[i] = 0;
        i++;
        start = i;
        while (length > i) {
            if (i - start > 6) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            positionYText[i - start] = text[i];
            i++;
        }
        positionYText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (i - start > 6) {
                break;
            }
            if (text[i] == 0) {
                break;
            }
            positionZText[i - start] = text[i];
            i++;
        }
        positionZText[i - start] = 0;
        switch (deviceModel) {
        case 1002:
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            break;
        }
        break;
    }
    case UI_GET_PLA_ABS_WARM_UP_TEMP:
        if (*text == '0') {
            start = 0;
            for (i = 0; length > i; i++) {
                if (i > 2) {
                    break;
                }
                if (text[i + 1] == '\t') {
                    break;
                }
                preheatNozzlePlaText[i] = text[i + 1];
            }
            preheatNozzlePlaText[i] = 0;
            i++;
            start = i;
            while (length > i) {
                if (i - start > 2) {
                    break;
                }
                if (text[i + 1] == 0) {
                    break;
                }
                preheatBedPlaText[i - start] = text[i + 1];
                i++;
            }
            preheatBedPlaText[i - start] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '1') {
            start = 0;
            for (i = 0; length > i; i++) {
                if (i > 2) {
                    break;
                }
                if (text[i + 1] == '\t') {
                    break;
                }
                preheatNozzleAbsText[i] = text[i + 1];
            }
            preheatNozzleAbsText[i] = 0;
            i++;
            start = i;
            while (length > i) {
                if (i - start > 2) {
                    break;
                }
                if (text[i + 1] == 0) {
                    break;
                }
                preheatBedAbsText[i - start] = text[i + 1];
                i++;
            }
            preheatBedAbsText[i - start] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '2') {
            start = 0;
            for (i = 0; length > i; i++) {
                if (i > 2) {
                    break;
                }
                if (text[i + 1] == '\t') {
                    break;
                }
                preheatNozzle3Text[i] = text[i + 1];
            }
            preheatNozzle3Text[i] = 0;
            i++;
            start = i;
            while (length > i) {
                if (i - start > 2) {
                    break;
                }
                if (text[i + 1] == 0) {
                    break;
                }
                preheatBed3Text[i - start] = text[i + 1];
                i++;
            }
            preheatBed3Text[i - start] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        }
        break;
    case UI_GET_DEVICE_CONFIG_STATE:
        if (*text == '0') {
            char *found = strchr(text, '\t');
            char *secondTab = NULL;
            char model = 0;
            char caseFan = 0;
            char auxiliary = 0;
            if (found != NULL && length > (unsigned int)(found - text)) {
                *found = 0;
                model = atoi(&text[1]);
                secondTab = strchr(&found[1], '\t');
            }
            if (secondTab != NULL && length > (unsigned int)(found - text)) {
                *secondTab = 0;
                caseFan = atoi(&found[1]);
                auxiliary = atoi(&secondTab[1]);
            }
            if (model != 0) {
                isModelFanOn = 1;
            } else {
                isModelFanOn = 0;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowFans(model, auxiliary, caseFan);
                break;
            }
        } else if (*text == '1') {
            if (text[1] == '1') {
                isLightOn = 1;
            } else {
                isLightOn = 0;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowLight(isLightOn);
                break;
            }
        } else if (*text == '4') {
            if (text[1] == '1') {
                isAutoPowerOffOn = 1;
            } else {
                isAutoPowerOffOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '7') {
            char sensor = IsFilamentMissing() ? '4' : '1';
            if (sensor == filamentSensorState) {
                return;
            }
            filamentSensorState = sensor;
            logcImpl(1, "custom/commu_thread.c:1011", "refresh material_seneor %c", filamentSensorState);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (filamentSensorState == '4') {
                    ShowFilamentSensor(1);
                } else if (filamentSensorState == '1' || filamentSensorState == '3') {
                    ShowFilamentSensor(0);
                }
                if (IsFactoryTest()) {
                    FactoryTestShowFilament(filamentSensorState);
                }
                break;
            }
        } else if (*text == '8') {
            if (text[1] == '1') {
                isPowerLossOn = 1;
            } else {
                isPowerLossOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '9') {
            if (text[1] == '1') {
                isSelfTestOn = 1;
            } else {
                isSelfTestOn = 0;
            }
        } else if (*text == 'a') {
            if (text[1] == '1') {
                isSoundOn = 1;
            } else {
                isSoundOn = 0;
            }
            switch (deviceModel) {
            case 1014:
            case 1015:
            case 1017:
                SettingsShowSound(atoi(&text[1]));
                break;
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1016:
            case 1018:
                break;
            }
        } else if (*text == 'b') {
            text++;
            for (i = 0; length > i; i++) {
                if (i > 3) {
                    break;
                }
                if (text[i] == 0) {
                    break;
                }
                screensaverText[i] = text[i];
            }
            screensaverText[i] = 0;
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                SettingsShowScreensaver(atoi(screensaverText));
                break;
            }
        } else if (*text == 'c') {
            themeMode = text[1];
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'd') {
            if (text[1] == '0') {
                systemState.motorLoss = 0;
            } else if (text[1] == '1') {
                systemState.motorLoss = 1;
            }
            logcImpl(1, "custom/commu_thread.c:1155", "refresh motor_loss_state: %d", systemState.motorLoss);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'e') {
            text++;
            for (i = 0; length > i; i++) {
                if (i > 3) {
                    break;
                }
                if (text[i] == 0) {
                    break;
                }
                brightnessText[i] = text[i];
            }
            brightnessText[i] = 0;
            systemState.lightValue = atoi(text);
            logcImpl(1, "custom/commu_thread.c:1187", "light value:%d", systemState.lightValue);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                SettingsShowBrightness(systemState.lightValue);
                break;
            }
        } else if (*text == 'h') {
            text++;
            for (i = 0; length > i; i++) {
                if (i > 3) {
                    break;
                }
                if (text[i] == 0) {
                    break;
                }
                soundSizeText[i] = text[i];
            }
            soundSizeText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'i') {
            soundEffect = text[1];
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'j') {
            isFullScreen = text[1] != 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'l') {
            text++;
            systemState.filamentSensor = atoi(text);
            logcImpl(1, "custom/commu_thread.c:1274", "FilamentSensor state:%d", systemState.filamentSensor);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                AxisMoveShowPrintSpeed();
                break;
            }
        } else if (*text == 'm') {
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                TimezoneSettingsShow(&text[1]);
                break;
            }
        } else if (*text == 'n') {
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                AboutDeviceShowServer(atoi(&text[1]));
                break;
            }
        } else if (*text == 'o') {
            if (text[1] == '1') {
                checkUpdateFlag = 1;
            } else {
                checkUpdateFlag = 0;
            }
            logcImpl(1, "custom/commu_thread.c:1335", "refresh the CheckUpdataFlag state:%d", checkUpdateFlag);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                SettingsShowUpgradeRemind(atoi(&text[1]));
                break;
            }
        } else if (*text == 'p') {
            uiStart.serverOption = atoi(&text[1]);
            logcImpl(1, "custom/commu_thread.c:1355", "the ServerOption value:%d", uiStart.serverOption);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                DevicebindingShowServerOption(uiStart.serverOption);
                SelftestDevicebindingShowServerOption(uiStart.serverOption);
                SettingsShowServerOption(uiStart.serverOption);
                break;
            }
        } else if (*text == 'q') {
            uiStart.agreePrivacy = atoi(&text[1]);
            logcImpl(1, "custom/commu_thread.c:1377", "the AgreePrivacyPolicy value:%d", uiStart.agreePrivacy);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 's') {
            systemState.agreeSharePicture = atoi(&text[1]) != 0;
            logcImpl(1, "custom/commu_thread.c:1396", "the IsAgreeSharePicture value:%d",
                     systemState.agreeSharePicture);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 't') {
            bool on = atoi(&text[1]) != 0;
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowSmartLight(on);
                break;
            case 1002:
            case 1003:
            case 1004:
                break;
            }
        } else if (*text == 'u') {
            bool on = atoi(&text[1]) != 0;
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowDarkUpgrade(on);
                break;
            case 1002:
            case 1003:
            case 1004:
                break;
            }
        } else if (*text == 'C') {
            AboutDeviceShowFactoryTestType(atoi(&text[1]));
        } else if (*text == 'D') {
            text++;
            logcImpl(1, "custom/commu_thread.c:1460", "mes error: %s", text);
            switch (deviceModel) {
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowMesError(text);
                break;
            default:
                break;
            }
        }
        break;
    case UI_GET_CURRENT_WIFI_INFO:
        if (*text == '1') {
            start = *text++;
            if (length > 5) {
                char previousState __attribute__((unused)) = 0;
                previousState = wifiState;
                wifiState = *text++;
                char oldName[33] = {0};
                strncpy(oldName, wifiName, 32);
                if (*text == '\t') {
                    start = *text++;
                }
                for (i = 0; i <= 31; i++) {
                    if (*text == '\t') {
                        start = *text++;
                        break;
                    }
                    if (i <= 31) {
                        wifiName[i] = *text;
                    }
                    start = *text++;
                }
                wifiName[i] = 0;
                for (i = 0; i <= 15; i++) {
                    if (*text == '\t') {
                        start = *text++;
                        break;
                    }
                    if (i <= 15) {
                        wifiIp[i] = *text;
                    }
                    start = *text++;
                }
                wifiIp[i] = 0;
                for (i = 0; i <= 15; i++) {
                    if (*text == '\t') {
                        start = *text++;
                        break;
                    }
                    if (i <= 15) {
                        wifiLevelText[i] = *text;
                    }
                    start = *text++;
                }
                wifiLevelText[i] = 0;
                wiredState = *text++;
                if (*text == '\t') {
                    start = *text++;
                }
                for (i = 0; i <= 15; i++) {
                    if (*text == '\t') {
                        start = *text++;
                        break;
                    }
                    if (i <= 15) {
                        wiredIp[i] = *text;
                    }
                    start = *text++;
                }
                wiredIp[i] = 0;
                for (i = 0; i <= 15; i++) {
                    if (*text == '\t') {
                        start = *text++;
                        break;
                    }
                    if (i <= 15) {
                        wiredGateway[i] = *text;
                    }
                    start = *text++;
                }
                wiredGateway[i] = 0;
                for (i = 0; i <= 15; i++) {
                    if (*text == '\t') {
                        start = *text++;
                        break;
                    }
                    if (i <= 15) {
                        wiredSubnetMask[i] = *text;
                    }
                    start = *text++;
                }
                wiredSubnetMask[i] = 0;
                for (i = 0; i <= 15; i++) {
                    if (*text == 0) {
                        break;
                    }
                    if (i <= 15) {
                        wiredDns[i] = *text;
                    }
                    start = *text++;
                }
                wiredDns[i] = 0;
                if (wifiState == '1') {
                    logcImpl(1, "custom/commu_thread.c:1605", "wifi state:%c, name: %s, ip: %s, level: %s", wifiState,
                             wifiName, wifiIp, wifiLevelText);
                } else {
                    logcImpl(1, "custom/commu_thread.c:1607", "wifi disconnected");
                }
                if (wiredState == '1') {
                    logcImpl(1, "custom/commu_thread.c:1613",
                             "wire_net state:%c, ip: %s, gateway: %s, subnet_mask:%s, dns: %s", wiredState, wiredIp,
                             wiredGateway, wiredSubnetMask, wiredDns);
                } else {
                    logcImpl(1, "custom/commu_thread.c:1615", "wire_net disconnected");
                }
                switch (deviceModel) {
                case 1002:
                    break;
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018: {
                    bool wifi = 0;
                    bool wired = 0;
                    if (wifiState == '1') {
                        wifi = 1;
                        ShowWifiLevel(atoi(wifiLevelText));
                    } else {
                        ShowWifiLevel(-100);
                    }
                    if (wiredState == '1') {
                        wired = 1;
                        SettingsShowWired(1);
                        SelftestNetworkShowWired(1);
                    } else {
                        SettingsShowWired(0);
                        SelftestNetworkShowWired(0);
                    }
                    if (strcmp(oldName, wifiName) != 0) {
                        ShowWifiChanged(1);
                    }
                    ShowNetwork(wifi, wired);
                    NetworkInfoShow();
                    SettingsShowIp(wifiIp, 0);
                    if (wiredIp[0] != 0) {
                        RootAccountInfoShowAddress(wiredIp);
                    } else {
                        RootAccountInfoShowAddress(wifiIp);
                    }
                    break;
                }
                }
            }
        } else if (*text++ == '2') {
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsFactoryTest()) {
                    FactoryTestShowNetworks(text, length - 1);
                } else {
                    SelftestNetworkShowNetworks(text, length - 1);
                    SettingsShowNetworks(text, length - 1);
                    ShowWaiting(0);
                }
                break;
            }
        }
        break;
    case UI_SET_IN_AND_OUT_MATERIAL: {
        int action = 0;
        int step = 0;
        if (*text == '1') {
            action = 1;
            step = atoi(&text[1]);
        } else if (*text == '2') {
            action = 2;
            step = atoi(&text[1]);
        }
        switch (deviceModel) {
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            ColorBoxShowStep(action, step);
            UndeclaredModuleTestShowFilamentStep(action, step);
            break;
        case 1002:
            break;
        case 1003:
        case 1004:
            AxisMoveShowFilamentStep(action, step);
            UndeclaredModuleTestShowFilamentStep(action, step);
            break;
        }
        break;
    }
    case UI_GET_AUTO_LEVELING_DATA:
        if (*text == '4') {
            levelPoints = text[1];
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '5') {
        } else if (*text == '6') {
        } else if (*text == '7') {
            AboutDeviceShowLevelData(length, text, levelPoints);
        } else if (*text == '8') {
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
                break;
            }
        }
        break;
    case UI_GET_AUTO_PID_PARA:
        if (*text == '0') {
            start = 0;
            for (i = 0; length > i; i++) {
                if (i > 2) {
                    break;
                }
                if (text[i + 1] == '\t') {
                    break;
                }
                nozzlePidTempText[i] = text[i + 1];
            }
            nozzlePidTempText[i] = 0;
            i++;
            start = i;
            while (length > i) {
                if (i - start > 1) {
                    break;
                }
                if (text[i + 1] == 0) {
                    break;
                }
                nozzlePidTimesText[i - start] = text[i + 1];
                i++;
            }
            nozzlePidTimesText[i - start] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '1') {
            start = 0;
            for (i = 0; length > i; i++) {
                if (i > 2) {
                    break;
                }
                if (text[i + 1] == '\t') {
                    break;
                }
                bedPidTempText[i] = text[i + 1];
            }
            bedPidTempText[i] = 0;
            i++;
            start = i;
            while (length > i) {
                if (i - start > 1) {
                    break;
                }
                if (text[i + 1] == 0) {
                    break;
                }
                bedPidTimesText[i - start] = text[i + 1];
                i++;
            }
            bedPidTimesText[i - start] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        }
        break;
    case UI_GET_TEMP_PID_PARA: {
        start = 0;
        for (i = 0; length > i; i++) {
            if (i > 7) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            nozzlePText[i] = text[i];
        }
        nozzlePText[i] = 0;
        i++;
        start = i;
        while (length > i) {
            if (i - start > 7) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            nozzleIText[i - start] = text[i];
            i++;
        }
        nozzleIText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (i - start > 7) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            nozzleDText[i - start] = text[i];
            i++;
        }
        nozzleDText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (i - start > 7) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            bedPText[i - start] = text[i];
            i++;
        }
        bedPText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (i - start > 7) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            bedIText[i - start] = text[i];
            i++;
        }
        bedIText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (i - start > 7) {
                break;
            }
            if (text[i] == 0) {
                break;
            }
            bedDText[i - start] = text[i];
            i++;
        }
        bedDText[i - start] = 0;
        switch (deviceModel) {
        case 1002:
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            break;
        }
        break;
    }
    case UI_GET_CURRENT_PRINT_STATE:
        if (*text == '0') {
            text++;
            shownPrintState = atoi(text);
            systemState.printState = atoi(text);
            logcImpl(1, "custom/commu_thread.c:2010", "the print_state change:%d", systemState.printState);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowPrintState(systemState.printState);
                break;
            }
            break;
        } else if (*text == '1') {
            text++;
            start = 0;
            for (i = 0; length > i; i++) {
                if (i > 15) {
                    break;
                }
                if (text[i] == '\t') {
                    break;
                }
                printSecondsText[i] = text[i];
            }
            printSecondsText[i] = 0;
            i++;
            start = i;
            while (length > i) {
                if (i - start > 15) {
                    break;
                }
                if (text[i] == '\t') {
                    break;
                }
                remainingSecondsText[i - start] = text[i];
                i++;
            }
            remainingSecondsText[i - start] = 0;
            i++;
            start = i;
            while (length > i) {
                if (i - start > 3) {
                    break;
                }
                if (text[i] == '\t') {
                    break;
                }
                progressText[i - start] = text[i];
                i++;
            }
            progressText[i - start] = 0;
            i++;
            start = i;
            unsigned int layer = 0;
            char number[20] = {0};
            while (length > i) {
                if ((unsigned int)(i - start) > 19) {
                    break;
                }
                if (text[i] == '\t') {
                    break;
                }
                number[i - start] = text[i];
                i++;
            }
            number[i - start] = 0;
            layer = atoi(number);
            i++;
            start = i;
            unsigned int layers = 0;
            memset(number, 0, sizeof(number));
            while (length > i) {
                if ((unsigned int)(i - start) > 19) {
                    break;
                }
                if (text[i] == '\t') {
                    break;
                }
                number[i - start] = text[i];
                i++;
            }
            number[i - start] = 0;
            layers = atoi(number);
            i++;
            start = i;
            unsigned int total = 0;
            memset(number, 0, sizeof(number));
            while (length > i) {
                if ((unsigned int)(i - start) > 19) {
                    break;
                }
                if (text[i] == '\t') {
                    break;
                }
                number[i - start] = text[i];
                i++;
            }
            number[i - start] = 0;
            total = atoi(number);
            currentPrint.layers = layers;
            currentPrint.layer = layer;
            logcImpl(1, "custom/commu_thread.c:2130", "%s,%s,%s,%d,%d,%d", printSecondsText, remainingSecondsText,
                     progressText, layer, layers, total);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowPrintLayer(layer, layers);
                ShowPrintTimes(atoi(printSecondsText), atoi(remainingSecondsText), atoi(progressText), total);
                break;
            }
        }
        break;
    case UI_GET_PRINT_DOUBLE_SPEED: {
        for (i = 0; length > i; i++) {
            if (i > 2) {
                break;
            }
            printSpeedText[i] = text[i];
            if (text[i] == 0) {
                break;
            }
        }
        printSpeedText[i] = 0;
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            ShowPrintSpeed(atoi(printSpeedText));
            AxisMoveShowPrintSpeed();
            break;
        }
        break;
    }
    case UI_GET_CURRENT_LANGUAGE:
        if (length != 0) {
            currentLanguage = atoi(text);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowLanguage(currentLanguage);
                break;
            }
        }
        break;
    case UI_GET_DEVICE_ALL_INFO: {
        memset(&machineInfo, 0, 512);
        start = 0;
        for (i = 0; length > i; i++) {
            if (text[i] == '\t') {
                break;
            }
            machineTypeText[i] = text[i];
        }
        machineTypeText[i] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            hardwareVersionText[i - start] = text[i];
            i++;
        }
        hardwareVersionText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            printerFirmwareText[i - start] = text[i];
            i++;
        }
        printerFirmwareText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            firmwareVersion[i - start] = text[i];
            i++;
        }
        firmwareVersion[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            printTimeText[i - start] = text[i];
            i++;
        }
        printTimeText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            macText[i - start] = text[i];
            i++;
        }
        macText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            websiteText[i - start] = text[i];
            i++;
        }
        websiteText[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            machineInfo.storageTotal[i - start] = text[i];
            i++;
        }
        machineInfo.storageTotal[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            machineInfo.storageShown[i - start] = text[i];
            i++;
        }
        machineInfo.storageShown[i - start] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == 0) {
                break;
            }
            machineInfo.name[i - start] = text[i];
            i++;
        }
        strcpy(machineInfo.type, machineTypeText);
        strcpy(machineInfo.hardwareVersion, hardwareVersionText);
        strcpy(machineInfo.firmwareVersion, printerFirmwareText);
        strcpy(machineInfo.screenVersion, firmwareVersion);
        strcpy(machineInfo.printTime, printTimeText);
        strcpy(machineInfo.mac, macText);
        strcpy(machineInfo.crealityUrl, websiteText);
        logcImpl(
            1, "custom/commu_thread.c:2337",
            "Machine type: %s, name: %s, Hw Ver: %s, Fw Ver: %s, Screen Ver: %s,                 PrintTime: %s, Mac: %s, CrealityUrl: %s",
            &machineInfo, machineInfo.name, machineInfo.hardwareVersion, machineInfo.firmwareVersion,
            machineInfo.screenVersion, machineInfo.printTime, machineInfo.mac, machineInfo.crealityUrl);
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            AboutDeviceShowInfo(machineInfo);
            SettingsShowVersion(firmwareVersion);
            VersionCheckShowVersion(firmwareVersion);
            break;
        }
        break;
    }
    case UI_GET_CXY_BINDING_QRCODE:
        if (length > 2) {
            if (*text == '1') {
                text++;
                i = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (*text == '2') {
                text++;
                int n = 0;
                char path[256] = {0};
                while (*text != 0) {
                    if (*text == 0) {
                        break;
                    }
                    if ((unsigned int)n <= 254) {
                        path[n++] = *text;
                    }
                    text++;
                }
                path[n] = 0;
                logcImpl(1, "custom/commu_thread.c:2405", "faq_qrcode:%s", path);
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
        }
        break;
    case UI_GET_PRINT_FLOW_PARA: {
        for (i = 0; length > i; i++) {
            if (i > 2) {
                break;
            }
            if (text[i] == 0) {
                break;
            }
            printFlowText[i] = text[i];
        }
        printFlowText[i] = 0;
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            ShowPrintFlow(atoi(printFlowText));
            ExpertTrafficShowPercent(atoi(printFlowText));
            break;
        }
        break;
    }
    case UI_GET_HOME_AXES_STATE:
        if (*text == '0') {
            isXHomed = 0;
        } else {
            isXHomed = 1;
        }
        if (text[1] == '0') {
            isYHomed = 0;
        } else {
            isYHomed = 1;
        }
        if (text[2] == '0') {
            isZHomed = 0;
        } else {
            isZHomed = 1;
        }
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            ShowHomedAxes(isXHomed, isYHomed, isZHomed);
            break;
        }
        break;
    case UI_SET_ERRORCODE_HANDLE: {
        start = 0;
        for (i = 0; length > i; i++) {
            if (i > 15) {
                break;
            }
            if (text[i] == '\t') {
                break;
            }
            errorCodeText[i] = text[i];
        }
        errorCodeText[i] = 0;
        i++;
        start = i;
        while (length > i) {
            if (text[i] == '\t') {
                break;
            }
            k1ErrorCodeText[i - start] = text[i];
            i++;
        }
        k1ErrorCodeText[i - start] = 0;
        logcImpl(1, "custom/commu_thread.c:2517", "errorcode:%s,k1_errorcode:%s,error msg:%s", errorCodeText,
                 k1ErrorCodeText, &text[i + 1]);
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            EnterErrorMsgbox(atoi(errorCodeText), atoi(k1ErrorCodeText), &text[i + 1]);
            break;
        }
        break;
    }
    case UI_GET_DEVICE_UPGRADE_INFO: {
        int mode = *text - '0';
        if (mode == 0) {
            text++;
            char stateText[8] = {0};
            char percentText[8] = {0};
            char *found = strchr(text, '\t');
            if (found != NULL) {
                strncpy(stateText, text,
                        (size_t)(found - text) < sizeof(stateText) - 1 ? (size_t)(found - text)
                                                                       : sizeof(stateText) - 1);
                text = &found[1];
                for (i = 0; length > i; i++) {
                    if (text[i] == 0) {
                        break;
                    }
                    if (i <= 6) {
                        percentText[i] = text[i];
                    }
                }
            } else {
                strncpy(stateText, text, sizeof(stateText) - 1);
            }
            char state = atoi(stateText);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                UpdateversionShowProgress(state, percentText);
                UndeclaredSelftestVersionCheckShowProgress(state, percentText);
                break;
            }
        } else {
            text++;
            char model[64] = {0};
            char version[64] = {0};
            char size[64] = {0};
            int notesSize = length;
            char *notes = NULL;
            bool hasNew = 0;
            char boxes = 0;
            bool important = 0;
            if (mode != 5 && mode != 6) {
                if (length > 4) {
                    notes = malloc(notesSize);
                    if (notes != NULL) {
                        memset(notes, 0, notesSize);
                    }
                    hasNew = 1;
                    char *part = strtok(text, "\t");
                    int field = 0;
                    while (part != NULL) {
                        switch (field) {
                        case 0:
                            strcpy(model, part);
                            logcImpl(1, "custom/commu_thread.c:2613", "%d:%s", field, model);
                            break;
                        case 1:
                            strcpy(version, part);
                            logcImpl(1, "custom/commu_thread.c:2617", "%d:%s", field, version);
                            break;
                        case 2:
                            strcpy(size, part);
                            logcImpl(1, "custom/commu_thread.c:2621", "%d:%s", field, size);
                            break;
                        case 3:
                            important = atoi(part) != 0;
                            logcImpl(1, "custom/commu_thread.c:2625", "%d:%d", field, important);
                            break;
                        case 4:
                            if (notes != NULL) {
                                strcpy(notes, part);
                                logcImpl(1, "custom/commu_thread.c:2632", "%d:%s", field, notes);
                            }
                            break;
                        default:
                            logcImpl(2, "custom/commu_thread.c:2637", "analyze data flag is not exist");
                            break;
                        }
                        field++;
                        part = strtok(NULL, "\t");
                    }
                }
            } else {
                char digit[2] = {0};
                digit[0] = *text;
                boxes = strtol(digit, NULL, 16);
                logcImpl(1, "custom/commu_thread.c:2650", "------upgrade cfs %x", boxes);
                if (mode == 6) {
                    signed char first = -1;
                    char unusedFound __attribute__((unused)) = 0;
                    for (int box = 0; box <= 3; box++) {
                        if ((boxes >> box & 1) != 0) {
                            first = box;
                            break;
                        }
                    }
                    UpgradeEntry *upgrades = GetUsbUpgrades();
                    if (upgrades != NULL && first >= 0) {
                        strncpy(version, upgrades[4 + first].version, 63);
                        snprintf(size, 63, "%d", upgrades[4 + first].size);
                    }
                } else if (checkCfsVersionFlag == 0) {
                    signed char first = -1;
                    signed char count = 0;
                    for (int box = 0; box <= 3; box++) {
                        if ((boxes >> box & 1) != 0) {
                            if (first < 0) {
                                first = box;
                            }
                            count++;
                        }
                    }
                    logcImpl(1, "custom/commu_thread.c:2687", "----------upgrade cfs %0x", boxes);
                    if (first >= 0 && first <= 3) {
                        logcImpl(1, "custom/commu_thread.c:2690", "----------upgrade cfs count %d", count);
                        if (count > 1) {
                            boxes = boxes & ~(signed char)(1 << first);
                        }
                    } else {
                        logcImpl(1, "custom/commu_thread.c:2696", "----------upgrade cfs none");
                        boxes = 0;
                    }
                    logcImpl(1, "custom/commu_thread.c:2700", "---------last upgrade cfs %0x, cfs_index %d", boxes,
                             first);
                    if (boxes != 0 && first >= 0) {
                        UpgradeEntry *upgrades = GetOnlineUpgrades();
                        strncpy(version, upgrades[first + 4].version, 63);
                        snprintf(size, 63, "%d", upgrades[first + 4].size);
                        notes = malloc(strlen(upgrades[first + 4].text) + 1);
                        if (notes != NULL) {
                            memset(notes, 0, strlen(upgrades[first + 4].text) + 1);
                        }
                        if (notes != NULL) {
                            strncpy(notes, upgrades[first + 4].text, strlen(upgrades[first + 4].text));
                        }
                    }
                }
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (mode == 1) {
                    logcImpl(1, "custom/commu_thread.c:2737",
                             "--------linux ota has new %d, setting flag %d, check Version %d", hasNew,
                             settingsVersionFlag, checkVersionFlag);
                    if (settingsVersionFlag != 0) {
                        char show = 0;
                        if (hasNew && important) {
                            if (UpdateversionGetDismissTime() != 0) {
                                if (NowMs() - UpdateversionGetDismissTime() > 86399999) {
                                    show = 1;
                                }
                            } else {
                                show = 1;
                            }
                        }
                        if (show != 0) {
                            UpdateversionShowNew(mode, model, version, size, notes, hasNew, important);
                        } else {
                            SettingsShowNewVersion(hasNew);
                        }
                    } else if (checkVersionFlag > 0) {
                        checkVersionFlag--;
                        if (checkVersionFlag < 0) {
                            checkVersionFlag = 0;
                        }
                        if (hasNew) {
                            UpdateversionShowNew(mode, model, version, size, notes, hasNew, important);
                        }
                    } else {
                        UpdateversionShowNew(mode, model, version, size, notes, hasNew, important);
                        SelftestVersionCheckShowNew(mode, model, version, size, notes, hasNew);
                    }
                } else if (mode == 5) {
                    if (checkCfsVersionFlag != 0) {
                        if (boxes != 0) {
                            VersionCheckHideNewBoxes();
                            VersionCheckShowNewBoxes(boxes, 1);
                        } else {
                            VersionCheckHideNewBoxes();
                        }
                        checkCfsVersionFlag--;
                        if (checkCfsVersionFlag <= 0) {
                            checkCfsVersionFlag = 0;
                        }
                    } else {
                        UpdateversionShowNew(mode, model, version, size, notes, boxes, important);
                    }
                } else if (mode == 2) {
                    if (hasNew) {
                        UpdateversionShowNew(mode, model, version, size, notes, hasNew, important);
                    } else {
                        UpdateversionShowNew(mode, model, version, size, notes, hasNew, important);
                    }
                } else if (mode == 6) {
                    UpdateversionShowNew(mode, model, version, size, notes, boxes, important);
                }
                break;
            }
            if (notes != NULL) {
                free(notes);
            }
            break;
        }
        break;
    }
    case UI_GET_DEVICE_STATE_PUSH:
        if (*text == '1') {
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '2') {
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowScreenOn(1);
                break;
            }
        } else if (*text == '4') {
            text++;
            char changed __attribute__((unused)) = 0;
            bool present;
            if (*text == '1') {
                logcImpl(1, "custom/commu_thread.c:2877", "udisk exist.");
                present = 1;
            }
            if (*text == '0') {
                logcImpl(1, "custom/commu_thread.c:2882", "udisk pop up.");
                present = 0;
            }
            if (systemState.udisk != present) {
                changed = 1;
                systemState.udisk = present;
                ShowUdisk(systemState.udisk);
                if (systemState.udisk) {
                    EnterUpdatePage(2);
                }
                CheckServerConfigFile(systemState.udisk);
                if (IsFactoryTest()) {
                    FactoryTestShowUdisk();
                }
                StartMonkeyTest();
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '5') {
            text++;
            int modelCamera = 0;
            int nozzleCamera = 0;
            modelCamera = *text - '0';
            nozzleCamera = text[2] - '0';
            logcImpl(1, "custom/commu_thread.c:2925", "take camera state:model camer%d,nozzle camera%d.", modelCamera,
                     nozzleCamera);
            systemState.modelCamera = modelCamera;
            systemState.nozzleCamera = nozzleCamera;
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                PrintHomeShowCamera(systemState.modelCamera);
                break;
            }
            if (IsFactoryTest()) {
                FactoryTestShowCamera(0, modelCamera);
                FactoryTestShowCamera(1, nozzleCamera);
            }
        } else if (*text == '6') {
            bool hasUser = 0;
            systemState.hasUser = 0;
            if (text[1] != 0) {
                char *part = strtok(&text[1], "\t");
                if (part != NULL) {
                    snprintf(cloudUser.name, sizeof(cloudUser.name), "%s", part);
                }
                part = strtok(NULL, "\t");
                if (part != NULL) {
                    snprintf(cloudUser.id, sizeof(cloudUser.id), "%s", part);
                }
                part = strtok(NULL, "\t");
                if (part != NULL) {
                    snprintf(cloudUser.picture, sizeof(cloudUser.picture), "%s", part);
                }
                logcImpl(1, "custom/commu_thread.c:2970", "cxyusername:%s, userid:%s, imgsrc:%s", cloudUser.name,
                         cloudUser.id, cloudUser.picture);
                hasUser = 1;
                systemState.hasUser = 1;
            }
            switch (deviceModel) {
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                DevicebindingShowUser(hasUser, cloudUser);
                SelftestDevicebindingShowUser(hasUser, cloudUser);
                SettingsShowUser(hasUser, cloudUser);
                PrintHomeShowUser(hasUser, cloudUser);
                break;
            case 1002:
                break;
            default:
                break;
            }
        } else if (*text == '7') {
            text++;
            char changed __attribute__((unused)) = 0;
            if (*text == '1') {
                logcImpl(1, "custom/commu_thread.c:3002", "klipper connect success.");
                systemState.klipperConnected = 1;
            }
            if (*text == '0') {
                logcImpl(1, "custom/commu_thread.c:3007", "klipper connect disconnect.");
                systemState.klipperConnected = 0;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowKlipperReady(systemState.klipperConnected != 0);
                break;
            }
        } else if (*text == '8') {
            text++;
            char throat[20] = {0};
            char board[20] = {0};
            char modelFan[20] = {0};
            char chamber[20] = {0};
            sscanf(text, "%s\t%s\t%s\t%s", throat, board, modelFan, chamber);
            systemState.fanSpeedThroat = atoi(throat);
            systemState.fanSpeedBoard = atoi(board);
            systemState.fanSpeedModel = atoi(modelFan);
            systemState.fanSpeedChamber = atoi(chamber);
            logcImpl(1, "custom/commu_thread.c:3047", "fan speed throat :%d, board:%d, model:%d, chamber:%d",
                     systemState.fanSpeedThroat, systemState.fanSpeedBoard, systemState.fanSpeedModel,
                     systemState.fanSpeedChamber);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (systemState.fanSpeedThroat > 0) {
                    SelftestAllCheckDone(CHECK_NOZZLE_FAN, 1);
                } else {
                    SelftestAllCheckDone(CHECK_NOZZLE_FAN, 0);
                }
                if (deviceModel == 1013 || deviceModel == 1018 || deviceModel == 1016 || deviceModel == 1015 ||
                    deviceModel == 1014 || deviceModel == 1017) {
                    if (systemState.fanSpeedModel > 0) {
                        SelftestAllCheckDone(CHECK_MODEL_FAN, 1);
                    } else {
                        SelftestAllCheckDone(CHECK_MODEL_FAN, 0);
                    }
                } else if (systemState.fanSpeedBoard > 0) {
                    SelftestAllCheckDone(CHECK_MODEL_FAN, 1);
                } else {
                    SelftestAllCheckDone(CHECK_MODEL_FAN, 0);
                }
                break;
            }
        } else if (*text == '9') {
            text++;
            if (*text == '1') {
                systemState.fanFeedback = 1;
            }
            if (*text == '0') {
                systemState.fanFeedback = 0;
            }
            logcImpl(1, "custom/commu_thread.c:3092", "system_state Fanfeedback:%d", systemState.fanFeedback);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'a') {
            text++;
            if (*text == '1') {
                systemState.laserState = 1;
            }
            if (*text == '0') {
                systemState.laserState = 0;
            }
            logcImpl(1, "custom/commu_thread.c:3117", "system_state Laser_state:%d", systemState.laserState);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'b') {
            text++;
            if (*text == '1') {
                systemState.mqttState = 1;
            }
            if (*text == '0') {
                systemState.mqttState = 0;
            }
            logcImpl(1, "custom/commu_thread.c:3142", "system_state Mqtt_state:%d", systemState.mqttState);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (!firstUpgradeCheck && systemState.mqttState != 0 && !updateAsked) {
                    settingsVersionFlag++;
                    if (settingsVersionFlag <= 0) {
                        settingsVersionFlag = 1;
                    }
                    EnterUpdatePage(1);
                    if (CountCfsBoxes() != 0) {
                        checkCfsVersionFlag++;
                        if (checkCfsVersionFlag <= 0) {
                            checkCfsVersionFlag = 1;
                        }
                        EnterUpdatePage(5);
                    }
                    updateAsked = 1;
                }
                SelftestDevicebindingShowQrcode();
                DevicebindingShowQrcode();
                SettingsShowQrcode();
                PrintHomeShowCloud();
                break;
            }
        } else if (*text == 'c') {
            text++;
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ExcludeObjectShowObjects(text);
                break;
            }
        } else if (*text == 'd') {
            text++;
            int percent = 0;
            int udiskPercent = 0;
            sscanf(text, "%d\t%d", &percent, &udiskPercent);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowLocalScan(percent);
                ShowUdiskScan(udiskPercent);
                break;
            }
            return;
        } else if (*text == 'e') {
            text++;
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                RefreshMaterialBox();
                break;
            case 1002:
            case 1003:
            case 1004:
                break;
            }
        } else if (*text == 'f') {
            text++;
            logcImpl(1, "custom/commu_thread.c:3250", "belt mdl info : %s", text);
            memset(beltTensionXText, 0, 6);
            memset(beltTensionYText, 0, 6);
            char *found = strchr(text, '\t');
            if (found != NULL) {
                char *second = &found[1];
                *found = 0;
                strncpy(beltTensionXText, text, 4);
                strncpy(beltTensionYText, second, 4);
            } else {
                strncpy(beltTensionXText, text, 4);
                beltTensionYText[0] = 0;
            }
            logcImpl(1, "custom/commu_thread.c:3267", "belt mdlx:%s, belt mdly:%s", beltTensionXText, beltTensionYText);
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsMachineTest()) {
                    MachineBeltMdlShowTension(beltTensionXText, beltTensionYText);
                }
                break;
            case 1002:
            case 1003:
            case 1004:
                break;
            }
        } else if (*text == 'i') {
            text++;
            logcImpl(1, "custom/commu_thread.c:3289", "bed adjust z last result : %s", text);
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsMachineTest()) {
                    HotBedManualAdjustShowResult(atof(text));
                }
                break;
            }
        } else if (*text == 'j') {
            text++;
            logcImpl(1, "custom/commu_thread.c:3306", "cut_posx : %s", text);
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsMachineTest()) {
                    MachineCutDubugShowPosition(atof(text));
                }
                break;
            }
        } else if (*text == 'k') {
            text++;
            logcImpl(1, "custom/commu_thread.c:3323", "cut_state : %s", text);
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsMachineTest()) {
                    UndeclaredMachineCutDubugShowCutter(atoi(text));
                }
                UndeclaredModuleTestShowCutter(atoi(text));
                break;
            }
        } else if (*text == 'l') {
            text++;
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsMachineTest()) {
                    UndeclaredMachineAxisTwistPresShowState(atoi(text));
                }
                UndeclaredModuleTestShowAxisTwist(atoi(text));
                break;
            }
        } else if (*text == 'm') {
            text++;
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsMachineTest()) {
                    MachineAxisTwistPresShowPressure(text);
                }
                ModuleTestShowPressure(text);
                break;
            }
        } else if (*text == 'n') {
            text++;
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowMaintenance(text);
                break;
            }
        } else if (*text == 'o') {
            text++;
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowNozzleDiameter((float)atof(text));
                break;
            }
        } else if (*text == 'p') {
            text++;
            logcImpl(1, "custom/commu_thread.c:3405", "------cfs hub state %s", text);
            if (length <= 3) {
                switch (deviceModel) {
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    ShowCfsHubs(0, 0);
                    break;
                }
            } else {
                char box = *text - '0';
                char slots = text[2] - '0';
                switch (deviceModel) {
                case 1013:
                case 1016:
                case 1018:
                    ShowCfsHubs(box, slots);
                    break;
                }
            }
        } else if (*text == 'u') {
            bool waiting = text[1] != '0';
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowBedWait(waiting);
                break;
            }
        } else if (*text == 'y') {
            text++;
            int state = 0;
            int percent = 0;
            sscanf(text, "%d\t%d", &state, &percent);
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowDownload(state, percent);
                break;
            case 1002:
            case 1003:
            case 1004:
                break;
            }
        }
        break;
    case UI_GET_CAMERA_PARAMETERS:
        if (*text == '1') {
            text++;
            videoSwitch = *text++ - '0';
            switch (deviceModel) {
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowVideoSwitch(videoSwitch);
                break;
            }
        } else if (*text == '2') {
            text++;
            char location = *text;
            videoLocation = *text++ - '0';
            switch (deviceModel) {
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowVideoLocation(location);
                break;
            }
        } else if (*text == '3') {
            text++;
            for (i = 0; length > i; i++) {
                if (i > 2) {
                    break;
                }
                if (text[i] == 0) {
                    break;
                }
                videoIntervalText[i] = text[i];
            }
            videoIntervalText[i] = 0;
            switch (deviceModel) {
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowVideoInterval(atoi(videoIntervalText));
                break;
            }
        } else if (*text == '4') {
            text++;
            for (i = 0; length > i; i++) {
                if (i > 2) {
                    break;
                }
                if (text[i] == 0) {
                    break;
                }
                videoFrameRateText[i] = text[i];
            }
            videoFrameRateText[i] = 0;
            switch (deviceModel) {
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowVideoFrameRate(atoi(videoFrameRateText));
                break;
            }
        }
        switch (deviceModel) {
        case 1002:
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            break;
        }
        break;
    case UI_GET_AI_CONTROL_PARA:
        if (*text == '1') {
            text++;
            char *aiSwitch = strtok(text, "\t");
            if (aiSwitch == NULL) {
                logcImpl(2, "custom/commu_thread.c:3601", "no find AISwitch \n");
                return;
            }
            char *isFault = strtok(NULL, "\t");
            if (isFault == NULL) {
                logcImpl(2, "custom/commu_thread.c:3607", "no find IsFaultState \n");
                return;
            }
            char *faultEndstop = strtok(NULL, "\t");
            if (faultEndstop == NULL) {
                logcImpl(2, "custom/commu_thread.c:3613", "no find FaultEndstopState id\n");
                return;
            }
            char *firstLayer = strtok(NULL, "\t");
            if (firstLayer == NULL) {
                logcImpl(2, "custom/commu_thread.c:3619", "no find FirstLayerDetState id\n");
                return;
            }
            char *flowCalibration = strtok(NULL, "\t");
            if (flowCalibration == NULL) {
                logcImpl(2, "custom/commu_thread.c:3625", "no find FlowCalibrationState id\n");
                return;
            }
            char *flowSwitch = strtok(NULL, "\t");
            if (flowSwitch == NULL) {
                logcImpl(2, "custom/commu_thread.c:3631", "no find FlowCalibrationState id\n");
                return;
            }
            char *aiMode = strtok(NULL, "\t");
            if (aiMode == NULL) {
                logcImpl(2, "custom/commu_thread.c:3637", "no find AiModeState id\n");
                return;
            }
            char *flowPercent = strtok(NULL, "\t");
            if (flowPercent == NULL) {
                logcImpl(2, "custom/commu_thread.c:3643", "no find FlowPercentCalibration id\n");
                return;
            }
            char *wasteSwitch = strtok(NULL, "\t");
            if (wasteSwitch == NULL) {
                logcImpl(2, "custom/commu_thread.c:3649", "no find FlowCalibrationState id\n");
                return;
            }
            aiState.aiSwitch = atoi(aiSwitch);
            aiState.isFault = atoi(isFault);
            aiState.faultEndstop = atoi(faultEndstop);
            aiState.firstLayer = atoi(firstLayer);
            aiState.flowCalibration = atoi(flowCalibration);
            aiState.flowSwitch = atoi(flowSwitch);
            aiState.aiMode = atoi(aiMode);
            aiState.flowPercent = atoi(flowPercent);
            aiState.wasteSwitch = atoi(wasteSwitch);
            logcImpl(1, "custom/commu_thread.c:3664", "AI_state:%d, %d, %d, %d, %d, %d, %d, %d, %d", aiState.aiSwitch,
                     aiState.isFault, aiState.faultEndstop, aiState.firstLayer, aiState.flowCalibration,
                     aiState.flowSwitch, aiState.aiMode, aiState.flowPercent, aiState.wasteSwitch);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowAiSwitches(aiState);
                break;
            }
        }
        break;
    case UI_GET_XYZ_AXIS_RANGE:
        if (*text == '1') {
            text++;
            char *xMin = strtok(text, "\t");
            if (xMin == NULL) {
                logcImpl(2, "custom/commu_thread.c:3690", "no find xmin \n");
                return;
            }
            char *xMax = strtok(NULL, "\t");
            if (xMax == NULL) {
                logcImpl(2, "custom/commu_thread.c:3696", "no find xmax \n");
                return;
            }
            char *yMin = strtok(NULL, "\t");
            if (yMin == NULL) {
                logcImpl(2, "custom/commu_thread.c:3702", "no find ymin \n");
                return;
            }
            char *yMax = strtok(NULL, "\t");
            if (yMax == NULL) {
                logcImpl(2, "custom/commu_thread.c:3708", "no find ymax \n");
                return;
            }
            char *zMin = strtok(NULL, "\t");
            if (zMin == NULL) {
                logcImpl(2, "custom/commu_thread.c:3714", "no find zmin\n");
                return;
            }
            char *zMax = strtok(NULL, "\t");
            if (zMax == NULL) {
                logcImpl(2, "custom/commu_thread.c:3720", "no find zmax\n");
                return;
            }
            systemState.xMin = atoi(xMin);
            systemState.xMax = atoi(xMax);
            systemState.yMin = atoi(yMin);
            systemState.yMax = atoi(yMax);
            systemState.zMin = atoi(zMin);
            systemState.zMax = atoi(zMax);
            logcImpl(1, "custom/commu_thread.c:3730", "xyz axis range:%d, %d, %d, %d, %d, %d", systemState.xMin,
                     systemState.xMax, systemState.yMin, systemState.yMax, systemState.zMin, systemState.zMax);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        }
        break;
    case UI_GET_MATERIAL_BOX_CONFIG:
        if (*text == '0') {
            bool on = 0;
            if (text[1] == '1') {
                on = 1;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowCfsFilamentDetect(on);
                break;
            }
        } else if (*text == '1') {
            bool on = 0;
            if (text[1] == '1') {
                on = 1;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowCfsCheckOnStart(on);
                break;
            }
        } else if (*text == '2') {
            bool on = 0;
            if (text[1] == '1') {
                on = 1;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowCfsCapacityUpdate(on);
                break;
            }
        } else if (*text == '3') {
            bool on = 0;
            if (text[1] == '1') {
                on = 1;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowCfsAutoRefill(on);
                break;
            }
        }
        break;
    default:
        break;
    }
}

void SetPrinterItem(SetItem item, size_t length, const char *data)
{
    SetPrinter(item, length, data);
}

void ShowPrinterResult(int item, unsigned int length, char *text)
{
    if (!pagesReady) {
        return;
    }
    /* stock calls this one without its prototype */
    extern int UndeclaredMachineCutDubugShowCalibration() __asm__("MachineCutDubugShowCalibration");
    unsigned int i;
    switch (item) {
    case UI_SET_START_PRINT_FILE:
        if (*text == '1') {
            char number[8] = {0};
            char process[40] = {0};
            int result = sscanf(&text[1], "%s\t%s", number, process);
            logcImpl(1, "custom/commu_thread.c:3973", "result:%d,num:%s,process:%s", result, number, process);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018: {
                int operation = atoi(number);
                if (operation == 3) {
                    FileManageShowCopy(atoi(process), operation);
                } else if (operation == 2) {
                    char *found = strchr(&text[3], '\t');
                    if (found == NULL) {
                        FileManageShowCopy(atoi(process), operation);
                    }
                }
                break;
            }
            }
        } else if (*text == '2') {
        } else if (*text == '3') {
            char number[8] = {0};
            char process[40] = {0};
            int result = sscanf(&text[1], "%s\t%s", number, process);
            logcImpl(1, "custom/commu_thread.c:4033", "result:%d,num:%s,process:%s", result, number, process);
            char *found = strchr(&text[3], '\t');
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (found == NULL) {
                    VideoInfoShowExport(atoi(process));
                }
                break;
            }
        }
        break;
    case UI_SET_DEV_AXIS_RECOUP_DATA: {
        for (i = 0; i < length; i++) {
            if (i > 6) {
                break;
            }
            zOffsetText[i] = text[i];
            if (text[i] == 0) {
                break;
            }
        }
        zOffsetText[i] = 0;
        switch (deviceModel) {
        case 1002:
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            break;
        }
        break;
    }
    case UI_SET_HEATING_TARGET_TEMP:
        if (*text == '1') {
            for (i = 0; i < length; i++) {
                if (i > 2) {
                    break;
                }
                bedTargetText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedTargetText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '2') {
            for (i = 0; i < length; i++) {
                if (i > 2) {
                    break;
                }
                nozzleTargetText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            nozzleTargetText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        }
        break;
    case UI_SET_CONTROL_AXIS_MOVE:
        switch (deviceModel) {
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            if (*text == 'X' || *text == 'Y' || *text == 'Z' || *text == 'E') {
                AxisMoveSetMoveState(atoi(&text[1]));
                if (*text == 'E') {
                    AxisMoveSetExtruderState(atoi(&text[1]));
                }
            }
            if ((*text > '@' && *text <= 'D') || *text == 'H') {
                ShowHomeResult(text[1]);
            }
            if (IsMachineTest()) {
                if (GetDeviceState().homed.x != 0 && GetDeviceState().homed.y != 0 && GetDeviceState().homed.z != 0) {
                    MachineBeltMdlHomed();
                }
                if (*text == 'E') {
                    MachineCleanNozzleSetExtruderState(atoi(&text[1]));
                }
            }
            break;
        case 1003:
        case 1004:
            if ((*text > '@' && *text <= 'D') || *text == 'H') {
                ShowHomeResult(text[1]);
            }
            if (*text == 'H' && text[1] == '1') {
                SelftestCompletedNextMove(1);
            }
            if (*text == 'Z' && text[1] == '1') {
                SelftestCompletedNextMove(2);
            }
            break;
        case 1002:
            break;
        }
        break;
    case UI_SET_WARM_UP_TEMP_PARA:
        if (*text == '1') {
            if (text[1] == '1') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 2) {
                        break;
                    }
                    preheatNozzlePlaText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                preheatNozzlePlaText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '2') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 2) {
                        break;
                    }
                    preheatBedPlaText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                preheatBedPlaText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
        } else if (*text == '2') {
            if (text[1] == '1') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 2) {
                        break;
                    }
                    preheatNozzleAbsText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                preheatNozzleAbsText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '2') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 2) {
                        break;
                    }
                    preheatBedAbsText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                preheatBedAbsText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
        } else if (*text == '3') {
            if (text[1] == '1') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 2) {
                        break;
                    }
                    preheatNozzle3Text[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                preheatNozzle3Text[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '2') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 2) {
                        break;
                    }
                    preheatBed3Text[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                preheatBed3Text[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
        }
        break;
    case UI_SET_DEVICE_CONFIG_STATE:
        switch (*text) {
        case '0':
            if (text[1] == '1') {
                isModelFanOn = 1;
            } else {
                isModelFanOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        case '1':
            if (text[1] == '1') {
                isLightOn = 1;
            } else {
                isLightOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        case '2':
            if (text[1] == '1') {
                wifiState = 1;
                break;
            }
            wifiState = 0;
            break;
        case '3':
            if (text[1] == '1') {
                nozzleTargetText[0] = '0';
                nozzleTargetText[1] = 0;
                bedTargetText[0] = '0';
                bedTargetText[1] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
            break;
        case '4':
            if (text[1] == '1') {
                isAutoPowerOffOn = 1;
            } else {
                isAutoPowerOffOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        case '8':
            if (text[1] == '1') {
                isPowerLossOn = 1;
            } else {
                isPowerLossOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        case '9':
            if (text[1] == '1') {
                isSelfTestOn = 1;
            } else {
                isSelfTestOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        case 'a':
            if (text[1] == '1') {
                isSoundOn = 1;
            } else {
                isSoundOn = 0;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        case 'c':
            themeMode = text[1];
            break;
        case 'd':
            if (text[1] == '0') {
            } else if (text[1] == '1') {
            }
            logcImpl(1, "custom/commu_thread.c:4580", "motor_state: %c", text[1]);
            break;
        case 's':
            systemState.agreeSharePicture = atoi(&text[1]) != 0;
            logcImpl(1, "custom/commu_thread.c:4591", "the IsAgreeSharePicture value:%d",
                     systemState.agreeSharePicture);
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        default:
            break;
        }
        break;
    case UI_SET_WIFI_OPERATE:
        switch (deviceModel) {
        case 1002:
            break;
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            if (length == 2) {
                if (*text == '0') {
                    logcImpl(2, "custom/commu_thread.c:4632", "wifi connect faild.");
                    if (!wifiErrorShown) {
                        ShowMsgbox(textConnectionFailed[GetLanguage()], NULL, 1000, lv_scr_act());
                    }
                    ShowWaiting(0);
                } else if (*text == '1') {
                    logcImpl(1, "custom/commu_thread.c:4641", "wifi connect success.");
                    ShowWaiting(0);
                } else if (*text == '2') {
                } else if (*text == '3') {
                    logcImpl(2, "custom/commu_thread.c:4650", "wifi password error.");
                    ShowMsgbox(textIncorrectPassword[GetLanguage()], NULL, 1000, lv_scr_act());
                    SetMsgboxClosed(OnWifiErrorClosed);
                    wifiErrorShown = 1;
                    ShowWaiting(0);
                } else if (*text == '4') {
                    logcImpl(2, "custom/commu_thread.c:4658", "wifi connect timeout.");
                    wifiErrorShown = 1;
                    ShowMsgbox(textConnectionTimeout[GetLanguage()], NULL, 1000, lv_scr_act());
                    SetMsgboxClosed(OnWifiErrorClosed);
                    ShowWaiting(0);
                } else if (*text == '5') {
                    logcImpl(2, "custom/commu_thread.c:4667", "wifi connect miss.");
                    wifiErrorShown = 1;
                    ShowMsgbox(textCantFindTheHotspot[GetLanguage()], NULL, 1000, lv_scr_act());
                    SetMsgboxClosed(OnWifiErrorClosed);
                    ShowWaiting(0);
                }
            }
            break;
        }
        break;
    case UI_SET_IN_AND_OUT_MATERIAL:
        switch (deviceModel) {
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            logcImpl(1, "custom/commu_thread.c:4695", "----fila action proccess: %s", text);
            if (*text == '2') {
                ShowFilamentStep(0);
            } else if (*text == '1') {
                ShowFilamentStep(0);
            }
            break;
        case 1002:
            break;
        }
        break;
    case UI_SET_LEVELING_CONTROL:
        if (*text == '1') {
            switch (text[1]) {
            case '1':
                break;
            case '2':
                break;
            case '3':
                break;
            case '4':
                break;
            case '5':
                break;
            default:
                break;
            }
        } else if (*text == '2') {
        } else if (*text == '3') {
            char percentText[5];
            for (i = 0; i < length - 1; i++) {
                if (i > 2) {
                    break;
                }
                percentText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            levelPercent = atoi(percentText);
            percentText[i] = '%';
            percentText[i + 1] = 0;
            logcImpl(1, "custom/commu_thread.c:4765", "auto level proccess: %d", levelPercent);
            if (levelPercent > 99) {
                SelftestAllCheckDone(CHECK_LEVELING, 1);
                BedMeshAdjustFreeButtons();
            } else if (levelPercent == -1) {
                SelftestAllCheckDone(CHECK_LEVELING, 0);
                BedMeshAdjustFreeButtons();
            }
        } else if (*text == '4') {
            if (length != 0) {
                levelPoints = text[1];
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '5') {
        } else if (*text == '6') {
        }
        break;
    case UI_SET_DEV_SPORTS_PARAMETER:
        switch (*text) {
        case '1':
            if (text[1] == '1') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 5) {
                        break;
                    }
                    stepsXText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                stepsXText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '2') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 5) {
                        break;
                    }
                    stepsYText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                stepsYText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '3') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 5) {
                        break;
                    }
                    stepsZText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                stepsZText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '4') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 5) {
                        break;
                    }
                    stepsEText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                stepsEText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
            break;
        case '2':
            if (text[1] == '1') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    accelXText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                accelXText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '2') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    accelYText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                accelYText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '3') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    accelZText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                accelZText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '4') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    accelEText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                accelEText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
            break;
        case '3':
            if (text[1] == '1') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    jerkXText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                jerkXText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '2') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    jerkYText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                jerkYText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '3') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    jerkZText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                jerkZText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '4') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 4) {
                        break;
                    }
                    jerkEText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                jerkEText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
            break;
        case '4':
            if (text[1] == '1') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 3) {
                        break;
                    }
                    maxSpeedXText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                maxSpeedXText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '2') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 3) {
                        break;
                    }
                    maxSpeedYText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                maxSpeedYText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '3') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 3) {
                        break;
                    }
                    maxSpeedZText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                maxSpeedZText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            } else if (text[1] == '4') {
                for (i = 0; i < length - 2; i++) {
                    if (i > 3) {
                        break;
                    }
                    maxSpeedEText[i] = text[i + 2];
                    if (text[i + 2] == 0) {
                        break;
                    }
                }
                maxSpeedEText[i] = 0;
                switch (deviceModel) {
                case 1002:
                case 1003:
                case 1004:
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    break;
                }
            }
            break;
            break;
        default:
            break;
        }
        break;
    case UI_SET_ORGIN_OFFSET_DATA:
        if (*text == '1') {
            for (i = 0; i < length; i++) {
                if (i > 6) {
                    break;
                }
                originXText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            originXText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '2') {
            for (i = 0; i < length; i++) {
                if (i > 6) {
                    break;
                }
                originYText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            originYText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '3') {
            for (i = 0; i < length; i++) {
                if (i > 6) {
                    break;
                }
                originZText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            originZText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        }
        break;
    case UI_SET_AUTO_PID_PARA:
        if (*text == '1') {
            pidPercent = 0;
            for (i = 0; i < length - 1; i++) {
                if (i > 2) {
                    break;
                }
                nozzlePidTempText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            nozzlePidTempText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '2') {
            for (i = 0; i < length - 1; i++) {
                if (i > 1) {
                    break;
                }
                nozzlePidTimesText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            nozzlePidTimesText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '3') {
            pidPercent = 0;
            for (i = 0; i < length - 1; i++) {
                if (i > 2) {
                    break;
                }
                bedPidTempText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedPidTempText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '4') {
            for (i = 0; i < length - 1; i++) {
                if (i > 1) {
                    break;
                }
                bedPidTimesText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedPidTimesText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '5') {
        } else if (*text == '6') {
            char percentText[5] = {0};
            for (i = 0; i < length - 1; i++) {
                if (i > 2) {
                    break;
                }
                percentText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            percentText[i] = 0;
            pidPercent = atoi(percentText);
            percentText[i] = '%';
            percentText[i + 1] = 0;
            logcImpl(1, "custom/commu_thread.c:5560", "auto pid proccess: %d", pidPercent);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ExpertBedPidShowProgress();
                ExpertHotPidShowProgress();
                break;
            }
        } else if (*text == '7') {
            pidPercent = 0;
        }
        break;
    case UI_SET_TEMP_PID_PARA:
        switch (*text) {
        case '1': {
            for (i = 0; i < length - 1; i++) {
                if (i > 7) {
                    break;
                }
                nozzlePText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            nozzlePText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        }
        case '2': {
            for (i = 0; i < length - 1; i++) {
                if (i > 7) {
                    break;
                }
                nozzleIText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            nozzleIText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        }
        case '3': {
            for (i = 0; i < length - 1; i++) {
                if (i > 7) {
                    break;
                }
                nozzleDText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            nozzleDText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        }
        case '4': {
            for (i = 0; i < length - 1; i++) {
                if (i > 7) {
                    break;
                }
                bedPText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedPText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        }
        case '5': {
            for (i = 0; i < length - 1; i++) {
                if (i > 7) {
                    break;
                }
                bedIText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedIText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
            break;
        }
        case '6': {
            for (i = 0; i < length - 1; i++) {
                if (i > 7) {
                    break;
                }
                bedDText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedDText[i] = 0;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } break;
        default:
            break;
        }
        break;
    case UI_SET_PRINT_DOUBLE_SPEED: {
        for (i = 0; i < length; i++) {
            if (i > 2) {
                break;
            }
            printSpeedText[i] = text[i];
            if (text[i] == 0) {
                break;
            }
        }
        printSpeedText[i] = 0;
        switch (deviceModel) {
        case 1002:
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            break;
        }
        break;
    }
    case UI_SET_SYSTEM_LANGUAGE:
        currentLanguage = atoi(text);
        switch (deviceModel) {
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            logcImpl(1, "custom/commu_thread.c:5829", "-----cur language: %d", currentLanguage);
            ChangelanguageDone(currentLanguage);
            break;
        case 1002:
            break;
        }
        break;
    case UI_SET_HOT_BED_SIZE:
        if (*text == '1') {
            for (i = 0; i < length; i++) {
                if (i > 2) {
                    break;
                }
                bedLengthText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedLengthText[i] = 0;
        } else if (*text == '2') {
            for (i = 0; i < length; i++) {
                if (i > 2) {
                    break;
                }
                bedWidthText[i] = text[i + 1];
                if (text[i + 1] == 0) {
                    break;
                }
            }
            bedWidthText[i] = 0;
        }
        break;
    case UI_SET_REPEAT_PRINT_TIMES: {
        for (i = 0; i < length; i++) {
            if (i > 1) {
                break;
            }
            repeatTimesText[i] = text[i];
            if (text[i] == 0) {
                break;
            }
        }
        repeatTimesText[i] = 0;
        switch (deviceModel) {
        case 1002:
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            break;
        }
        break;
    }
    case UI_SET_PRINT_FLOW_PARA: {
        for (i = 0; i < length; i++) {
            if (i > 2) {
                break;
            }
            printFlowText[i] = text[i];
            if (text[i] == 0) {
                break;
            }
        }
        printFlowText[i] = 0;
        switch (deviceModel) {
        case 1002:
        case 1003:
        case 1004:
        case 1013:
        case 1014:
        case 1015:
        case 1016:
        case 1017:
        case 1018:
            break;
        }
        break;
    }
    case UI_SET_RESTART_KLIPPER: {
        int type = *text - '0';
        int result = text[1] - '0';
        PrintHomeSetRetry(type, result);
        break;
    }
    case UI_SET_DEVICE_STATE_PUSH:
        if (*text == '3') {
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                logcImpl(1, "custom/commu_thread.c:5972", "-----InputshapingCheck res: %s", text);
                if (text[1] == '0') {
                    SelftestAllCheckDone(CHECK_SHAPING, 0);
                }
                if (text[1] == '1') {
                    SelftestAllCheckDone(CHECK_SHAPING, 1);
                }
                break;
            }
        } else if (*text == '6') {
            char loggedOut __attribute__((unused)) = 0;
            if (text[1] == '1') {
                logcImpl(1, "custom/commu_thread.c:5989", "log out success");
                loggedOut = 1;
                systemState.hasUser = 0;
            } else {
                logcImpl(1, "custom/commu_thread.c:5995", "log out fail");
                loggedOut = 0;
            }
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "6");
                break;
            }
        } else if (*text == 'a') {
            logcImpl(1, "custom/commu_thread.c:6019", "AI check result:%d", text[1] - '0');
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == 'f') {
            text++;
            logcImpl(1, "custom/commu_thread.c:6042", "belt tension res: %s", text);
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowBeltTensionResult(atoi(text));
                break;
            case 1002:
            case 1003:
            case 1004:
                break;
            }
        } else if (*text == 'h') {
            if (strlen(text) <= 1) {
                return;
            }
            text++;
            logcImpl(1, "custom/commu_thread.c:6065", "-----cut cal res: %s", text);
            switch (deviceModel) {
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                if (IsMachineTest()) {
                    UndeclaredMachineCutDubugShowCalibration(atoi(text));
                }
                if (atoi(text) == 1) {
                    SelftestAllCheckDone(CHECK_CUTTER, 1);
                } else if (atoi(text) == 0) {
                    SelftestAllCheckDone(CHECK_CUTTER, 0);
                }
                break;
            case 1002:
            case 1003:
            case 1004:
                break;
            }
        } else if (*text == 'v') {
            if (strlen(text) <= 1) {
                return;
            }
            text++;
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1014:
            case 1015:
            case 1017:
                break;
            case 1013:
            case 1016:
            case 1018:
                if (isFirstStart) {
                    if (atoi(text) == 1) {
                        SelftestAllCheckDone(CHECK_LEVELING, 1);
                    } else if (atoi(text) == 0) {
                        SelftestAllCheckDone(CHECK_LEVELING, 0);
                    }
                    break;
                }
                break;
            }
        }
        break;
    case UI_SET_USER_EXPORT_LOG:
        if (*text == '1') {
            int logState = 0;
            int process = 0;
            char number[255] = {0};
            int n = 0;
            for (i = 0; i < length - 1; i++) {
                number[n++] = text[i + 1];
                if (text[i + 1] == '\t') {
                    logState = atoi(number);
                    n = 0;
                    memset(number, 0, sizeof(number));
                } else if (text[i + 1] == 0) {
                    process = atoi(number);
                    n = 0;
                    memset(number, 0, sizeof(number));
                    break;
                }
            }
            logcImpl(1, "custom/commu_thread.c:6151", "export log state:%d, process:%d", logState, process);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ExportlogShowState(logState, process);
                break;
            }
        } else if (*text == '2') {
            text++;
            int logState = 0;
            int process = 0;
            char serial[256] = {0};
            char *part = strtok(text, "\t");
            int field = 0;
            while (part != NULL) {
                switch (field) {
                case 0:
                    logState = atoi(part);
                    break;
                case 1:
                    process = atoi(part);
                    break;
                case 2:
                    snprintf(serial, sizeof(serial), "%s", part);
                    break;
                default:
                    logcImpl(2, "custom/commu_thread.c:6192", "analyze data flag is not exist");
                    break;
                }
                field++;
                part = strtok(NULL, "\t");
            }
            logcImpl(1, "custom/commu_thread.c:6199", "upload log state:%d, peocess:%d, SN:%s", logState, process,
                     serial);
            switch (deviceModel) {
            case 1002:
                break;
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                CustomerServiceShowUpload(logState, process, serial);
                ShowUploadLogState(logState, process, serial);
                break;
            }
        } else if (*text == '3') {
            int result __attribute__((unused)) = 0;
            switch (text[1]) {
            case '0':
                result = 0;
                break;
            case '1':
                result = 1;
                break;
            case '2':
                result = 2;
                break;
            default:
                logcImpl(2, "custom/commu_thread.c:6232", "don't have result");
                break;
            }
            switch (deviceModel) {
            case 1002:
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                break;
            }
        } else if (*text == '4') {
            text++;
            int compressedProcess = atoi(text);
            logcImpl(1, "custom/commu_thread.c:6257", "Compressed process:%d", compressedProcess);
            switch (deviceModel) {
            case 1003:
            case 1004:
            case 1013:
            case 1014:
            case 1015:
            case 1016:
            case 1017:
            case 1018:
                ShowLogCompressed(compressedProcess);
                break;
            case 1002:
                break;
            }
        }
        break;
    case UI_SET_KLIPPER_CONSOLE_CMD:
        if (text != NULL) {
            if (strstr(text, "bed manual calibration start") != NULL) {
            } else if (strstr(text, "bed manual calibration end") != NULL) {
                logcImpl(1, "custom/commu_thread.c:6287", "z max cal res : %s", text);
                switch (deviceModel) {
                case 1013:
                case 1014:
                case 1015:
                case 1016:
                case 1017:
                case 1018:
                    HotBedManualAdjustDone(1);
                    break;
                case 1002:
                case 1003:
                case 1004:
                    break;
                }
            }
        }
        break;
    default:
        break;
    }
}
