/* master-server 1.1.8.0's Base/SaveFile/SaveFile.c: every file the program keeps, the calls by stock entry. Names are ours: stock is
 * stripped. GPLv3. */
#ifndef SAVEFILE_H
#define SAVEFILE_H

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <time.h>

#include "ShareState.h"
#include "SystemServer.pb-c.h"

/* The versions in SystemConfigProto's order (UpgradeManager.c 0x1193b0 reads +0x00/+0x44 for the system image,
 * +0x24/+0x64 for the second image class; 0x11ad84 saves +0x00 as "sysVersion"). */
typedef struct SystemConfig {
    char sysVersion[0x20];
    int appVersion;
    char fwVersion[0x20];
    char hwVersion[0x20];
    char hw1Version[0x20];
    char stVersion[0x20]; /* key "st_version"; compared with "1" (UpgradeManager.c 0x1178d8) */
    char website[0x100];
    int model; /* SaveFileGetDeviceModelId(modelStr) */
    char modelStr[0x20];
    int bedLength;
    int bedWidth;
    int bedHeight; /* key "bed_hight" */
    char dn[0x20]; /* key "device_sn"; the records' "dn" (DataTracking.c) */
    char deviceMac[0x20];
    int swapWay;
    int deploySetting;
    int customer;
    int language;
    int soundSize;
    int soundSw;
    int soundEffect; /* key "sounde_ffect" */
    int lightSw;
    int lightValue;
    int wifiSw;
    int themeMode;
    int selfTestSw;
    int screensaver; /* 0 makes UpgradeManager.c 0x11bc68 store 120 */
    int screenValue;
    int uiDirection;
    int fullScreen;
    int autoPowerOff;
    int zDirection;
    unsigned int totalTime;
    int enableSelfTest;
    char timeZone[0x20];
    int serverConfig;
    int upgradeRemind;
    int serverLocal;
    unsigned int serverOpt; /* proto server_opt, converted and stored without a log */
    int agreePrivacy;
    int crealityNum; /* proto creality_num, stored without a log */
    char hostName[0x40];
    int dataCollect;
    char deviceName[0x40];
    unsigned int totalMaterial;
    int smartLightSw;
    int hotbedWaitSw;
    int darkUpgradeSw;
    int firstBootTracked;
    int factoryTestType; /* new in 1.1.8.0 */
} SystemConfig;

static_assert(offsetof(SystemConfig, stVersion) == 0x84, "stock offset");
static_assert(offsetof(SystemConfig, model) == 0x1a4, "stock offset");
static_assert(offsetof(SystemConfig, modelStr) == 0x1a8, "stock offset");
static_assert(offsetof(SystemConfig, bedLength) == 0x1c8, "stock offset");
static_assert(offsetof(SystemConfig, dn) == 0x1d4, "stock offset");
static_assert(offsetof(SystemConfig, deviceMac) == 0x1f4, "stock offset");
static_assert(offsetof(SystemConfig, swapWay) == 0x214, "stock offset");
static_assert(offsetof(SystemConfig, deploySetting) == 0x218, "stock offset");
static_assert(offsetof(SystemConfig, lightValue) == 0x234, "stock offset");
static_assert(offsetof(SystemConfig, screensaver) == 0x244, "stock offset");
static_assert(offsetof(SystemConfig, zDirection) == 0x258, "stock offset");
static_assert(offsetof(SystemConfig, timeZone) == 0x264, "stock offset");
static_assert(offsetof(SystemConfig, serverConfig) == 0x284, "stock offset");
static_assert(offsetof(SystemConfig, serverLocal) == 0x28c, "stock offset");
static_assert(offsetof(SystemConfig, agreePrivacy) == 0x294, "stock offset");
static_assert(offsetof(SystemConfig, hostName) == 0x29c, "stock offset");
static_assert(offsetof(SystemConfig, dataCollect) == 0x2dc, "stock offset");
static_assert(offsetof(SystemConfig, deviceName) == 0x2e0, "stock offset");
static_assert(offsetof(SystemConfig, totalMaterial) == 0x320, "stock offset");
static_assert(offsetof(SystemConfig, firstBootTracked) == 0x330, "stock offset");
static_assert(offsetof(SystemConfig, factoryTestType) == 0x334, "stock offset");
static_assert(sizeof(SystemConfig) == 0x338, "stock size: the getter's memcpy, 0x31170 (0x334 at 0x31100)");

struct json_object;

/* When a camera counts as broken (AppPrint.c): gone and back exceptionCount times, each time within droppedTime. */
typedef struct CamDetectConfig {
    int onlineTime; /* s it has to stay for the count to start again */
    int droppedTime;
    int exceptionCount;
} CamDetectConfig;

/* UpdateMaterialBoxConfig's argument as stock reads it (its caller, Controller.c 0xedbac, is not in the tree): a
 * has/value pair per box-config flag after 12 bytes it does not read. */
typedef struct MaterialBoxConfigUpdate {
    unsigned char opaque00[0xc];
    int hasFilamentDetect;
    int filamentDetect;
    int hasFilamentCheckOnStart;
    int filamentCheckOnStart;
    int hasFilamentCapacityUpdate;
    int filamentCapacityUpdate;
    int hasFilamentAutoRefill;
    int filamentAutoRefill;
} MaterialBoxConfigUpdate;

/* Files */
void SaveFileLogJsonKeys(const char *name, struct json_object *obj);               /* 0x2bf68 */
void SaveFileLogFileContent(const char *name, const char *path);                   /* 0x2c198 */
int SaveFileAtomicWrite(const char *path, const char *data, size_t len);           /* 0x2c460: <path>.tmp, rename */
int SaveFileAtomicWriteJson(const char *path, struct json_object *obj, int flags); /* 0x2c934 */

/* Start and reset */
int SaveFileInit(void);         /* 0x3d380: locks, work dirs, every loader, the init flag */
bool SaveFileIsInitDone(void);  /* 0x2c9bc: the byte 0x23ff08 */
void SaveFileSetInitDone(void); /* 0x2c9e0 */
int SaveFileReset(void);        /* 0x3d5d4: removes the three config files */
int SaveFileFreePrefer(void);   /* 0x3d8a8: drops the preferences JSON */

/* The printer's own settings */
int SaveFileGetDeviceModelId(const char *model); /* 0x2ca08: exit(1) for an unknown model */
int SaveFileSaveUserData(void);                  /* 0x2de8c: the three totals, encrypted; 1, or 0 */
int SaveFileLoadUserData(void);                  /* 0x2dffc: encrypted or plain file, then a save; 1 */
int SaveFileCheckServerConfig(int *serverConfig, int *serverLocal); /* 0x2e1a0: nothing calls it */
int SaveFileSaveSystemVersion(void);                                /* 0x2e2b4: 1, or 0 */
int SaveFileLoadSystemVersion(void);                                /* 0x2e4c0: file or commands, then a save; 0 */
int SaveFileSaveSystemConfig(void);                                 /* 0x2e94c: 1, or 0 when the write fails */
int SaveFileLoadSystemConfig(void);                                 /* 0x2f844: 1 */
void SaveFileNotifySystemConfig(void);                              /* 0x30f4c: frame 5001 to five managers */
SystemConfig SaveFileGetSystemConfig(void);                         /* 0x31120: a copy, under the read lock */
int SaveFileSetFirstBootTracked(void);                              /* 0x31188 */
bool SaveFileIsValidHostName(const char *name);                     /* 0x311c8 */
int SaveFileUpdateSystemConfig(SystemConfigProto *config);          /* 0x31240: stores the fields whose has_ is set */
int SaveFileReadServerConfigFromKeybox(int *serverOpt, int *deploySetting, int *serverLocal, int *serverConfig,
                                       unsigned int mask); /* 0x34914: values read */
int SaveFileUpdateServerConfig(void);                      /* 0x34cbc: the keybox's values into the settings */

/* The user's choices, one JSON file: materials, PID temperatures, time lapse, power loss, camera checks. A Set stores
 * the fields whose has_ is set; a Get without ids gives all, and the caller frees the list. */
int SaveFileReadUserPrintRefer(void);                                                      /* 0x33bf8 */
int SaveFileSetMaterialPrefer(MaterialPrefer *prefer);                                     /* 0x350a0 */
int SaveFileGetMaterialPrefer(MaterialPreferList *request, MaterialPreferList *list);      /* 0x3545c */
int SaveFileFreeMaterialPrefer(MaterialPreferList *list);                                  /* 0x357dc */
int SaveFileSetAutoPidPrefer(TempAutoPidPrefer *prefer);                                   /* 0x35aa4 */
int SaveFileGetAutoPidPrefer(TempAutoPidPreferList *request, TempAutoPidPreferList *list); /* 0x35d08 */
int SaveFileFreeAutoPidPrefer(TempAutoPidPreferList *list);                                /* 0x36088 */
int SaveFileSetDelayImagePrefer(DelayImagePrefer *prefer);                                 /* 0x362b0 */
int SaveFileGetDelayImagePrefer(DelayImagePrefer *prefer);                                 /* 0x364d0 */
int SaveFileSetPowerLossPrefer(PowerLossPrefer *prefer);                                   /* 0x36828 */
int SaveFileGetPowerLossPrefer(PowerLossPrefer *prefer);                                   /* 0x368d8 */
int SaveFileSetAiControlPrefer(AiControlPrefer *ai);                                       /* 0x36ad0 */
int SaveFileGetAiControlPrefer(AiControlPrefer *ai);                                       /* 0x37648 */

/* What was printed: at most 50 records, the newest first; the pictures of older ones are deleted. */
int SaveFileAddHistory(HistoryRecord record, char update);  /* 0x38210: update changes the newest one */
int SaveFileGetHistoryRecords(HistoryRecordList *records);  /* 0x386f8 */
int SaveFileFreeHistoryRecords(HistoryRecordList *records); /* 0x38dac */
int SaveFileAddDelayImage(DelayImageInfo info);             /* 0x39258 */
int SaveFileGetDelayImageInfo(DelayImageInfoList *images);  /* 0x39780: nothing calls it */
int SaveFileModifyDelayImageInfo(int cmd, const char *file, const char *printId,
                                 const char *param); /* 0x3a2b8: 1 print id, 2 name, 3 delete, 4 upload state */

/* Faults, at most 500 */
int SaveFileAddFault(DeviceStateFault fault); /* 0x3a7ec */
int SaveFileMarkFaultsProcessed(void);        /* 0x3ac30: "isProcessed" true in every saved fault */

/* The machine */
int SaveFileGetCameraModel(int camera, char *model, int size); /* 0x3b5b8: always the main camera's; 0, or -1 */
int SaveFileUpdateCamDetectConfig(char *model);                /* 0x3b730 */
CamDetectConfig SaveFileGetCamDetectConfig(char *model);       /* 0x3b8dc: zeros for an unknown model */
double SaveFileGetZPos(void);                                  /* 0x3bcc4: the bed's height at the end, or 0 */
int SaveFileSetZPos(double height);                            /* 0x3bd44: only when the file is there */

/* CFS: the material in each slot and the box switches */
void SaveFileParseBoxMaterial(BoxMaterial *material, struct json_object *obj);  /* 0x3bdec */
void SaveFileRackMaterialToJson(struct json_object *obj);                       /* 0x3c514 */
void SaveFileBoxMaterialToJson(struct json_object *obj, BoxMaterial *material); /* 0x3c638 */
int SaveFileSaveMaterialModifyInfo(void);  /* 0x3c6e0: the boxes and the rack to the modify-info file; 0 */
int SaveFileCheckMaterialDatabase(void);   /* 0x3ca74: 1 database whole, 0 default copied over it, -1 none */
void SaveFileLoadMaterialModifyInfo(void); /* 0x3ccf0: into UpdataPara, the file written first if missing */
void SaveFileLoadMaterialBoxConfig(void);  /* 0x3d8f4 */
int UpdateMaterialBoxConfig(const MaterialBoxConfigUpdate *config); /* 0x3dcb8, stock's name; 0 or -1 */

#endif
