/* Between the message queue and the pages: takes each piece of news apart and calls the function that shows it:
 * display-server 1.1.8.0's custom/commu_thread.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef COMMU_THREAD_H
#define COMMU_THREAD_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* What GetPrinter asks for and ShowPrinterState shows; the names are those of stock's log. */
enum {
    UI_GET_DEV_GCODE_FILE_PATH = 1,
    UI_GET_DEV_AXIS_RECOUP_DATA,
    UI_GET_CUR_HOTEND_BED_TEMP,
    UI_GET_CUR_NOZZLE_XYZ_LOCAL,
    UI_GET_PLA_ABS_WARM_UP_TEMP,
    UI_GET_DEVICE_CONFIG_STATE,
    UI_GET_CURRENT_WIFI_INFO,
    UI_GET_AUTO_LEVELING_DATA = 9,
    UI_GET_DEV_SPORTS_PARAMETER,
    UI_GET_ORGIN_OFFSET_DATA,
    UI_GET_AUTO_PID_PARA = 13,
    UI_GET_TEMP_PID_PARA,
    UI_GET_CURRENT_PRINT_STATE,
    UI_GET_PRINT_DOUBLE_SPEED,
    UI_GET_CURRENT_LANGUAGE,
    UI_GET_HOT_BED_SIZE,
    UI_GET_REPEAT_PRINT_TIMES,
    UI_GET_DEVICE_ALL_INFO,
    UI_GET_CXY_BINDING_QRCODE,
    UI_GET_PRINT_FLOW_PARA,
    UI_GET_HOME_AXES_STATE,
    UI_GET_DEVICE_UPGRADE_INFO = 26,
    UI_GET_DEVICE_STATE_PUSH,
    UI_GET_CAMERA_PARAMETERS = 29,
    UI_GET_POWER_LOSS_PARA,
    UI_GET_AI_CONTROL_PARA,
    UI_GET_XYZ_AXIS_RANGE = 33,
    UI_GET_MATERIAL_BOX_CONFIG = 38,
};
typedef uint8_t GetItem;

/* What SetPrinter orders and ShowPrinterResult answers. */
enum {
    UI_SET_START_PRINT_FILE = 1,
    UI_SET_DEV_AXIS_RECOUP_DATA,
    UI_SET_HEATING_TARGET_TEMP,
    UI_SET_CONTROL_AXIS_MOVE,
    UI_SET_WARM_UP_TEMP_PARA,
    UI_SET_DEVICE_CONFIG_STATE,
    UI_SET_WIFI_OPERATE,
    UI_SET_IN_AND_OUT_MATERIAL,
    UI_SET_LEVELING_CONTROL,
    UI_SET_DEV_SPORTS_PARAMETER,
    UI_SET_ORGIN_OFFSET_DATA,
    UI_SET_START_WARM_UP_TEMP,
    UI_SET_AUTO_PID_PARA,
    UI_SET_TEMP_PID_PARA,
    UI_SET_PRINT_CONTROL,
    UI_SET_PRINT_DOUBLE_SPEED,
    UI_SET_SYSTEM_LANGUAGE,
    UI_SET_HOT_BED_SIZE,       /* this name and the next are ours: no log line has them */
    UI_SET_REPEAT_PRINT_TIMES,
    UI_SET_PRINT_FLOW_PARA = 22,
    UI_SET_ERRORCODE_HANDLE = 24,
    UI_SET_RESTART_KLIPPER,
    UI_SET_START_DEVICE_UPGRADE,
    UI_SET_DEVICE_STATE_PUSH,
    UI_SET_USER_EXPORT_LOG,
    UI_SET_CAMERA_PARAMETERS,
    UI_SET_POWER_LOSS_PARA,
    UI_SET_AI_CONTROL_PARA,
    UI_SET_KLIPPER_CONSOLE_CMD,
    UI_SET_MATERIAL_BOX_CONFIG = 38,
    UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL,
    UI_SET_MULTI_COLOR_COX_MATCH_CMD,
    UI_SET_REFRESH_RFID,
};
typedef uint8_t SetItem;

extern char printSpeedText[4];     /* 0x12e3024: percent */
extern char filamentSensorState;   /* 0x137a613: '1' filament is there, '4' none */
extern char bedTargetText[4];      /* 0x2079138 */
extern char bedTempText[4];        /* 0x20791bc */
extern char wiredIp[16];           /* 0x20791e4 */
extern char wiredState;            /* 0x2079270: '1' connected */
extern char wiredDns[17];          /* 0x2079280 */
extern char wifiIp[16];            /* 0x2079298 */
extern char firmwareVersion[21];   /* 0x20792cc */
extern char nozzleTempText[4];     /* 0x2079308 */
extern char positionZText[8];      /* 0x2079328 */
extern int pidPercent;             /* 0x2079330: of the heater test */
extern char wiredGateway[17];      /* 0x2079428 */
extern char printTimeText[21];     /* 0x2079498: seconds */
extern char wifiState;             /* 0x20794b4: '1' connected */
extern unsigned int currentLanguage;/* 0x20794c4 */
extern char wiredSubnetMask[17];   /* 0x20794d0 */
extern char nozzleTargetText[4];   /* 0x20794e4 */
extern int startPixel;             /* 0x207926c */
extern bool filesShown;            /* 0x2079305 */
extern int endPixel;               /* 0x2079384: of a file entry's picture */

void RefreshPrinterItem(unsigned char value);                      /* 0x3459c: nothing calls it */
void PlayTouchTone(unsigned char tone);                            /* 0x345c8: 1 at a touch, 2 the second sound */
void GetPrinterItem(GetItem item, size_t length, const char *data); /* 0x345f4: passes on to ServerMessage.c */
/* the state changed: an item of GetPrinter with its text */
void ShowPrinterState(int item, unsigned int length, char *text); /* 0x34658 */
void SetPrinterItem(SetItem item, size_t length, const char *data); /* 0x3dd08: passes on to ServerMessage.c */
/* result of a command: an item of SetPrinter */
void ShowPrinterResult(int item, unsigned int length, char *text); /* 0x3dd44 */

#endif
