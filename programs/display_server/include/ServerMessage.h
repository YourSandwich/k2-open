/* The two message queues to master-server and the shared memories: threads, questions, commands, and copies of the
 * state: display-server 1.1.8.0's Message/ServerMessage.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef SERVERMESSAGE_H
#define SERVERMESSAGE_H

#include <stdbool.h>
#include <stddef.h>

#include "commu_thread.h"
#include "SaveFile.h"
#include "ShareState.h"

/* One update that can be had: of the printer, of its boards, of a box. */
typedef struct {
    bool there;
    char version[0x123];
    unsigned int size;       /* 0x124 */
    char url[0x800];         /* from the internet */
    char imagePath[0x100];   /* 0x928: on the USB stick */
    char text[0x1000];       /* what is new */
} UpgradeEntry;
_Static_assert(sizeof(UpgradeEntry) == 0x1a28, "stock size");

/* The record of the running print, as master-server sends it; the names are from the log lines. */
typedef struct {
    unsigned int id;
    char fileName[0x1000];
    int fileSize;            /* 0x1004 */
    int createTime;
    unsigned int startTime;
    unsigned int totalTime;
    unsigned int consumables;
    int startWay;
    char thumbnail[0x100];   /* 0x101c */
    char photo[0x100];
    unsigned int startPixel; /* 0x121c: where the model begins in its picture, and ends */
    unsigned int endPixel;
    unsigned int modelHeight; /* hundredths of a mm */
    unsigned int layerHeight;
    char software[0x100];    /* 0x122c */
    char cloudTaskId[0x100]; /* 0x132c */
    char gcodeId[0x100];
} PrintRecord;
_Static_assert(sizeof(PrintRecord) == 0x152c, "stock size");

void ServerMessageLock(void); /* 0x13a98: the lock of the program: drawing and the queue's thread take turns */
void ServerMessageUnlock(void);                              /* 0x13ab4 */
SystemConfig GetSystemConfig(void);                          /* 0x13b70 */
UpdataPara GetUpdataPara(void);                              /* 0x13bac */
DeviceState GetDeviceState(void);                            /* 0x13be8 */
UpgradeEntry *GetOnlineUpgrades(void); /* 0x13c24: eight: printer, boards, two unused, four boxes */
UpgradeEntry *GetUsbUpgrades(void);                          /* 0x13c44 */
PrintRecord GetPrintRecord(void);                            /* 0x13c64: of the running print */
extern bool pagesReady; /* 0x12eca48: until then no news is shown */

void ServerMessageStart(void); /* 0x14330: the pages exist: all that is known goes to them */
SystemConfig GetConfig(void);                                /* 0x153ec: the same as GetSystemConfig */
int WaitForDeviceModel(void);                                /* 0x15428: 5 s for the settings, else the program ends */
bool IsFilamentMissing(void);                                /* 0x17988: at one of the two sensors */
int FilamentGrams(float length);                             /* 0x223a0: mm of 1.75 mm filament, 1 at least */
int ServerMessageInit(void *arg);                            /* 0x2572c: starts the three threads */
int SendMessageToServer(const void *message, size_t length); /* 0x258f8 */
int ServerMessageRelease(void);                              /* 0x259ac: closes the shared memories */
int GetPrinter(GetItem item, unsigned int length, const char *data); /* 0x2771c: a question */
void RefreshMaterialBox(void);                               /* 0x2cdd0: reads the CFS again and draws its page */
int SetPrinter(SetItem item, unsigned int length, const char *data); /* 0x2d330: a command */
int SetPrinterRefresh(unsigned char flag);                   /* 0x33470: a log line alone */
int SetPrinterBuzzer(unsigned char tone);                    /* 0x334b0 */
int SendFaultText(int code, const char *text);               /* 0x3364c */
void DisStartLaserTest(int step);                            /* 0x337e4 */
void DisStartAiDetectTest(int step);                         /* 0x33944 */
void FactoryTestControl(int what);                           /* 0x33aa4 */
void SaveDataCollection(int on); /* 0x34334: 1 writes the folders for pictures and point clouds, 0 removes them */

#endif
