/* master-server 1.1.8.0's Base/ShareState/ShareState.c: the calls other parts use, and the shared display parameters
 * they move (0x236f70, 0x5408 bytes, rwlock 0x23c378). Entries and addresses are 1.1.7.0's. Names follow stock's log
 * texts and klippy's keys; opaqueNNN are bytes that no code of the program uses. GPLv3. */
#ifndef SHARESTATE_H
#define SHARESTATE_H

#include <assert.h>
#include <stdalign.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct GcodeMacroList {
    unsigned int size;
    char name[200][64];
} GcodeMacroList;

/* A material slot of the boxes and the rack, named from SaveFile.c's JSON keys (1.1.8.0 0x3bdec, 0x3c364, 0x3c638). */
typedef struct BoxMaterial {
    char materialId[6]; /* "A" to "D" */
    char selected;      /* 1: this filament is loaded */
    unsigned int editStatus;
    char filamentId[0xc];
    char name[0x68];
    char materialType[0x20];
    char brand[0x68];
    char color[0x10];
    char pressure[0x10];
    char maxVSpeed[0x10];
    unsigned int minTemp;
    unsigned int maxTemp;
    unsigned int rfidFlag; /* key "rfid" */
    char remainLen[6]; /* the loader clears 6 bytes */
    unsigned char isMatched; /* MultiColorControl.c: a colour of the file has this slot */
} BoxMaterial;

static_assert(offsetof(BoxMaterial, editStatus) == 0x8, "stock offset");
static_assert(offsetof(BoxMaterial, filamentId) == 0xc, "stock offset");
static_assert(offsetof(BoxMaterial, name) == 0x18, "stock offset");
static_assert(offsetof(BoxMaterial, materialType) == 0x80, "stock offset");
static_assert(offsetof(BoxMaterial, brand) == 0xa0, "stock offset");
static_assert(offsetof(BoxMaterial, color) == 0x108, "stock offset");
static_assert(offsetof(BoxMaterial, pressure) == 0x118, "stock offset");
static_assert(offsetof(BoxMaterial, maxVSpeed) == 0x128, "stock offset");
static_assert(offsetof(BoxMaterial, minTemp) == 0x138, "stock offset");
static_assert(offsetof(BoxMaterial, maxTemp) == 0x13c, "stock offset");
static_assert(offsetof(BoxMaterial, rfidFlag) == 0x140, "stock offset");
static_assert(offsetof(BoxMaterial, remainLen) == 0x144, "stock offset");
static_assert(sizeof(BoxMaterial) == 0x14c, "stock size");

typedef struct ShareMaterialBox {
    unsigned short boxId;
    BoxMaterial material[4];
    char state[12]; /* "connect", "disconnect"; anything else is saved as "None" */
} ShareMaterialBox;

static_assert(offsetof(ShareMaterialBox, material) == 0x4, "stock offset");
static_assert(offsetof(ShareMaterialBox, state) == 0x534, "stock offset");
static_assert(sizeof(ShareMaterialBox) == 0x540, "stock size");

typedef struct MaterialRack {
    unsigned char opaque000[1];
    unsigned char attach;
    bool selected;
    BoxMaterial info;
} MaterialRack;

static_assert(offsetof(MaterialRack, attach) == 0x1, "stock offset");
static_assert(offsetof(MaterialRack, selected) == 0x2, "stock offset");
static_assert(offsetof(MaterialRack, info) == 0x4, "stock offset");
static_assert(sizeof(MaterialRack) == 0x150, "stock size");

typedef struct ShareMaterialBoxConfig {
    unsigned char filamentDetect;
    unsigned char filamentCheckOnStart;
    unsigned char filamentCapacityUpdate;
    unsigned char filamentAutoRefill;
} ShareMaterialBoxConfig;

/* The parts of UpdataPara that AppModeSdPrint.c 0x93b74 copies whole. */
typedef struct PrtouchV3 {
    int heatingTime[256];
    bool elevated_chamber_temp;
    double need_steady_regional;
} PrtouchV3;

typedef struct ProductParam { /* klippy's gcode_macro product_param */
    int bedSizeX;
    int bedSizeY;
    int bedSizeZ;
    int nozzleTemp;
    int bedTemp;
    int chamberTemp;
} ProductParam;

typedef struct ShareStateAxes {
    int x;
    int y;
    int z;
    int e;
} ShareStateAxes;

typedef struct PidPara { /* hundredths on the old serial printer, thousandths from klippy */
    int p;
    int i;
    int d;
} PidPara;

typedef struct LevelPoints {
    int count;
    int value[100];
} LevelPoints;

typedef struct UpdataPara {
    unsigned char powerLossSwitch;
    unsigned char filamentSensorEnabled;
    PidPara hotendPid;
    PidPara bedPid;
    unsigned int chamberMaxTemp;
    unsigned int extruderMaxTemp;
    unsigned int bedMaxTemp;
    LevelPoints levelPoints;
    GcodeMacroList gcodeMacro;
    ShareStateAxes homingOrigin;
    ShareStateAxes axisOffset; /* z also from klippy's probe z_offset */
    ShareStateAxes stepValue;
    ShareStateAxes axisMaxAccel;
    ShareStateAxes axisMaxSpeed;
    ShareStateAxes axisMaxJerk;
    int levelPointsX;
    int levelPointsY;
    unsigned char opaque3428[0x3430 - 0x3428];
    double lastZResult;
    unsigned int maxVelocity;
    unsigned int maxAccel;
    unsigned int squareCornerVelocity;
    unsigned int maxAccelToDecel;
    unsigned int pressureAdvance;
    unsigned int smoothTime;
    int fanFeedback;
    int stepperXMax;
    int stepperYMax;
    int stepperZMax;
    unsigned char opaque3460[4];
    int stepperXMin;
    int stepperYMin;
    int stepperZMin;
    unsigned char opaque3470[4];
    char bedMesh[0x3874 - 0x3474]; /* JSON text; DataTracking.c's key706 takes its "probed_matrix" */
    char prtouchVersion[12];
    PrtouchV3 prtouchV3;
    ShareMaterialBox materialBox[4];
    MaterialRack rackMaterial;
    ShareMaterialBoxConfig materialBoxConfig; /* copied whole by SaveFile.c 0x3db80 */
    char colorToMaterial[0x100]; /* "manualTcmd colorToMaterial = %s" (AppModeSdPrint.c:195); cleared at SD print exit */
    union {
        struct {
            int bedSizeX;
            int bedSizeY;
            int bedSizeZ;
            int nozzleTemp;
            int bedTemp;
            int chamberTemp;
        };
        ProductParam productParam;
    };
    int nozzleDiameter;
    struct {
        float check_cut_pos_x_max;
        float check_cut_pos_x_min;
    } box;
} UpdataPara;

static_assert(offsetof(UpdataPara, chamberMaxTemp) == 0x1c, "stock offset");
static_assert(offsetof(UpdataPara, filamentSensorEnabled) == 0x1, "stock offset");
static_assert(offsetof(UpdataPara, homingOrigin) == 0x33c0, "stock offset");
static_assert(offsetof(UpdataPara, lastZResult) == 0x3430, "stock offset");
static_assert(offsetof(UpdataPara, maxVelocity) == 0x3438, "stock offset");
static_assert(offsetof(UpdataPara, maxAccelToDecel) == 0x3444, "stock offset");
static_assert(offsetof(UpdataPara, pressureAdvance) == 0x3448, "stock offset");
static_assert(offsetof(UpdataPara, smoothTime) == 0x344c, "stock offset");
static_assert(offsetof(UpdataPara, nozzleDiameter) == 0x53fc, "stock offset");
static_assert(offsetof(UpdataPara, gcodeMacro) == 0x1bc, "stock offset");
static_assert(sizeof(GcodeMacroList) == 0x3204, "stock size");
static_assert(offsetof(UpdataPara, axisOffset.z) == 0x33d8, "stock offset");
static_assert(offsetof(UpdataPara, levelPoints) == 0x28, "stock offset");
static_assert(offsetof(UpdataPara, fanFeedback) == 0x3450, "stock offset");
static_assert(offsetof(UpdataPara, stepperXMin) == 0x3464, "stock offset");
static_assert(offsetof(UpdataPara, prtouchVersion) == 0x3874, "stock offset");
static_assert(offsetof(UpdataPara, prtouchV3.elevated_chamber_temp) == 0x3c80, "stock offset");
static_assert(offsetof(UpdataPara, prtouchV3.need_steady_regional) == 0x3c88, "stock offset");
static_assert(offsetof(UpdataPara, materialBox) == 0x3c90, "stock offset");
static_assert(offsetof(UpdataPara, rackMaterial) == 0x5190, "stock offset");
static_assert(offsetof(UpdataPara, materialBoxConfig.filamentDetect) == 0x52e0, "stock offset");
static_assert(offsetof(UpdataPara, materialBoxConfig.filamentCheckOnStart) == 0x52e1, "stock offset");
static_assert(offsetof(UpdataPara, materialBoxConfig.filamentCapacityUpdate) == 0x52e2, "stock offset");
static_assert(offsetof(UpdataPara, materialBoxConfig.filamentAutoRefill) == 0x52e3, "stock offset");
static_assert(offsetof(UpdataPara, colorToMaterial) == 0x52e4, "stock offset");
static_assert(offsetof(UpdataPara, bedSizeX) == 0x53e4, "stock offset");
static_assert(offsetof(UpdataPara, box) == 0x5400, "stock offset");
static_assert(sizeof(UpdataPara) == 0x5408, "stock size");

/* 0x80c bytes copied whole: the error state at +0x148 (its first int, non-zero, sets smartLed's error state) and the
 * fault popup Display sets at +0x954 (bus map 4.3). */
typedef struct DeviceStateFault {
    int code;
    int error; /* the number the screen shows for the code */
    char msg[0x400];   /* key703's "msg" (DataTracking.c, the block passed by value) */
    char value[0x400]; /* DataTrackingPrintControl.c scans it for a lone 'e' token */
    bool isProcessed;  /* FaultCodeFilterManager.c:1606 */
} DeviceStateFault;

/* Klipper's "load_ai" status: what the camera program last found (AiDetectModule.c 0x4c4d4). */
typedef struct LoadAi {
    int aiSwitch;
    int aiWasteSwitch;
    struct StlString *commandType;
    struct StlString *command;
    struct StlString *commandDescription;
    struct StlString *errorText; /* key "stderr" */
    struct StlString *aiResults;
    float maxReProb;
    float normalizedTotalArea;
    int outputWidth;
    int outputHeight;
} LoadAi;

/* The device state block at 0x23c398 (0x1878 bytes, rwlock 0x23dc10), every field at the offset its stock accessor writes.
 * Names: stock's log texts, klippy's keys, the web page's. Arrays end where the next accessor's field starts.
 * Prepare steps: a list (head 0x23dc34), at most 30 copied into prepareStep. */
typedef struct DeviceState {
    int klipperReady; /* 1: the connection to klippy stands */
    int configReady; /* 1: klippy's configuration was read (ConfigAnl.c) */
    int udiskMounted[2]; /* [0]: a USB stick is mounted; [1] is never set */
    int ethernetPlugged;
    int cameraIsExist[2]; /* [0] camera_main, [1] camera_sub: the nozzle camera (SysTransfer.c:291, :320) */
    int laserIsExist;
    int scannerPlugged; /* a USB keyboard: the bar code scanner of the factory */
    int deviceStatus;
    int devMode; /* ControllerFsm.c's mode, 0 when nothing is printed */
    int printState; /* 0 none, 1 prints, 2 paused, 3 finished, 4 failed, 5 stopped; 10 to 13 on the way there */
    int fanState[6]; /* set value, 0 to 255: [0] model, [1] case, [2] auxiliary */
    int fanSpeed[6]; /* measured: [0] model, [3] throat, [4] board, [5] chamber */
    int fanPercentage[6]; /* set value in %, in fanState's order; [3] and [4] are never set */
    int motorReady; /* 1: the motors are on */
    int unused07c; /* nothing sets it */
    int wifiState; /* wifi-server's; 1 and 3: ask it for the address */
    int pauseStatus; /* of an older serial printer: how far a pause is */
    int materialDetector[2]; /* 0 in both: there is filament */
    int printSpeed; /* %, M220 */
    int printFlow; /* %, M221 */
    int realTimeSpeed; /* 1/100 mm/s */
    int realTimeFlow; /* 1/100 mm3/s */
    int printProgress; /* 1/100 %, 10000 at the end */
    unsigned int currentLayer; /* unsigned: 0x97a04 tests it with bls */
    unsigned int layerCount;
    int nozzleTemp[3]; /* temperatures in 1/100 degree; only [0] is set */
    int nozzleTarget[3];
    int nozzlePower[3]; /* 1/100 of the heater's full power */
    int extruderTemperatureWait; /* klippy waits for the nozzle */
    int bedTemp[5]; /* [0] heater_bed, [1] to [3] heater_bed_0 to _2 of other models */
    int bedTarget[5];
    int bedPower[5];
    int bedTemperatureWait; /* klippy waits for the bed */
    int chamberHeaterTemp[2]; /* at the chamber's heater */
    int chamberTarget[2];
    int chamberPower[2]; /* never set: ShareStateSetChamberPower writes bedPower */
    int chamberTemp[1]; /* of the chamber's own sensor, the one shown */
    unsigned int printTime; /* counted up about once a second (inference) */
    unsigned int remainTime;
    unsigned int filamentUsed; /* 1/100 mm */
    int autoLevelProgress; /* %, -1 after a fault */
    int autoPidProgress; /* %, -1 after a fault */
    int unused144; /* nothing sets it */
    DeviceStateFault fault;
    DeviceStateFault faultPopup;
    int repoPlrStatus; /* 1: ask whether to go on with the print that a power cut ended */
    ShareStateAxes livePosition; /* 1/1000 mm, where the head is: motion_report */
    ShareStateAxes position; /* um ("z_pos_change", AppModeSdPrint.c:930) */
    ShareStateAxes homed; /* 0 in x, y or z makes 0xc781c send G28 and wait (the name is an inference) */
    int klipperStatus;
    int klipperPrint;
    char gcodePath[0x100];
    char udiskPath[0x100];
    int qmodeFlag; /* quiet mode */
    int prepareStage;
    int prepareStep[30];
    int prepareStepCount;
    int prepareStepIndex;
    int loadMaterial; /* step of a load, 11 to 36, 100 at its end (PrintfManager.c) */
    int quitMaterial; /* likewise of an unload */
    int mqttState; /* 4: connected with the cloud */
    int exportLogProgress; /* % */
    int scanFileProgress[2]; /* % of reading the lists of files: [0] internal, [1] USB stick */
    int exportLogState;
    int beltCurTension[2]; /* [0] belt x, [1] belt y */
    unsigned char cutState; /* klippy's cutter */
    double cutPosX; /* mm */
    int materialDetect;
    unsigned char presState; /* of axis_twist_compensation */
    char presData[0x400]; /* JSON text, likewise */
    int zEndstopPin[2]; /* z_align's endstop_pin_status */
    int bedSteadyRemainTime; /* s, of the wait for an evenly warm bed */
    int peripheralReady; /* 1: device_manager's news arrive */
    double bestFlowPercentage;
} DeviceState;

static_assert(offsetof(DeviceState, udiskMounted) == 0x08, "stock offset");
static_assert(offsetof(DeviceState, cameraIsExist) == 0x14, "stock offset");
static_assert(offsetof(DeviceState, deviceStatus) == 0x24, "stock offset");
static_assert(offsetof(DeviceState, fanState) == 0x30, "stock offset");
static_assert(offsetof(DeviceState, materialDetector) == 0x88, "stock offset");
static_assert(offsetof(DeviceState, printSpeed) == 0x90, "stock offset");
static_assert(offsetof(DeviceState, printProgress) == 0xa0, "stock offset");
static_assert(offsetof(DeviceState, nozzleTemp) == 0xac, "stock offset");
static_assert(offsetof(DeviceState, bedTemp) == 0xd4, "stock offset");
static_assert(offsetof(DeviceState, chamberHeaterTemp) == 0x114, "stock offset");
static_assert(offsetof(DeviceState, chamberPower) == 0x124, "stock offset");
static_assert(offsetof(DeviceState, chamberTemp) == 0x12c, "stock offset");
static_assert(offsetof(DeviceState, printTime) == 0x130, "stock offset");
static_assert(offsetof(DeviceState, fault) == 0x148, "stock offset");
static_assert(offsetof(DeviceState, faultPopup) == 0x954, "stock offset");
static_assert(offsetof(DeviceState, repoPlrStatus) == 0x1160, "stock offset");
static_assert(offsetof(DeviceState, homed) == 0x1184, "stock offset");
static_assert(offsetof(DeviceState, klipperStatus) == 0x1194, "stock offset");
static_assert(offsetof(DeviceState, gcodePath) == 0x119c, "stock offset");
static_assert(offsetof(DeviceState, qmodeFlag) == 0x139c, "stock offset");
static_assert(offsetof(DeviceState, prepareStep) == 0x13a4, "stock offset");
static_assert(offsetof(DeviceState, prepareStepIndex) == 0x1420, "stock offset");
static_assert(offsetof(DeviceState, cutState) == 0x1448, "stock offset");
static_assert(offsetof(DeviceState, cutPosX) == 0x1450, "stock offset");
static_assert(offsetof(DeviceState, materialDetect) == 0x1458, "stock offset");
static_assert(offsetof(DeviceState, presData) == 0x145d, "stock offset");
static_assert(offsetof(DeviceState, zEndstopPin) == 0x1860, "stock offset");
static_assert(offsetof(DeviceState, bestFlowPercentage) == 0x1870, "stock offset");
static_assert(sizeof(DeviceState) == 0x1878, "stock size");
static_assert(alignof(DeviceState) == 8, "stock's by-value temporaries of 0x3ea9c are 8-aligned (0xa9030)");

typedef struct PrintInfoText {
    size_t len;
    char *text;
} PrintInfoText;

/* klippy's object "box" as text, one JSON value each; filled by the older of the two ways to read it. */
typedef struct PrintInfoBox {
    PrintInfoText filament;
    PrintInfoText state;
    PrintInfoText unit[4]; /* T1 to T4 */
    PrintInfoText autoRefill;
    PrintInfoText sameMaterial;
    PrintInfoText enable;
    PrintInfoText map;
} PrintInfoBox;

typedef struct PrintInfoHeater {
    double temperature;
    double target;
    double power;
} PrintInfoHeater;

typedef struct PrintInfoPrinterParam {
    int fan0Min;
    int fan1Min;
    int fan2Min;
    int camOffTemp;
    int bedSteadyTemp[10];
    int bedSteadyTime[10];
    int bedSteadyCount;
} PrintInfoPrinterParam;

/* A view of the block at PrintInfo + 0x298 that 0x91e64 copies whole (0x39f8 B), as DataTrackingPrintControl.c
 * (1.1.8.0) reads it through a pointer to its start; the names follow the key527 fields it feeds. */
typedef struct PrintInfoJob {
    unsigned int printId;   /* the start time in s */
    unsigned int startTime; /* the same once more */
    int startWay; /* key701's "startWay": 1-2 ui, 3-4 app, 5-6 web, 7 fluidd (DataTracking.c) */
    char filePath[0x1000];
    char fileName[0x110b - 0x100c];
    char fileMd5[0x120c - 0x110b];
    int fileSize;
    int fileTime;
    double extruderTemp;
    double bedTemp;
    double chamberTemp;
    double layerHeightMm;
    double firstLayerHeightMm;
    double modelSizeX;
    double modelSizeY;
    double modelHeightMm;
    double filamentLength;
    double filamentWeight;
    int printTime;
    int wholeBedTemp; /* whole degrees; read by DataTrackingPrintLifecycle.c, nothing sets it */
    int wholeNozzleTemp; /* likewise */
    int gcodeStartByte;
    int gcodeEndByte;
    char material[0x100];
    char software[0x20];
    char thumbnailPath[0x1000];
    unsigned int previewStartPixel;
    unsigned int previewEndPixel;
    unsigned int modelHeight;
    unsigned int layerHeight;
    char previewPath[0x1000];
    char multiColorMap[0x100];
    char materialIds[0x100];
    char filamentWeights[0x100];
    double filamentLengths[16]; /* mm of each filament, -1 behind the last */
    bool isWaitBedSteady;
    unsigned int historyStatus;
    unsigned int historyPrintDuration;
    double historyFilamentUsed;
    char cloudPrintTaskId[0x3847 - 0x3748];
    char gcodePrintId[0x100];
    char printerModel[0x40];      /* these follow from the file's comments */
    char softwareFromFile[0x40];
    double nozzleDiameter;
    double printableHeight;
    int maxPrintTemp;
    double bedMaxTemp;
    double extruderMaxTemp;
    int fileCheckResult; /* GcodEmetadata.c: 0 fits this printer, else what does not */
} PrintInfoJob;

/* Where a power cut stopped a file: the lines of gcode that were sent and the place of the first one. */
typedef struct PrintInfoPowerLoss {
    char file[0x1000];
    unsigned int elapsed;
    unsigned int count;
    int offset;
} PrintInfoPowerLoss;

/* The print-info mirror at 0x23dc60, written without a lock by the status side's status parser: fields named by the
 * klippy status key they hold or by AppModeSdPrint.c's log texts. 0x91e64 copies
 * +0x298..+0x3c90 (0x39f8 B) whole, so stock keeps one struct there; its name is open. */
typedef struct PrintInfo {
    double eventtime;
    bool isPaused;
    bool resumeErr;
    PrintInfoHeater heaterBed[4];
    double chamberTemperature;
    unsigned char opaque0078[0x88 - 0x78];
    double nozzleDiameter;
    PrintInfoHeater extruder;
    double pressureAdvance;
    double smoothTime;
    PrintInfoHeater chamberHeater;
    double livePosition[4];
    PrintInfoText printState;
    PrintInfoText printStateMessage;
    PrintInfoText printFileName;
    double totalDuration;
    double printDuration; /* s; DataTrackingPrintControl.c reports it as print_duration */
    double filamentUsed;
    double filamentUsedPeak; /* largest filament_used since it was 0 (0x78a38); DataTrackingPrintControl.c reads it */
    double gcodePosition[4];
    double homingOrigin[4];
    double speed;
    bool absoluteCoordinates;
    double speedFactor;
    double extrudeFactor;
    double fanValue[3];
    double chamberFanSpeed;
    int fanFeedbackSpeed[3];
    unsigned char opaque01b4[0x1bc - 0x1b4];
    LoadAi loadAi;
    double sdcardProgress;
    int filePosition;
    bool isActive;
    PrintInfoText sdcardFilePath;
    int fileSize;
    bool firstLayerStop;
    int layer;
    int lastLayer; /* the value of layer before */
    int layerCount;
    int lastLayerCount; /* never read */
    double runDis;              /* "virtual_sdcard.run_dis=%f" (AppModeSdPrint.c:606, :730) */
    bool bedMeshCalibrateState; /* "bed_mesh_calibate_state = %d" (AppModeSdPrint.c:1051) */
    double displayProgress;
    bool filamentSensorDetected;
    bool filamentSensorEnabled;
    bool filamentSensor2Detected;
    bool filamentSensor2Enabled;
    double printTime;
    double estimatedPrintTime;
    PrintInfoText homedAxes;
    double maxVelocity;
    double maxAccel;
    double squareCornerVelocity;
    double maxAccelToDecel;
    PrintInfoText state;
    PrintInfoText stateMessage;
    bool bedTemperatureWait;
    bool extruderTemperatureWait;
    double probeZOffset;
    double probeLastZResult;
    union {
        struct {
            unsigned int printId; /* the start time in s; "work_id" in the work-info file */
            unsigned int startTime; /* the same: "start_time" of the work-info file (DataTracking.c) */
            int startWay;           /* key701's "startWay" (DataTracking.c) */
            char filePath[0x12a4 - 0x2a4];
            char fileName[0x13a3 - 0x12a4];
            char fileMd5[0x14a4 - 0x13a3]; /* "file md5 = %s" (GcodeCmdResAnl.c:8411) */
            int fileBytes;
            int fileCreated;
            double fileExtruderTemp; /* what the gcode file asks for; the start heats to it */
            double fileBedTemp;
            double fileChamberTemp;
            double fileLayerHeight;
            double fileFirstLayerHeight;
            double modelSizeX; /* "modelSize=(%.2f, %.2f)" (AppModeSdPrint.c:1027) */
            double modelSizeY;
            double modelSizeZ;
            double fileFilamentLength;
            double fileFilamentWeight;
            int fileEstimatedTime; /* s, the slicer's */
            int fileWholeBedTemp;
            int fileWholeNozzleTemp;
            int gcodeStartByte;
            int gcodeEndByte;
            char printMaterial[0x1634 - 0x1514]; /* "current pritn material = %s" (AppModeSdPrint.c:245) */
            char historyImage[0x1000];           /* <history thumbnails>/<printId>.png */
            int previewStartPixel;
            unsigned int previewEndPixel;
            unsigned int previewModelHeight;
            unsigned int previewLayerHeight;
            char currentImage[0x1000];
            char multiColorMap[0x39c8 - 0x3644]; /* PrintInfoJob.multiColorMap; empty: the start sends one T command */
            bool isWaitBedSteady;                /* "is_wait_bed_steady = %d" (AppModeSdPrint.c:1050) */
            unsigned int historyStatus;
            unsigned int historyPrintDuration;
            double historyFilamentUsed; /* "filament_used_real" (GcodeCmdResAnl.c:8434) */
            char cloudPrintId[0xff]; /* "work info printId = %s" (Controller.c:963) */
            unsigned char opaque3adf[0x3c90 - 0x3adf]; /* job.gcodePrintId to job.fileCheckResult */
        };
        PrintInfoJob job; /* the same bytes, for the functions that copy them whole */
    };
    union {
        struct {
            char powerLossFile[0x1000]; /* the gcode file a power cut stopped */
            unsigned int powerLossElapsed;
            unsigned int powerLossCount;
            int powerLossOffset;
        };
        PrintInfoPowerLoss powerLoss; /* the same bytes, for the function that takes them whole */
    };
    int withSelfTest;
    int powerLossStart;
    int fluiddStart;
    PrintInfoBox boxObject;
    unsigned char opaque4cf8[0x4d00 - 0x4cf8];
    int beltMdlxTension;
    int beltMdlyTension;
    bool motorReady;
    unsigned char opaque4d09[0x4d10 - 0x4d09];
    bool cutState;
    double cutPosX;
    bool onTurb;
    bool presState;
    int qmodeFlag;
    PrintInfoPrinterParam printerParam; /* gcode_macro PRINTER_PARAM; 0x922bc copies it whole */
} PrintInfo;

static_assert(offsetof(PrintInfo, runDis) == 0x218, "stock offset");
static_assert(offsetof(PrintInfo, bedMeshCalibrateState) == 0x220, "stock offset");
static_assert(offsetof(PrintInfo, state) == 0x270, "stock offset");
static_assert(offsetof(PrintInfo, filePath) == 0x2a4, "stock offset");
static_assert(offsetof(PrintInfo, fileName) == 0x12a4, "stock offset");
static_assert(offsetof(PrintInfo, fileMd5) == 0x13a3, "stock offset");
static_assert(offsetof(PrintInfo, fileExtruderTemp) == 0x14b0, "stock offset");
static_assert(offsetof(PrintInfo, multiColorMap) == 0x3644, "stock offset");
static_assert(offsetof(PrintInfo, historyImage) == 0x1634, "stock offset");
static_assert(offsetof(PrintInfo, currentImage) == 0x2644, "stock offset");
static_assert(offsetof(PrintInfo, cloudPrintId) == 0x39e0, "stock offset");
static_assert(offsetof(PrintInfo, powerLossFile) == 0x3c90, "stock offset");
static_assert(offsetof(PrintInfo, modelSizeX) == 0x14d8, "stock offset");
static_assert(offsetof(PrintInfo, modelSizeY) == 0x14e0, "stock offset");
static_assert(offsetof(PrintInfo, printMaterial) == 0x1514, "stock offset");
static_assert(offsetof(PrintInfo, isWaitBedSteady) == 0x39c8, "stock offset");
static_assert(offsetof(PrintInfo, withSelfTest) == 0x4c9c, "stock offset");
static_assert(offsetof(PrintInfo, fluiddStart) == 0x4ca4, "stock offset");
static_assert(offsetof(PrintInfo, printerParam) == 0x4d28, "stock offset");
static_assert(offsetof(PrintInfo, eventtime) == 0x0, "stock offset");
static_assert(offsetof(PrintInfo, isPaused) == 0x8, "stock offset");
static_assert(offsetof(PrintInfo, resumeErr) == 0x9, "stock offset");
static_assert(offsetof(PrintInfo, heaterBed) == 0x10, "stock offset");
static_assert(offsetof(PrintInfo, chamberTemperature) == 0x70, "stock offset");
static_assert(offsetof(PrintInfo, nozzleDiameter) == 0x88, "stock offset");
static_assert(offsetof(PrintInfo, extruder) == 0x90, "stock offset");
static_assert(offsetof(PrintInfo, pressureAdvance) == 0xa8, "stock offset");
static_assert(offsetof(PrintInfo, smoothTime) == 0xb0, "stock offset");
static_assert(offsetof(PrintInfo, chamberHeater) == 0xb8, "stock offset");
static_assert(offsetof(PrintInfo, livePosition) == 0xd0, "stock offset");
static_assert(offsetof(PrintInfo, printState) == 0xf0, "stock offset");
static_assert(offsetof(PrintInfo, printStateMessage) == 0xf8, "stock offset");
static_assert(offsetof(PrintInfo, printFileName) == 0x100, "stock offset");
static_assert(offsetof(PrintInfo, totalDuration) == 0x108, "stock offset");
static_assert(offsetof(PrintInfo, printDuration) == 0x110, "stock offset");
static_assert(offsetof(PrintInfo, filamentUsed) == 0x118, "stock offset");
static_assert(offsetof(PrintInfo, filamentUsedPeak) == 0x120, "stock offset");
static_assert(offsetof(PrintInfo, gcodePosition) == 0x128, "stock offset");
static_assert(offsetof(PrintInfo, homingOrigin) == 0x148, "stock offset");
static_assert(offsetof(PrintInfo, speed) == 0x168, "stock offset");
static_assert(offsetof(PrintInfo, absoluteCoordinates) == 0x170, "stock offset");
static_assert(offsetof(PrintInfo, speedFactor) == 0x178, "stock offset");
static_assert(offsetof(PrintInfo, extrudeFactor) == 0x180, "stock offset");
static_assert(offsetof(PrintInfo, fanValue) == 0x188, "stock offset");
static_assert(offsetof(PrintInfo, chamberFanSpeed) == 0x1a0, "stock offset");
static_assert(offsetof(PrintInfo, fanFeedbackSpeed) == 0x1a8, "stock offset");
static_assert(offsetof(PrintInfo, loadAi) == 0x1bc, "stock offset");
static_assert(offsetof(PrintInfo, sdcardProgress) == 0x1e8, "stock offset");
static_assert(offsetof(PrintInfo, filePosition) == 0x1f0, "stock offset");
static_assert(offsetof(PrintInfo, isActive) == 0x1f4, "stock offset");
static_assert(offsetof(PrintInfo, sdcardFilePath) == 0x1f8, "stock offset");
static_assert(offsetof(PrintInfo, fileSize) == 0x200, "stock offset");
static_assert(offsetof(PrintInfo, firstLayerStop) == 0x204, "stock offset");
static_assert(offsetof(PrintInfo, layer) == 0x208, "stock offset");
static_assert(offsetof(PrintInfo, lastLayer) == 0x20c, "stock offset");
static_assert(offsetof(PrintInfo, layerCount) == 0x210, "stock offset");
static_assert(offsetof(PrintInfo, lastLayerCount) == 0x214, "stock offset");
static_assert(offsetof(PrintInfo, displayProgress) == 0x228, "stock offset");
static_assert(offsetof(PrintInfo, filamentSensorDetected) == 0x230, "stock offset");
static_assert(offsetof(PrintInfo, filamentSensorEnabled) == 0x231, "stock offset");
static_assert(offsetof(PrintInfo, filamentSensor2Detected) == 0x232, "stock offset");
static_assert(offsetof(PrintInfo, filamentSensor2Enabled) == 0x233, "stock offset");
static_assert(offsetof(PrintInfo, printTime) == 0x238, "stock offset");
static_assert(offsetof(PrintInfo, estimatedPrintTime) == 0x240, "stock offset");
static_assert(offsetof(PrintInfo, homedAxes) == 0x248, "stock offset");
static_assert(offsetof(PrintInfo, maxVelocity) == 0x250, "stock offset");
static_assert(offsetof(PrintInfo, maxAccel) == 0x258, "stock offset");
static_assert(offsetof(PrintInfo, squareCornerVelocity) == 0x260, "stock offset");
static_assert(offsetof(PrintInfo, maxAccelToDecel) == 0x268, "stock offset");
static_assert(offsetof(PrintInfo, stateMessage) == 0x278, "stock offset");
static_assert(offsetof(PrintInfo, bedTemperatureWait) == 0x280, "stock offset");
static_assert(offsetof(PrintInfo, extruderTemperatureWait) == 0x281, "stock offset");
static_assert(offsetof(PrintInfo, probeZOffset) == 0x288, "stock offset");
static_assert(offsetof(PrintInfo, probeLastZResult) == 0x290, "stock offset");
static_assert(offsetof(PrintInfo, fileEstimatedTime) == 0x1500, "stock offset");
static_assert(offsetof(PrintInfo, gcodeStartByte) == 0x150c, "stock offset");
static_assert(offsetof(PrintInfo, gcodeEndByte) == 0x1510, "stock offset");
static_assert(offsetof(PrintInfo, historyStatus) == 0x39cc, "stock offset");
static_assert(offsetof(PrintInfo, historyPrintDuration) == 0x39d0, "stock offset");
static_assert(offsetof(PrintInfo, beltMdlxTension) == 0x4d00, "stock offset");
static_assert(offsetof(PrintInfo, beltMdlyTension) == 0x4d04, "stock offset");
static_assert(offsetof(PrintInfo, motorReady) == 0x4d08, "stock offset");
static_assert(offsetof(PrintInfo, cutState) == 0x4d10, "stock offset");
static_assert(offsetof(PrintInfo, cutPosX) == 0x4d18, "stock offset");
static_assert(offsetof(PrintInfo, onTurb) == 0x4d20, "stock offset");
static_assert(offsetof(PrintInfo, presState) == 0x4d21, "stock offset");
static_assert(offsetof(PrintInfo, qmodeFlag) == 0x4d24, "stock offset");
static_assert(sizeof(PrintInfo) == 0x4d90, "stock size: 0x72508 passes it by value, 16 + 0x4d80 bytes");
static_assert(offsetof(PrintInfoPrinterParam, bedSteadyCount) == 0x60, "stock offset");
static_assert(sizeof(PrintInfoPrinterParam) == 100, "stock memcpy size (0x922bc)");
static_assert(offsetof(DeviceStateFault, value) == 0x408, "stock offset");
static_assert(sizeof(DeviceStateFault) == 0x80c, "stock size");

static_assert(offsetof(PrintInfoJob, modelSizeX) == 0x1240, "stock offset");
static_assert(offsetof(PrintInfoJob, filamentLength) == 0x1258, "stock offset");
static_assert(offsetof(PrintInfoJob, previewStartPixel) == 0x239c, "stock offset");
static_assert(offsetof(PrintInfoJob, extruderTemp) == 0x1218, "stock offset");
static_assert(offsetof(PrintInfoJob, material) == 0x127c, "stock offset");
static_assert(offsetof(PrintInfoJob, multiColorMap) == 0x33ac, "stock offset");
static_assert(offsetof(PrintInfoJob, filamentWeights) == 0x35ac, "stock offset");
static_assert(offsetof(PrintInfoJob, cloudPrintTaskId) == 0x3748, "stock offset");
static_assert(offsetof(PrintInfoJob, gcodePrintId) == 0x3847, "stock offset");
static_assert(offsetof(PrintInfo, startTime) == 0x29c, "stock offset");
static_assert(offsetof(PrintInfo, startWay) == 0x2a0, "stock offset");
static_assert(offsetof(DeviceStateFault, msg) == 8, "stock offset");
static_assert(offsetof(UpdataPara, levelPointsX) == 0x3420, "stock offset");
static_assert(offsetof(UpdataPara, bedMesh) == 0x3474, "stock offset");
static_assert(sizeof(PrintInfoJob) == 0x39f8, "stock copy size (0x91e64)");

int ShareStateShmRelease(void);                               /* 0x3e608 */
int ShareStateShmWrite(void);                                 /* 0x3e628: also hands the picture to 0x99148 */
void ShareStateInit(void);                                    /* 0x3e768 */
void ShareStateSetUpdataPara(UpdataPara para);                /* 0x3e944 */
UpdataPara ShareStateGetUpdataPara(void);                     /* 0x3e9a4 */
unsigned char ShareStateGetNozzleDiameterReady(void);         /* 0x3ea40: a byte outside both blocks, no lock */
void ShareStateSetNozzleDiameterReady(unsigned char value);   /* 0x3ea68 */
DeviceState ShareStateGetDeviceState(void);                   /* 0x3ea9c */
void ShareStateSetKlipperReady(int ready);                    /* 0x3eb34 */
void ShareStateSetConfigReady(int ready);                     /* 0x3eb78 */
void ShareStateSetUdiskMounted(int value, int index);         /* 0x3ebbc */
void ShareStateSetEthernetPlugged(int value);                 /* 0x3ec0c */
void ShareStateSetCameraIsExist(int value, int index);        /* 0x3ec50 */
void ShareStateSetLaserIsExist(int value);                    /* 0x3eca8 */
void ShareStateSetScannerPlugged(int value);                  /* 0x3ecec */
void ShareStateSetDeviceStatus(int status);                   /* 0x3ed30: refused while it is 2, ShareState.c:270 */
void ShareStateForceDeviceStatus(int status);                 /* 0x3eda8: no check, no smartLed */
void ShareStateSetDevMode(int value);                         /* 0x3edec */
void ShareStateSetPrintState(int value);                      /* 0x3ee30 */
void ShareStateSetNozzleTemp(int value, int index);           /* 0x3ee74 */
void ShareStateSetNozzleTarget(int value, int index);         /* 0x3eecc */
void ShareStateSetNozzlePower(int value, int index);          /* 0x3ef1c */
void ShareStateSetExtruderTemperatureWait(int value);         /* 0x3ef74 */
void ShareStateSetBedTemp(int value, int index);              /* 0x3efb8 */
void ShareStateSetBedTarget(int value, int index);            /* 0x3f010 */
void ShareStateSetBedPower(int value, int index);             /* 0x3f060 */
void ShareStateSetBedTemperatureWait(int value);              /* 0x3f0b8 */
void ShareStateSetChamberHeaterTemp(int value, int index);    /* 0x3f0fc */
void ShareStateSetChamberTarget(int value, int index);        /* 0x3f154 */
void ShareStateSetChamberPower(int value, int index);         /* 0x3f1ac: the same body as 0x3f060 */
void ShareStateSetChamberTemp(int value, int index);          /* 0x3f204 */
void ShareStateSetFanState(int state, int index);             /* 0x3f25c: 'M106 S<x>' */
void ShareStateSetFanSpeed(int value, int index);             /* 0x3f2ac */
void ShareStateSetFanPercentage(int value, int index);        /* 0x3f2fc */
void ShareStateSetMotorReady(int value);                      /* 0x3f34c */
void ShareStateSetUnused07c(int value);                       /* 0x3f390 */
void ShareStateSetWifiState(int value);                       /* 0x3f3d4 */
void ShareStateSetPauseStatus(int value);                     /* 0x3f418 */
void ShareStateSetMaterialDetector(int value, unsigned int detector); /* 0x3f45c */
void ShareStateSetMaterialDetect(int detect);                 /* 0x3f4ac */
void ShareStateSetBestFlowPercentage(double percent);         /* 0x3f4f8: 'flow_em best_flow_percentage = %lf' */
void ShareStateSetPrintSpeed(int speed);                      /* 0x3f548: 'M220 S<n>' */
void ShareStateSetPrintFlow(int value);                       /* 0x3f58c */
void ShareStateSetRealTimeSpeed(int value);                   /* 0x3f5d0 */
void ShareStateSetRealTimeFlow(int value);                    /* 0x3f614 */
void ShareStateSetPrintTime(unsigned int seconds);            /* 0x3f658 */
void ShareStateSetRemainTime(unsigned int seconds);           /* 0x3f69c: 'remainTime = %d' */
void ShareStateSetFilamentUsed(unsigned int value);           /* 0x3f6e0 */
void ShareStateSetPrintProgress(int progress);                /* 0x3f724: 'current Print Progress = %d' */
void ShareStateSetCurrentLayer(unsigned int layer);           /* 0x3f768: 'layer num = %d' */
void ShareStateSetLayerCount(unsigned int value);             /* 0x3f7ac */
void ShareStateSetUnused144(int value);                       /* 0x3f7f0 */
void ShareStateSetFault(DeviceStateFault fault);              /* 0x3f834 */
void ShareStateSetFaultPopup(DeviceStateFault popup);         /* 0x3f8ac */
DeviceStateFault ShareStateGetFault(void);                    /* 0x3f90c */
DeviceStateFault ShareStateGetFaultPopup(void);               /* 0x3f988 */
void ShareStateSetRepoPlrStatus(int value);                   /* 0x3fa08 */
/* 0x3fa54, 0x3faa8, 0x3fafc take it by value: their prologues spill it with stm ip, {r0-r3}, the status side
 * ldm-loads it. */
void ShareStateSetLivePosition(ShareStateAxes axes);          /* 0x3fa54 */
void ShareStateSetPosition(ShareStateAxes axes);              /* 0x3faa8 */
void ShareStateSetHomed(ShareStateAxes axes);                 /* 0x3fafc */
void ShareStateSetAutoLevelProgress(int value);               /* 0x3fb50 */
void ShareStateSetAutoPidProgress(int value);                 /* 0x3fb94 */
void ShareStateSetKlipperStatus(int status);                  /* 0x3fbd8 */
void ShareStateSetKlipperPrint(int print);                    /* 0x3fc24 */
void ShareStateSetGcodePath(char *path);                      /* 0x3fc70 */
void ShareStateSetUdiskPath(char *text);                      /* 0x3fccc */
void ShareStateSetQmodeFlag(int value);                       /* 0x3fd28 */
void ShareStateSetPrepareStage(unsigned int stage);           /* 0x3fd74; 1.1.8.0 then calls 0xf0dc8 */
void ShareStateSetLoadMaterial(int value);                    /* 0x3fdbc */
void ShareStateSetQuitMaterial(int value);                    /* 0x3fe08 */
void ShareStateSetMqttState(int value);                       /* 0x3fe54 */
void ShareStateSetExportLogProgress(int value);               /* 0x3fea0 */
void ShareStateSetScanFileProgress(int value, unsigned int index); /* 0x3feec */
void ShareStateSetExportLogState(int value);                  /* 0x3ff48 */
void ShareStateSetBeltCurTension(int value, int index);       /* 0x3ff94 */
void ShareStateSetCutState(unsigned char value);              /* 0x3ffe4 */
void ShareStateSetCutPosX(double value);                      /* 0x40034 */
void ShareStateSetPresState(unsigned char value);             /* 0x40084 */
void ShareStateSetPresData(char *text);                       /* 0x400d4 */
void ShareStateSetZEndstopPin(int value, unsigned int index); /* 0x40130 */
void ShareStateSetBedSteadyRemainTime(int value);             /* 0x40184 */
void ShareStateSetPeripheralReady(int value);                 /* 0x401d0 */
/* 1.1.8.0 entries from here on. */
PrintInfo *ShareStateGetPrintInfo(void);                      /* 0x403b8 */
void ShareStateClearPrintJob(void);                           /* 0x403d8: PrintInfo from printId up to powerLossFile */
void ShareStateClearPowerLossFile(void);                      /* 0x40404: powerLossFile and the 12 bytes after it */
void ShareStateClearStartFlags(void);                         /* 0x40430: withSelfTest, powerLossStart, fluiddStart */
int ShareStateFreePrintInfo(void);                            /* 0x4045c: its texts, never called */
int ShareStateNotifyPrintJob(void); /* 0x40588: empty frame 5011 to the app, the screen and the LAN page */
/* 0x406dc, 0x40700: "reresh color match" (GcodeCmdResAnl.c:4056): the colours of the slots have changed. */
bool ShareStateGetColorMatchRefresh(void);
void ShareStateSetColorMatchRefresh(bool refresh);

void ShareStateAddPrepareStep(unsigned int step);             /* 0x40734: appends to the list */
void ShareStateClearPrepareSteps(void); /* 0x407b8: empties the list, zeroes the array, count, index */
int ShareStateGetPrepareStepCount(void);                      /* 0x4089c: entries in the list */
unsigned int ShareStateGetPrepareStep(int index);             /* 0x40918: 0 past the end */
int ShareStateCopyPrepareSteps(unsigned int *steps, int max); /* 0x409cc: how many it copied */
int ShareStateGetPrepareStepTotal(void);                      /* 0x40a90: the count once more */
void ShareStateSyncPrepareStepArrayToPrintState(void);        /* 0x40aa8: list -> prepareStep, ShareState.c:1329 */
void ShareStateInsertPrepareStep(int index, unsigned int step); /* 0x40ce8: at the end when the list is shorter */
void ShareStateRemovePrepareStepAt(int index);                /* 0x40df8 */
void ShareStateRemovePrepareStep(unsigned int step);          /* 0x40eb8: the first of that kind */
void ShareStateSetPrepareStepIndex(int index);                /* 0x40f68: clamped to -1..count, ShareState.c:1424 */
int ShareStateNextPrepareStep(void); /* 0x41070: index + 1, clamped to count, ShareState.c:1448 */
int ShareStateGetPrepareStepIndex(void);                      /* 0x41168 */
void ShareStatePlayAudio(int number);                         /* 0x411b0: command 5007 to the audio manager */

/* The slot record fillSlotInfo (0x18e26c) fills for cfs_slot_changed (0x44528): offsets from the
 * instruction match with stock, 0x14c bytes from stock's memset of it. The fields are BoxMaterial's. */
typedef struct BoxSlotInfo {
    char materialId[6]; /* never filled */
    char selected;
    int editStatus;
    char filamentId[12];
    char name[0x68];
    char materialType[0x20];
    char brand[0x68];
    char color[0x10];
    char pressure[0x10];
    char maxVSpeed[0x10];
    unsigned int minTemp;
    unsigned int maxTemp;
    int rfid;
    char remainLen[6];
    unsigned char isMatched; /* never filled */
} BoxSlotInfo;

static_assert(offsetof(BoxSlotInfo, selected) == 0x6, "stock offset");
static_assert(offsetof(BoxSlotInfo, editStatus) == 0x8, "stock offset");
static_assert(offsetof(BoxSlotInfo, filamentId) == 0xc, "stock offset");
static_assert(offsetof(BoxSlotInfo, name) == 0x18, "stock offset");
static_assert(offsetof(BoxSlotInfo, materialType) == 0x80, "stock offset");
static_assert(offsetof(BoxSlotInfo, brand) == 0xa0, "stock offset");
static_assert(offsetof(BoxSlotInfo, color) == 0x108, "stock offset");
static_assert(offsetof(BoxSlotInfo, pressure) == 0x118, "stock offset");
static_assert(offsetof(BoxSlotInfo, maxVSpeed) == 0x128, "stock offset");
static_assert(offsetof(BoxSlotInfo, minTemp) == 0x138, "stock offset");
static_assert(offsetof(BoxSlotInfo, maxTemp) == 0x13c, "stock offset");
static_assert(offsetof(BoxSlotInfo, rfid) == 0x140, "stock offset");
static_assert(offsetof(BoxSlotInfo, remainLen) == 0x144, "stock offset");
static_assert(sizeof(BoxSlotInfo) == 0x14c, "stock size");

#ifdef __cplusplus
}
#endif

#endif
