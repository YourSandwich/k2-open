/* Empty-print detection for CFS prints: master-server 1.1.7.0's Control/EmptyPrintDetect.c, 1:1 reference. Names
 * follow stock's log texts ("SetMileage", "SetBoxId", "SetUseUp", "set"). GPLv3. */
#ifndef EMPTYPRINTDETECT_H
#define EMPTYPRINTDETECT_H

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

void EmptyPrintDetectSet(bool enable);
void EmptyPrintDetectReset(void);
void EmptyPrintDetectStart(void);
void EmptyPrintDetectStop(void);
void EmptyPrintDetectSetPos(int e, int x, int y);
void EmptyPrintDetectSetMileage(int boxId, double mileage);
void EmptyPrintDetectSetBoxId(int boxId);
void EmptyPrintDetectSetUseUp(char useUp);
int EmptyPrintDetectGetBoxId(void);
bool EmptyPrintDetectIsReported(void);

#ifdef __cplusplus
}
#endif

#endif
