/* The home page, at rest and while printing: progress, temperatures, light, pause, resume, stop: display-server
 * 1.1.8.0's k1_horizontal_ui/ui_screen_PrintHome.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_PRINTHOME_H
#define UI_SCREEN_PRINTHOME_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "custom.h"

extern lv_obj_t *ui_screen_PrintHome; /* 0x1aba9c0 */

void ui_screen_PrintHome_screen_init(void);                 /* 0x176614 */
void PrintHomeLoad(void);                                   /* 0x17d780 */
void PrintHomeSetRetry(int type, int result);               /* 0x17dc54: answer to a try again under a fault */
void PrintHomeShowNozzleTemp(short current, short target);  /* 0x17e730 */
void PrintHomeShowBedTemp(short current, short target);     /* 0x17ea98 */
void PrintHomeShowChamberTemp(short current, short target); /* 0x17ee6c */
void PrintHomeShowLight(bool on);                           /* 0x17f138 */
void PrintHomeShowWifiLevel(int level);                     /* 0x17f240: dBm */
void PrintHomeShowExclude(bool there);                      /* 0x17f484: shows nothing any more */
void PrintHomeShowCamera(int there);                        /* 0x17f518 */
void PrintHomeShowTimes(int printed, int remaining, signed char percent, int total); /* 0x17fa10 */
void PrintHomeSetFile(char *path);                          /* 0x17fbb8: cuts the ending off */
void PrintHomeSetPicture(const char *picture, unsigned short startPixel, unsigned short endPixel, float modelHeight, float layerHeight);          /* 0x17fe74 */
void PrintHomeShowState(int state);                         /* 0x180094 */
bool IsNotPrinting(void);                                   /* 0x18076c: state 0, 3 to 6 and 10 */
bool IsPrintRunning(void);                                  /* 0x180808 */
bool IsPrintInPause(void);                                  /* 0x18083c */
bool IsPrintNone(void);                                     /* 0x180870: state 0 */
bool IsPrintOver(void);                                     /* 0x1808a4: state 0, 3, 4 and 5 */
bool IsPrintResuming(void);                                 /* 0x180918: state 10 and 12 */
void PrintHomeShowPowerLoss(int state);                     /* 0x180e50 */
bool PrintHomeIsStarting(void);                             /* 0x181094 */
void PrintHomeSetStarting(void);                            /* 0x1810b8: this print goes on without filament, ask no more */
void PrintHomeSetFilamentRunout(unsigned char runout, bool quiet);   /* 0x18118c */
void PrintHomeSetLayer(unsigned int layer);                 /* 0x1813b4 */
void PrintHomeShowPrepare(int stage); /* 0x181404: 1 to 99: what the printer does before the print */
bool IsPrintHomeShown(void);                                /* 0x181a10 */
void PrintHomeSetLowTempFilament(bool low);                 /* 0x181fac: a material that wants a cool chamber */
bool PrintHomeIsLowTempFilament(void);                      /* 0x182000 */
void PrintHomeShowCfs(void);                                /* 0x182060 */
void PrintHomeTouchTone(int off);                           /* 0x18244c: a touch sound unless `off` */
void PrintHomeShowCloud(void);                              /* 0x18255c: connected or not */
void PrintHomeShowUser(bool result, CloudUser user);         /* 0x182680 */
void PrintHomeShowLanguage(void);                           /* 0x1828e0 */
void PrintHomeClearCompleted(void);                         /* 0x182b34 */
void PrintHomeCloseCompleted(void);                         /* 0x182b5c */
void PrintHomeShowPrepareSteps(const int *steps, unsigned short count); /* 0x182bc0 */
void PrintHomeShowPrepareStep(short index);                 /* 0x183168 */
void PrintHomeShowDrying(int on);                           /* 0x183640: a CFS dries */

/* nobody calls these */
int PrintHomeIsChanging(void);                              /* 0x17dbd4: starts, pauses, resumes or stops */
void PrintHomeWatchNozzle(void);                            /* 0x17e4b8: at its target 20 times: no longer heating */
void PrintHomeWatchBed(void);                               /* 0x17e598 */
void PrintHomeStop(void);                                   /* 0x180a0c */
void PrintHomeNothing(int value);                           /* 0x1813e4 */
int PrintHomeGetUsedFilament(void);                         /* 0x1819cc */
const char *PrintHomeGetPicture(void);                      /* 0x1819f0 */
void ui_event_moduleTest(lv_event_t *e);                    /* 0x182410: a long press opens the module test */
bool PrintHomeIsKlipperGone(void);                          /* 0x182b70 */

#endif
