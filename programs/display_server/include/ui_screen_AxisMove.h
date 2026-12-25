/* Moves, extrusion, temperatures, fans, speed; the calibrations; the camera checks: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_AxisMove.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_AXISMOVE_H
#define UI_SCREEN_AXISMOVE_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "custom.h"

extern lv_obj_t *ui_screen_AxisMove; /* 0x207a2f8 */

void AxisMoveSelectTab(int tab);                           /* 0x12d6a4: 1 to 4; 2 filament, 4 calibration */
void ui_screen_AxisMove_screen_init(void);                 /* 0x12f794 */
void AxisMoveLoad(void);                                   /* 0x141890 */
void AxisMoveShowNozzleTemp(short current, short target);  /* 0x143aec */
void AxisMoveShowBedTemp(short current, short target);     /* 0x143cdc */
void AxisMoveShowChamberCurrentTemp(short current);        /* 0x143ecc */
void AxisMoveShowChamberTemp(short current, short target); /* 0x143fd4 */
void AxisMoveShowHomedAxes(bool x, bool y, bool z);        /* 0x14458c */
void AxisMoveSetMoveState(int state);                      /* 0x144958: X, Y, Z: 2 while it moves */
void AxisMoveSetExtruderState(int state);                  /* 0x1449d0: 2 while it moves */
void AxisMoveShowHomeResult(char result);                  /* 0x144ab0: '2' while it homes */
void AxisMoveShowPrintState(void);                         /* 0x145088: empty */
void AxisMoveShowLanguage(void);                           /* 0x1450a0: this and the next two */
void AxisMoveSetZDirection(unsigned char direction);       /* 0x145b0c */
void AxisMoveShowModelFan(unsigned char percent);          /* 0x145c08 */
void AxisMoveShowAuxiliaryFan(unsigned char percent);      /* 0x145d08 */
void AxisMoveShowCaseFan(unsigned char percent);           /* 0x145e08 */
void AxisMoveShowFanLanguage(void);                        /* 0x145f08 */
void AxisMoveNextFilamentStep(int result);                 /* 0x147b90: 1 done, 2 the nozzle is warm */
void AxisMoveRefreshFilament(void);                        /* 0x147ca0: which buttons a state of the print allows */
void AxisMoveShowFilamentTemp(const char *current, const char *target); /* 0x147e00 */
void AxisMoveShowFilamentStep(int action, int step);                    /* 0x147f10: action 1 loading, 2 unloading */
void AxisMoveShowFilamentLanguage(void);                                /* 0x148098 */
int AxisMoveGetFilamentAction(void);                                    /* 0x148924: 0 none, 1 loading, 2 unloading */
void AxisMoveShowPrintSpeed(void);                                      /* 0x14991c */
void AxisMoveShowAiSwitches(AiState state);                             /* 0x149b04 */
void AxisMoveShowFanSwitch(bool on);                                    /* 0x149ec0: any fan runs */
void AxisMoveShowBedWait(bool on);                                      /* 0x149f40 */
void AxisMoveCheckBeltTension(void);        /* 0x14b300: ticks it in the list of calibrations */
void AxisMoveCheckCutter(void);             /* 0x14b340 */
void AxisMoveCheckInputShaping(void);       /* 0x14b380 */
void AxisMoveUncheckAll(void);              /* 0x14b3c0 */
void AxisMoveShowNozzleFilament(bool full); /* 0x14b724 */
bool IsFilamentSensorEmpty(void);           /* 0x14b960 */

/* nobody calls these */
void AxisMoveModelFanEvent(lv_event_t *e);   /* 0x12d9d0 */
void AxisMoveNozzleTempEvent(lv_event_t *e); /* 0x12e7bc */
void AxisMoveBedTempEvent(lv_event_t *e);    /* 0x12e7f8 */
void AxisMoveOpenFilament(void);             /* 0x1418cc */
void AxisMoveAllowAxes(char axes);           /* 0x1447dc */
void AxisMoveLockButtons(void);              /* 0x144bbc */
void AxisMoveEmpty(void);                    /* 0x149e98 */
void AxisMoveCheckLeveling(void);            /* 0x14b2c0 */
void AxisMoveHideSettings(void);             /* 0x14beb8 */

#endif
