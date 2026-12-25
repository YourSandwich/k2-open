/* The commands and questions of the pages, one function per button or value: a text for one item number of
 * SetPrinter or GetPrinter: display-server 1.1.8.0's custom/lvgl_cmd.c, by stock entry. Names are ours: stock is
 * stripped. GPLv3. */
#ifndef LVGL_CMD_H
#define LVGL_CMD_H

#include <stdbool.h>

void CmdTouchTone(void);                                         /* 0x44c48: sound of a touch */
/* an item to SetPrinter when `set`, else to GetPrinter */
int CmdSend(unsigned char item, const char *data, int length, bool set); /* 0x44c60 */
void CmdMatchColors(const char *pairs); /* 0x44d00: slots of the file to slots of the CFS: "T1A=T1B " */
void CmdSetHeaterTemp(unsigned short temp, bool bed);            /* 0x44d40: nozzle or bed */
void CmdSetChamberTemp(unsigned short temp);                     /* 0x44dd4 */
void CmdSetModelFan(unsigned char percent);                      /* 0x44e48: 100 at most, as the next two */
void CmdSetCaseFan(unsigned char percent);                       /* 0x44ed0 */
void CmdSetAuxiliaryFan(unsigned char percent);                  /* 0x44f58 */
void CmdSetLight(bool on);                                       /* 0x44fe0 */
void CmdMoveAxis(unsigned int axis, bool plus, float distance, int feedrate); /* 0x45064: axis 1 to 4: X, Y, Z, E */
void CmdMoveExtruder(bool plus, float distance, int feedrate);   /* 0x451f0: the E move alone, as an axis move */
void CmdHome(bool x, bool y, bool z);                            /* 0x4528c */
/* list 1 and 2: gcode files, 3: printed files */
void CmdStartPrint(unsigned short id, int list, unsigned char calibrate); /* 0x453b8 */
void CmdPausePrint(void);                                        /* 0x454f8 */
void CmdStopPrint(void);                                         /* 0x4552c */
void CmdResumePrint(void);                                       /* 0x45560 */
void CmdResumeAfterPowerLoss(void);                              /* 0x45594 */
void CmdStopAfterPowerLoss(void);                                /* 0x455c8 */
int CmdSetZOffset(float offset);                                 /* 0x455fc: always 1 */
void CmdMeasureBed(void);                                        /* 0x45674: no page calls it */
void CmdSetPrintSpeed(unsigned short percent);                   /* 0x456bc */
void CmdSetPrintFlow(unsigned short percent);                    /* 0x45730 */
void CmdQuitScreenSaver(void);                                   /* 0x457a4: no page calls it */
void CmdSetVideoInterval(unsigned char seconds);                 /* 0x457d8: time-lapse */
void CmdSetVideoFrameRate(int frames);                           /* 0x45844 */
void CmdSetVideoSwitch(bool on);                                 /* 0x458ac */
void CmdSetVideoLocation(unsigned char location);                /* 0x45930: a digit as a character */
void CmdSaveParameters(void);                                    /* 0x459a0 */
void CmdSetLanguage(int language);                               /* 0x459d4 */
void CmdMotorsOff(void);                                         /* 0x45a44 */
void CmdSetAiSwitch(bool on);                                    /* 0x45a90 */
void CmdSetAiFlowCheck(bool on);                                 /* 0x45b28 */
void CmdSetAiFlowCalibration(bool on);                           /* 0x45bc0: flow_Em_Detect */
void CmdSetBedWait(bool on);                                     /* 0x45c58: wait until the whole bed is warm */
void CmdSetAiPausePrint(bool on);                                /* 0x45cf0 */
void CmdSetAiFirstLayer(bool on);                                /* 0x45d88 */
void CmdSetCfsFilamentDetect(bool on);                           /* 0x45e20 */
void CmdSetCfsCheckOnStart(bool on);                             /* 0x45e88 */
void CmdSetCfsCapacityUpdate(bool on);                           /* 0x45ef0 */
void CmdSetCfsAutoRefill(bool on);                               /* 0x45f58 */
void CmdClearFault(void);                                        /* 0x45fc0 */
void CmdClearFaultCode(unsigned short code);                     /* 0x4600c: the fault of the dialog */
void CmdSendFaultText(int code, const char *text); /* 0x46078: a fault is shown: number and the dialog's text */
void CmdRestart(int what); /* 0x460a4: 1 Klipper, 2 firmware; 3 try the CFS again, 4 the motors, 5 clear the CFS */
void CmdStartBeltTension(void);                                  /* 0x4615c */
void CmdEnableCfs(bool on);                                      /* 0x46190: for the next print */
void CmdUpgradeBoxesFromUsb(unsigned char boxes);                /* 0x461f8: a bit per box */
void CmdUpgradeBoxesOnline(unsigned char boxes);                 /* 0x46260 */
void CmdSetQuietMode(signed char on);                            /* 0x462c8 */
void CmdClearMaintenance(const char *group, const char *item);   /* 0x46334: a part was cleaned or replaced */
void CmdSetNozzleDiameter(float diameter);                       /* 0x46410 */
void CmdSetAgreePrivacy(unsigned char agree);                    /* 0x46484 */
void CmdSetDataCollect(unsigned char on);                        /* 0x464ec */
void CmdCalibrateZAxes(void);                                    /* 0x46554: both screws of the bed */
void CmdSetSmartLight(bool on);                                  /* 0x4659c */
void CmdUpgradeOnline(void);                                     /* 0x46618: the printer itself */
void CmdSetDarkUpgrade(bool on);                                 /* 0x46660: update by itself */
void CmdSetAutoDry(unsigned char box, unsigned char chamber);    /* 0x466dc: chamber 0: off */
void CmdStartDry(unsigned char box, unsigned char chamber, unsigned short temp, int time); /* 0x46758 */
/* a running drying */
void CmdChangeDry(unsigned char box, unsigned char chamber, unsigned short temp, int time); /* 0x4681c */
void CmdStopDry(unsigned char box, unsigned char chamber);       /* 0x468e0 */
void CmdGetTemps(void);                                          /* 0x4695c: no page calls it */
void CmdGetFans(void);                                           /* 0x46980 */
void CmdGetQuietMode(void);                                      /* 0x469b4 */
void CmdGetFanSpeeds(void);                                      /* 0x469e8: as measured */
void CmdGetLight(void);                                          /* 0x46a1c */
void CmdGetWifi(void);                                           /* 0x46a50 */
void CmdGetPrintState(void);                                     /* 0x46a84 */
void CmdGetPrintProgress(void);                                  /* 0x46ab8 */
void CmdListFiles(bool local); /* 0x46aec: internal memory or USB stick, sorted by 2 */
void CmdListParentFolder(unsigned char sort);                    /* 0x46b74 */
void CmdListFolder(unsigned short id, unsigned char sort);       /* 0x46be8 */
void CmdListSorted(unsigned char sort);                          /* 0x46c6c: the same folder again */
int CmdGetFiles(unsigned short first, unsigned char count);      /* 0x46cd8: entries of the list */
void CmdListPrintedFiles(void);                                  /* 0x46d90 */
void CmdGetPrintedFiles(unsigned short first, unsigned char count); /* 0x46ddc */
void CmdGetFileDetails(unsigned short id);                       /* 0x46e94 */
int CmdGetZOffset(void);                                         /* 0x46f18: no page calls it */
void CmdGetPrintFlow(void);                                      /* 0x46f40: no page calls it */
void CmdGetPrintSpeed(void);                                     /* 0x46f64 */
void CmdGetCameras(void);                                        /* 0x46f88: which there are */
void CmdListVideos(void);                                        /* 0x46fbc */
void CmdGetVideos(unsigned short first, unsigned char count);    /* 0x47008 */
void CmdGetVideoInterval(void); /* 0x470c0: this and the next three ask for all of them */
void CmdGetVideoFrameRate(void);                                 /* 0x470f4 */
void CmdGetVideoSwitch(void);                                    /* 0x47128 */
void CmdGetVideoLocation(void);                                  /* 0x4715c */
void CmdGetHomedAxes(void);                                      /* 0x47190 */
void CmdGetCurrentPrint(void); /* 0x471b4: name, picture and times of the running print */
void CmdGetMaterialState(void);                                  /* 0x47200 */
void CmdGetLanguage(void);                                       /* 0x47234 */
void CmdGetServiceCode(void);                                    /* 0x47258: the QR code of the service; no page calls these five */
void CmdGetBindingCode(void);                                    /* 0x4728c: the QR code to bind the printer */
void CmdGetAiSettings(void);                                     /* 0x472c0: all of them */
void CmdGetNothing1(void);                                       /* 0x472f4: empty */
void CmdGetNothing2(void);                                       /* 0x4730c: empty */
void CmdGetCfsFilamentDetect(void);                              /* 0x47324 */
void CmdGetCfsCheckOnStart(void);                                /* 0x47358 */
void CmdGetCfsCapacityUpdate(void);                              /* 0x4738c: no page calls it */
void CmdGetCfsAutoRefill(void);                                  /* 0x473c0 */
void CmdGetCfs(void);                                            /* 0x473f4: boxes and slots */
void CmdGetCfsSensors(unsigned char boxes);                      /* 0x47428 */
void CmdAskBinding(void);                                        /* 0x47480: has the printer still its account */
void CmdGetBoxUpgradeUsb(unsigned char boxes);                   /* 0x474b4 */
void CmdGetBoxUpgradeOnline(unsigned char boxes);                /* 0x47538 */
void CmdGetMaintenance(void);                                    /* 0x475bc */
void CmdGetNozzleDiameter(void);                                 /* 0x475f0 */
void CmdGetFileScan(void);                                       /* 0x47624: percent of reading the file lists */
void CmdListSortedBy(unsigned char sort); /* 0x47658: as CmdListSorted, the digit as a character */
void CmdGetWifiState(void);                                      /* 0x476c4: the same question as CmdGetWifi */
void CmdGetNetworks(void);                                       /* 0x476f8 */
void CmdGetBedWait(void);                                        /* 0x4772c */
void CmdGetSmartLight(void);                                     /* 0x47760 */
void CmdGetDarkUpgrade(void);                                    /* 0x47794: no page calls it */

#endif
