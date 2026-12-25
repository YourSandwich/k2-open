/* k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c of display-server 1.1.8.0 (0xafb68-0xb281c). GPLv3. */
#include "ui_Screen_MachineScanGunSnNum.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <unistd.h>
#include <json-c/json.h>

#include "FileManager.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui_Screen_MachineServerSwitch.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_Widgets.h"

static char *codeErrorText = "服务器码格式错误";
static char *scanCodeText = "请扫描服务器码";
static char *verifyingText = "正在验证服务器配置...";
static char *chinaText = "国内版";
static char *worldText = "国际版";
static int scannerFd = -1;
static unsigned char keyChars[255] = {
    0, 0,  49, 50, 51, 52, 53, 54, 55, 56, 57, 48, 0, 0, 0, 0,  81, 87, 69, 82, 84, 89, 85, 73, 79, 80, 0, 0, 0,
    0, 65, 83, 68, 70, 71, 72, 74, 75, 76, 0,  0,  0, 0, 0, 90, 88, 67, 86, 66, 78, 77, 0,  0,  0,  0,  0, 0, 0,
    0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0,
    0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0,
    0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0,
    0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0,
    0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0,
    0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0,
    0, 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0, 0, 0, 0,  0,  0,  0,  0,  0,  0,  0};
static struct input_event scanEvent;
static char serialNumber[128];
static char serverCode[128];
static char scanned[128];
static int stopScan;
static volatile bool isScanning;
static pthread_t scanThread;
static bool isScanNew;
static lv_timer_t *timerScan;
static lv_timer_t *timerVerify;
static lv_timer_t *timerClose;
static lv_obj_t *panelPage;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelHint;
static int scanCount;
static lv_obj_t *labelSerialNumber;
static lv_obj_t *labelServer;
static unsigned char scannedLength;
static int scannerState;
static bool isSerialNumberValid;
static bool isServerValid;
static bool isVerifying;
static int serverLocation;
static int serverType;
static int verifyTime;
static int verifyRetries;

static void ClosePage(void);
static void VerifyServer(lv_timer_t *timer);
static void ForgetPage(void);

static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(label, base, align, x, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
}

static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, 220, 59);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(button, previous, LV_ALIGN_OUT_RIGHT_MID, -1, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT,
                                 LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_USER_1);
    return button;
}

static void AddScannedKey(struct input_event *event)
{
    if (event == NULL) {
        return;
    }
    if (event->type != EV_KEY || event->value != 0) {
        return;
    }
    if (event->code >= sizeof(keyChars)) {
        return;
    }
    if (keyChars[event->code] == 0) {
        return;
    }
    if (scannedLength > 126) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:197", "scan buffer overflow\n");
        scannedLength = 0;
        memset(scanned, 0, sizeof(scanned));
    } else {
        scanned[scannedLength++] = keyChars[event->code];
        scanned[scannedLength] = 0;
    }
}

static void *ReadScanner(void *arg)
{
    (void)arg;
    fd_set readable;
    isScanning = true;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:215", "scan gun thread start\n");
    scannerFd = open("/dev/input/by-id/usb_keyboard", O_RDONLY);
    if (scannerFd < 0) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:220", "open scanner failed: %s\n",
                 strerror(errno));
        isScanning = false;
        return NULL;
    }
    while (stopScan == 0) {
        FD_ZERO(&readable);
        FD_SET(scannerFd, &readable);
        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;
        int ready = select(scannerFd + 1, &readable, NULL, NULL, &timeout);
        if (stopScan != 0) {
            break;
        }
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:246", "select failed: %s\n", strerror(errno));
            break;
        }
        if (ready == 0) {
            continue;
        }
        if (!FD_ISSET(scannerFd, &readable)) {
            continue;
        }
        ssize_t got = read(scannerFd, &scanEvent, sizeof(scanEvent));
        if (got != sizeof(scanEvent)) {
            continue;
        }
        if (scanEvent.code == KEY_ENTER && scanEvent.value == 1) {
            if (scannedLength == 19) {
                memcpy(serialNumber, scanned, 19);
                serialNumber[19] = 0;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:270", "SN scanned: %s\n", serialNumber);
            } else if (scannedLength == 12) {
                memcpy(serverCode, scanned, 12);
                serverCode[12] = 0;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:277", "Server code scanned: %s\n",
                         serverCode);
            } else {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:282", "Unknown scan length: %d\n",
                         scannedLength);
            }
            memset(scanned, 0, sizeof(scanned));
            scannedLength = 0;
            isScanNew = true;
        } else {
            AddScannedKey(&scanEvent);
        }
    }
    if (scannerFd >= 0) {
        close(scannerFd);
        scannerFd = -1;
    }
    isScanning = false;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:303", "scan gun thread exit\n");
    return NULL;
}

static int StartScan(void)
{
    int result = 0;
    if (isScanning != 0) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:312", "scan thread already running\n");
        return 0;
    }
    stopScan = 0;
    memset(scanned, 0, 128);
    scannedLength = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:320", "scan gun pthread create\n");
    result = pthread_create(&scanThread, NULL, ReadScanner, NULL);
    if (result != 0) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:323",
                 "pthread create fail!!!,error: %s(errno: %d)\n", strerror(*__errno_location()), *__errno_location());
        return -1;
    }
    pthread_detach(scanThread);
    return 0;
}

static bool WriteProductionInfo(const char *number)
{
    struct json_object *params = json_object_new_object();
    if (params != NULL) {
        json_object_object_add(params, "productionSn", json_object_new_string(number));
        json_object_to_file_ext(FileManagerGetMachineProductionInfoPath(), params, 0);
        json_object_put(params);
    }
    return 0;
}

static int SaveSerialNumber(const char *number)
{
    int ret = 0;
    char output[64] = {0};
    char cmd[256] = {0};
    snprintf(cmd, sizeof(cmd), FileManagerGetClearMachineSnCmd(), number);
    if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:353", "set screen value fail !!\n");
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
    if (root != NULL) {
        struct json_object *productionSn = json_object_object_get(root, "productionSn");
        if (productionSn != NULL) {
            json_object_set_string(productionSn, number);
        } else {
            json_object_object_add(root, "productionSn", json_object_new_string(number));
        }
        json_object_to_file_ext(FileManagerGetMachineProductionInfoPath(), root, 0);
    } else {
        WriteProductionInfo(number);
    }
    if (root != NULL) {
        json_object_put(root);
    }
    system("sync");
    return ret;
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:395", "return button clicked\n");
        ClosePage();
    }
}

static bool ReadServerCode(const char *code)
{
    if (code == NULL || strlen(code) != 12) {
        return false;
    }
    for (int i = 0; i < 12; i++) {
        if (!isalnum(code[i])) {
            return false;
        }
    }
    char location[3] = {code[4], code[5], 0};
    if (strcmp(location, "01") == 0) {
        serverLocation = 1;
    } else if (strcmp(location, "02") == 0) {
        serverLocation = 2;
    } else {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:423", "Invalid server location code: %s\n",
                 location);
        return false;
    }
    char config[3] = {code[6], code[7], 0};
    if (strcmp(config, "01") == 0) {
        serverType = 1;
        return true;
    }
    logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:432", "Invalid server config code: %s\n", config);
    return false;
}

static void CloseTimer(lv_timer_t *timer)
{
    (void)timer;
    timerClose = NULL;
    ClosePage();
}

static void CloseSoon(void)
{
    if (timerClose == NULL) {
        timerClose = lv_timer_create(CloseTimer, 1000, NULL);
        lv_timer_set_repeat_count(timerClose, 1);
    }
}

static void ClosePage(void)
{
    stopScan = 1;
    int tries = 20;
    while (isScanning && tries-- > 0) {
        usleep(10000);
    }
    if (scannerFd >= 0) {
        close(scannerFd);
        scannerFd = -1;
    }
    if (timerScan != NULL) {
        lv_timer_del(timerScan);
        timerScan = NULL;
    }
    if (timerVerify != NULL) {
        lv_timer_del(timerVerify);
        timerVerify = NULL;
    }
    if (timerClose != NULL) {
        lv_timer_del(timerClose);
        timerClose = NULL;
    }
    if (panelPage != NULL) {
        lv_obj_del_async(panelPage);
        panelPage = NULL;
    }
    isSerialNumberValid = 0;
    isServerValid = 0;
    isVerifying = 0;
    serverLocation = 0;
    serverType = 0;
    verifyTime = 0;
    verifyRetries = 0;
    memset(serialNumber, 0, 128);
    memset(serverCode, 0, 128);
    memset(scanned, 0, 128);
    scannedLength = 0;
    isScanNew = 0;
    ForgetPage();
}

static void StartVerify(void)
{
    if (isVerifying) {
        return;
    }
    isVerifying = 1;
    verifyTime = 0;
    verifyRetries = 0;
    ShowMsgbox(verifyingText, NULL, 3000, lv_scr_act());
    SetServer(serverLocation);
    timerVerify = lv_timer_create(VerifyServer, 2000, NULL);
}

static void VerifyServer(lv_timer_t *timer)
{
    int serverOpt = GetConfig().serverOpt;
    int serverLocal = GetConfig().serverLocal;
    int serverConfig = GetConfig().serverConfig;
    int deploySetting = GetConfig().deploySetting;
    bool isValid = 0;
    if (serverOpt == 2) {
        if (serverLocation == 1 && serverLocal == 1 && serverConfig == 1) {
            isValid = 1;
        } else if (serverLocation == 2 && serverLocal == 2 && serverConfig == 1) {
            isValid = 1;
        }
    }
    if (isValid) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:556", "Server config validation success\n");
        isVerifying = 0;
        lv_timer_del(timer);
        timerVerify = NULL;
        if (WriteServerKeybox(&serverOpt, &deploySetting, &serverLocal, &serverConfig) > 0) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:563",
                     "Server config saved to Keybox successfully\n");
        } else {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:565",
                     "Failed to save server config to Keybox\n");
        }
        ShowMsgbox("SN与服务器绑定成功", NULL, 3000, lv_scr_act());
        CloseSoon();
    } else {
        verifyTime += 2000;
        if (verifyTime >= 2000) {
            if (verifyRetries <= 1) {
                verifyTime = 0;
                verifyRetries++;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:585", "Validation retry %d/%d\n",
                         verifyRetries, 3);
                SetServer(serverLocation);
            } else {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:591",
                         "Validation failed after %d retries\n", 3);
                isVerifying = 0;
                lv_timer_del(timer);
                timerVerify = NULL;
                ShowMsgbox("SN与服务器绑定失败", NULL, 3000, lv_scr_act());
                CloseSoon();
            }
        }
    }
}

bool ScanGunIsSerialNumber(const char *text)
{
    if (text == NULL) {
        return false;
    }
    if (strlen(text) != 19) {
        return false;
    }
    if (!isupper(text[16])) {
        return false;
    }
    if (!isupper(text[17])) {
        return false;
    }
    if (!isupper(text[18])) {
        return false;
    }
    if (text[15] < 'A' || text[15] > 'L') {
        return false;
    }
    if (!isdigit(text[14])) {
        return false;
    }
    if (!isdigit(text[13])) {
        return false;
    }
    if (!isdigit(text[11])) {
        return false;
    }
    return true;
}

static void ShowScan(lv_timer_t *timer)
{
    (void)timer;
    char saved[256] = {0};
    if (isScanNew) {
        isScanNew = false;
        if (strlen(serialNumber) == 19) {
            if ((serialNumber[16] > 'Z' && serialNumber[16] < 'A') ||
                (serialNumber[17] > 'Z' && serialNumber[17] < 'A') ||
                (serialNumber[18] > 'Z' && serialNumber[18] < 'A') ||
                (serialNumber[15] > 'L' && serialNumber[15] < 'A') ||
                (serialNumber[14] > '9' && serialNumber[14] < '0') ||
                (serialNumber[13] > '9' && serialNumber[13] < '0') ||
                (serialNumber[11] > '9' && serialNumber[11] < '0')) {
                ShowMsgbox("二维码错误", NULL, 2000, lv_scr_act());
                memset(serialNumber, 0, sizeof(serialNumber));
                return;
            }
            SaveSerialNumber(serialNumber);
            struct json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
            if (root != NULL) {
                struct json_object *productionSn = json_object_object_get(root, "productionSn");
                if (productionSn != NULL) {
                    const char *text = json_object_get_string(productionSn);
                    int length = json_object_get_string_len(productionSn);
                    if (length > 19) {
                        ShowMsgbox("二维码错误", NULL, 2000, lv_scr_act());
                        json_object_put(root);
                        return;
                    }
                    memcpy(saved, text, length);
                }
                json_object_put(root);
            }
            if (labelSerialNumber != NULL) {
                lv_label_set_text_fmt(labelSerialNumber, "SN: %s", saved);
            }
            isSerialNumberValid = true;
            memset(serialNumber, 0, sizeof(serialNumber));
            if (isSerialNumberValid && isServerValid && !isVerifying) {
                StartVerify();
                return;
            }
        }
        if (!isSerialNumberValid) {
            memset(serverCode, 0, sizeof(serverCode));
        } else if (strlen(serverCode) == 12) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:709", "Server code scanned: %s\n",
                     serverCode);
            if (!ReadServerCode(serverCode)) {
                ShowMsgbox(codeErrorText, NULL, 2000, lv_scr_act());
                isServerValid = false;
                lv_label_set_text_fmt(labelServer, "服务器: %s", scanCodeText);
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:719",
                         "Server code validation passed: location=%s, type=%s\n", serverLocation == 1 ? "CN" : "COM",
                         serverType == 1 ? "Official" : "Test");
                isServerValid = true;
                if (labelServer != NULL) {
                    lv_label_set_text_fmt(labelServer, "服务器: %s", serverLocation == 1 ? chinaText : worldText);
                }
            }
            memset(serverCode, 0, sizeof(serverCode));
            if (isSerialNumberValid && isServerValid && !isVerifying) {
                StartVerify();
            }
        }
    }
    if (GetDeviceState().scannerPlugged != scannerState) {
        scannerState = GetDeviceState().scannerPlugged;
        if (scannerState == 0) {
            ShowMsgbox("未检测到扫码枪", NULL, 1000, lv_scr_act());
            stopScan = 1;
            return;
        }
        ShowMsgbox("扫码枪已插入", NULL, 1000, lv_scr_act());
        StartScan();
    }
}

static void ShowServer(void)
{
    int serverOpt = GetConfig().serverOpt;
    int serverConfig = GetConfig().serverConfig;
    if (ReadServerKeybox(&serverOpt, NULL, NULL, NULL) > 0 && serverOpt == 2) {
        int unknownServerLocal = GetConfig().serverLocal;
        serverConfig = GetConfig().serverConfig;
        if (serverConfig == 1) {
            switch (unknownServerLocal) {
            case 1:
                serverLocation = 1;
                serverType = 1;
                isServerValid = 1;
                break;
            case 2:
                serverLocation = 2;
                serverType = 1;
                isServerValid = 1;
                break;
            default:
                isServerValid = 0;
                logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:788", "Unknown server_local: %d\n",
                         unknownServerLocal);
                break;
            }
        }
    } else {
        isServerValid = 0;
        serverLocation = 0;
        serverType = 0;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:800",
                 "Failed to load config from Keybox, server_valid=false\n");
    }
    if (isServerValid && serverLocation != 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:806", "Displaying loaded server location: %s\n",
                 serverLocation == 1 ? "CN" : "COM");
        lv_label_set_text_fmt(labelServer, "服务器: %s", serverLocation == 1 ? chinaText : worldText);
    } else {
        lv_label_set_text_fmt(labelServer, "服务器: %s", scanCodeText);
    }
}

void ui_machine_scan_gun_init(lv_obj_t *parent)
{
    (void)parent;
    const char *number = NULL;
    char text[64] = {0};
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:818", "ui_machine_scan_gun_sn_screen_init\n");
    if (panelPage != NULL) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:822", "scan gun ui already exist!!\n");
        return;
    }
    memset(serialNumber, 0, 128);
    memset(serverCode, 0, 128);
    memset(scanned, 0, 128);
    scannedLength = 0;
    isScanNew = 0;
    isSerialNumberValid = 0;
    isServerValid = 0;
    isVerifying = 0;
    serverLocation = 0;
    serverType = 0;
    verifyTime = 0;
    verifyRetries = 0;
    scannerState = GetDeviceState().scannerPlugged;
    struct json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
    if (root != NULL) {
        struct json_object *productionSn = json_object_object_get(root, "productionSn");
        if (productionSn != NULL) {
            number = json_object_get_string(productionSn);
            int length = json_object_get_string_len(productionSn);
            if (length > 0 && (unsigned int)length <= 63) {
                memcpy(text, number, length);
                text[length] = 0;
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:857", "read sn number: %s\n", text);
        } else {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:859", "key [productionSn] no exist!!\n");
        }
    } else {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_MachineScanGunSnNum.c:862", "productionInfo file no exist!!\n");
    }
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBar = lv_obj_create(panelPage);
    lv_obj_set_size(panelBar, 800, 59);
    lv_obj_set_pos(panelBar, 0, 11);
    lv_obj_add_flag(panelBar, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBar, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBar, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelBar);
    lv_obj_set_size(buttonBack, 80, 59);
    lv_obj_align(buttonBack, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonBack, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonBack, &ui_img_shared_13x26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonBack, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonTab = CreateTab(panelBar, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "SN号及服务器录入", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                             buttonTab, 0, 0);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    int w2 = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, w2, 2);
    lv_obj_set_pos(panelLine, 796 - w2 + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelHint = CreateTestLabel(panelPage, "请使用扫码枪进行SN录入与服务器绑定", lv_font32.font, lv_color_white(), 2,
                                panelPage, 0, 132);
    labelSerialNumber = CreateTestLabel(panelPage, " ", lv_font32.font, lv_color_white(), 9, panelPage, 0, 66);
    lv_obj_set_size(labelSerialNumber, 800, 50);
    lv_obj_align(labelSerialNumber, LV_ALIGN_CENTER, 0, 66);
    lv_label_set_text_fmt(labelSerialNumber, "SN: %s", text);
    labelServer = CreateTestLabel(panelPage, " ", lv_font32.font, lv_color_white(), 7, panelPage, 0, 0);
    lv_obj_set_size(labelServer, 800, 50);
    lv_obj_set_align(labelServer, LV_ALIGN_CENTER);
    lv_obj_set_x(labelServer, 0);
    ShowServer();
    isServerValid = 0;
    timerScan = lv_timer_create(ShowScan, 200, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
    if (root != NULL) {
        json_object_put(root);
    }
    if (GetDeviceState().scannerPlugged == 0) {
        ShowMsgbox("未检测到扫码枪", NULL, 1000, lv_scr_act());
        return;
    }
    StartScan();
}

static void ForgetPage(void)
{
    panelPage = NULL;
    panelBar = NULL;
    buttonBack = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    panelLine = NULL;
    labelHint = NULL;
    scanCount = 0;
    labelSerialNumber = NULL;
}
