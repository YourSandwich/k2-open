/* Filament presence for the print: master-server 1.1.7.0's Control/MaterialDetect.c, 1:1 reference. Function names
 * are ours (stock is stripped). GPLv3. */
#ifndef MATERIALDETECT_H
#define MATERIALDETECT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void MaterialDetectInit(void);
void MaterialDetectSetBoxEnable(bool enable);
void MaterialDetectSetBoxStatus(int status);
void MaterialDetectSetStatus(int status, int detector);
void MaterialDetectPrintStart(void);
void MaterialDetectPrintEnd(void);
int isNeedTcmd(void);
bool MaterialDetectGetBoxEnable(void);

#ifdef __cplusplus
}
#endif

#endif
