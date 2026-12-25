/* One function per value that more than one page shows, called by commu_thread.c; lists of files are taken apart
 * here: display-server 1.1.8.0's custom/lvgl_horizontal_screen_interface.c, by stock entry. Names are ours: stock is
 * stripped. GPLv3. */
#ifndef LVGL_HORIZONTAL_SCREEN_INTERFACE_H
#define LVGL_HORIZONTAL_SCREEN_INTERFACE_H

#include <stdbool.h>

#include "custom.h"

/* One file or folder of a list, as ServerMessage.c sends it in a line of text. */
typedef struct {
    char name[0x100];
    char picture[0x100];
    int kind;               /* 0x200: 1 a file, 2 a folder, 3 a 3mf file */
    unsigned int printTime; /* s */
    unsigned int weight;    /* g */
    unsigned int id;        /* 0x20c: its number in the list */
    long long time;
    char materials[0x40];
    int nozzleTemp;
    int bedTemp;
    int problem;    /* why it may not print well: 0 or 4 none, 1 another slicer, 2 its printer, 3 the nozzle, 5 and 6 a temperature */
} FileInfo;
_Static_assert(sizeof(FileInfo) == 0x268, "stock size");

/* One print that is over. */
typedef struct {
    char picture[0x100];
    char name[0x100];
    int id;         /* 0x200 */
    int unused204;
    long long time;
    int duration;   /* 0x210: s */
    bool finished;
    bool fileExists;
    unsigned int startWay;
} PrintedFile;
_Static_assert(sizeof(PrintedFile) == 0x220, "stock size");

/* One time-lapse video. */
typedef struct {
    char name[0x100];
    char picture[0x100];
    unsigned int printTime;  /* s */
    unsigned int duration;   /* s */
    long long time;
    unsigned char location;  /* 0x210: 0 at the start of each layer, 1 the extruder has moved away */
    unsigned char interval;
    unsigned short frameRate;
} VideoInfo;
_Static_assert(sizeof(VideoInfo) == 0x218, "stock size");

/* A printed file, before it is printed again. */
typedef struct {
    char name[0x40];
    char bedTemp[10];       /* hundredths of a degree, as text */
    char nozzleTemp[10];
    char printTime[0x40];   /* s */
    char weight[0x20];      /* g */
    char picture[0x100];
    char id[12];            /* 0x1b4 */
    char materials[0x20];
    int problem;            /* 0x1e0: as in FileInfo */
} FileDetails;
_Static_assert(sizeof(FileDetails) == 0x1e4, "stock size");

void ShowNozzleTemp(short current, short target);         /* 0x477ec */
void ShowBedTemp(short current, short target);            /* 0x4788c */
void ShowChamberTemp(short current, short target);        /* 0x478f4 */
void ShowChamberCurrentTemp(short current);               /* 0x479e8: of the other models */
void ShowFans(unsigned char model, unsigned char auxiliary, unsigned char caseFan); /* 0x47a14: percent */
void ShowLight(bool on);                                  /* 0x47aa8 */
void ShowBedWait(bool on);                                /* 0x47ad4 */
void ShowWifiLevel(int level);                            /* 0x47b00: dBm, -100 without */
void ShowPrintTimes(int printed, int remaining, signed char percent, int total); /* 0x47b24 */
void ShowPrintLayer(unsigned int layer, unsigned int layers);      /* 0x47b64 */
void ShowPrintState(unsigned int state);                  /* 0x47c38 */
void ShowPowerLoss(int state);                            /* 0x47c68: a print that a power cut ended */
void ShowFilamentSensor(bool empty);                      /* 0x47c8c */
void ShowHomedAxes(bool x, bool y, bool z);               /* 0x47d94 */
void ShowHomeResult(char result);                         /* 0x47dd8: 2: under way */
void ShowNetwork(bool wifi, bool wired);                  /* 0x47e04 */
void ShowWifiChanged(bool changed);                       /* 0x47e44: another network */
void ShowZOffset(float offset);                           /* 0x47e70 */
void ShowPrintSpeed(int percent);                         /* 0x47e94 */
void ShowPrintFlow(int percent);                          /* 0x47eb8 */
void ShowFilamentStep(int step);                          /* 0x47edc */
void ShowFileCount(int count);                            /* 0x47f94 */
void ShowPrintedFileCount(int count);                     /* 0x48058 */
void ShowUdisk(bool there);                               /* 0x4808c */
void ShowUdiskScan(signed char percent);                  /* 0x480b8 */
void ShowLocalScan(signed char percent);                  /* 0x480e4 */
void ShowScreenOn(bool on);                               /* 0x48134 */
void ShowFiles(char *text, unsigned short length);        /* 0x48158: a page of the file list */
void ShowFileDetails(char *text, unsigned short length);  /* 0x487ac */
void ShowPrintedFiles(char *text, unsigned short length); /* 0x48b6c */
void ShowVideoCount(int count);                           /* 0x48f1c */
void ShowVideos(char *text, unsigned short length);       /* 0x48f74 */
unsigned char IsMaintenanceDue(void);                     /* 0x498b4: any part */
void ShowMaintenance(const char *json);                   /* 0x498d8 */
void ShowVideoLocation(unsigned char location);           /* 0x4a420 */
void ShowVideoInterval(unsigned char seconds);            /* 0x4a44c */
void ShowVideoSwitch(bool on);                            /* 0x4a478 */
void ShowVideoFrameRate(unsigned char frames);            /* 0x4a4a4 */
void ShowLanguage(unsigned char language);                /* 0x4a4d0: every page's texts anew */
void ShowAiSwitches(AiState state);                       /* 0x4a600 */
void ShowCfsFilamentDetect(bool on);                      /* 0x4a6a8 */
void ShowCfsCheckOnStart(bool on);                        /* 0x4a6d4 */
void ShowCfsCapacityUpdate(bool on);                      /* 0x4a700 */
void ShowCfsAutoRefill(bool on);                          /* 0x4a72c */
void ShowCfsHubs(unsigned char box, unsigned char slots); /* 0x4a758: a bit per slot */
void ShowBeltTensionResult(int result);                   /* 0x4a790: 0 failed, 1 done, 2 under way */
void ShowKlipperReady(bool ready);                        /* 0x4a824 */
void AskMaintenance(void);                                /* 0x4a854 */
bool IsCalibrationDue(void);                              /* 0x4a868 */
bool IsPartDue(void);                                     /* 0x4a89c */
void ShowNozzleDiameter(float diameter);                  /* 0x4a8d0 */
unsigned char IsNozzleHeating(void);                      /* 0x4a8f4 */
unsigned char IsBedHeating(void);                         /* 0x4a928 */
unsigned char IsChamberHeating(void);                     /* 0x4a95c */
void ShowPrepareSteps(void);                              /* 0x4ac60: the steps before a print */
void ShowPrepareStep(short index);                        /* 0x4acc4 */
void ShowDownload(int state, int percent);                /* 0x4ae04 */
void ShowSmartLight(bool on);                             /* 0x4b0c8 */
void ShowDarkUpgrade(bool on);                            /* 0x4b0f4 */
void ShowFileChange(bool local, bool folder);             /* 0x4b120: a file came or went */
void ShowMesError(const char *text);                      /* 0x4b160: a fault text of the production system */
unsigned long long NowMs(void);                           /* 0x4b1b4: since 1970 */

#endif
