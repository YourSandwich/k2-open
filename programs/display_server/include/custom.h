/* What the program knows about its printer: model, start, test pages; begins the drawing: display-server 1.1.8.0's
 * custom/custom.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef CUSTOM_H
#define CUSTOM_H

#include <stdbool.h>

/* What the program is started with, out of the settings. */
typedef struct {
    bool firstStart;
    bool isQuarterTurned;    /* the picture against the panel */
    int model;
    int zDirection;          /* 0x08 */
    int upgradeRemind;
    int agreePrivacy;        /* 0x10 */
    int serverOption;
} UiStart;
_Static_assert(sizeof(UiStart) == 0x18, "stock size");

struct json_object;

/* A fault as the pop-up shows it. */
typedef struct {
    int code;
    char text[0x80];
} FaultState;
_Static_assert(sizeof(FaultState) == 0x84, "stock size");

/* The printer's state as the pages use it; the names are from the log lines of commu_thread.c. */
typedef struct {
    bool udisk;              /* a USB stick is there */
    bool preparing;          /* the steps before a print */
    int modelCamera;         /* 0x04: there is one */
    int nozzleCamera;
    int lightValue;
    int klipperConnected;    /* 0x10 */
    unsigned int printState; /* 0 none, 1 prints, 2 paused, 3 finished, 4 failed, 5 stopped */
    int fanSpeedThroat;      /* 0x18: as measured */
    int fanSpeedBoard;
    int fanSpeedModel;
    int fanSpeedChamber;
    int fanFeedback;         /* 0x28 */
    int hasUser;             /* bound to an account */
    int laserState;
    int mqttState;           /* 0x34: connected with the cloud */
    int xMin;
    int xMax;
    int yMin;
    int yMax;
    int zMin;
    int zMax;                /* 0x4c */
    int filamentSensor;
    bool agreeSharePicture;
    int nozzleTemp;          /* 0x58 */
    int nozzleTarget;
    int bedTemp;
    int bedTarget;
    int chamberTemp;
    int chamberTarget;
    int chamberTempOther;    /* 0x70: by the other sensor */
    FaultState fault;        /* 0x74 */
    bool motorLoss;          /* 0xf8 */
} SystemState;
_Static_assert(sizeof(SystemState) == 0xfc, "stock size");

/* The camera checks. */
typedef struct {
    int aiSwitch;
    int isFault;
    int faultEndstop;        /* pause at a fault */
    int firstLayer;
    int flowCalibration;     /* 0x10 */
    unsigned int flowSwitch;
    int aiMode;
    int flowPercent;
    int wasteSwitch;         /* 0x20 */
} AiState;
_Static_assert(sizeof(AiState) == 0x24, "stock size");

/* The account the printer is bound to. */
typedef struct {
    char name[0x40];
    char id[0x40];
    char picture[0x100];
} CloudUser;
_Static_assert(sizeof(CloudUser) == 0x180, "stock size");

/* What the page "about this printer" shows. */
typedef struct {
    char type[0x20];
    char hardwareVersion[0x20];
    char firmwareVersion[0x20];
    char screenVersion[0x20]; /* 0x60: the one the page shows */
    char printTime[0x40];     /* 0x80: seconds */
    char mac[0x40];
    char crealityUrl[0x40];
    char storageTotal[0x40];  /* 0x140: MB */
    char storageShown[0x40];
    char name[0x40];          /* 0x1c0 */
} MachineInfo;
_Static_assert(sizeof(MachineInfo) == 0x200, "stock size");

extern int deviceModel;         /* 0x12e3030: 1002 to 1018; 1013 to 1018 are the K2 family */
extern bool isFirstStart;       /* 0x137a618 */
extern bool isModel1008;        /* 0x137a620: the seven names say no more than the number the program compares */
extern bool isModel1009;        /* 0x137a621 */
extern bool isModel1007;        /* 0x137a622 */
extern bool isModel1013;        /* 0x137a623 */
extern bool isModel1014;        /* 0x137a624 */
extern bool isModel1015;        /* 0x137a625 */
extern bool isModel1017;        /* 0x137a626 */
extern bool isModel1016;        /* 0x137a627 */
extern bool isModel1018;        /* 0x137a628 */
extern bool hasCfs;             /* 0x137a629: one of the K2 family */
extern int checkUpdateFlag;     /* 0x137a62c: remind of updates */
extern bool hasBeltTension;     /* 0x137a630: models 1013, 1016 and 1018 */
extern bool isXHomed;           /* 0x137a63f */
extern bool isYHomed;           /* 0x137a640 */
extern bool isZHomed;           /* 0x137a641 */
extern SystemState systemState; /* 0x137a644 */
extern AiState aiState;         /* 0x137a740 */
extern MachineInfo machineInfo; /* 0x137a764 */
extern CloudUser cloudUser;     /* 0x137a964 */
extern UiStart uiStart;         /* 0x137aae4 */

void ShowTestReport(int id, struct json_object *result, const char *test); /* 0x43c7c: a QR code; nothing calls it */
void CustomInit(UiStart start); /* 0x44088: styles, then the pages */
bool IsFactoryTest(void);       /* 0x444dc: a file in /tmp switches it on, read once */
bool IsMachineTest(void);       /* 0x44568 */
bool IsMachineBeltTest(void);   /* 0x445f4 */
bool IsPrintActive(void);       /* 0x44680: prints or is paused */
bool IsPrintIdle(void);         /* 0x446cc: none, finished, failed or stopped */
bool IsPrintPaused(void);       /* 0x44740 */
void StartMonkeyTest(void);     /* 0x44874: random touches, as a file on the USB stick says */

#endif
