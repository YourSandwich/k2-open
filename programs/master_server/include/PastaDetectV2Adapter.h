/* What AppPrint.c asks master-server 1.1.8.0's Control/PastaDetectV2Adapter.c. Names are ours (stock is stripped).
 * GPLv3. */
#ifndef PASTADETECTV2ADAPTER_H
#define PASTADETECTV2ADAPTER_H

#include "AiDetectModule.h"
#include "PastaDetectV2.h"

void PastaDetectV2AdapterThresholds(int level, PastaDetectV2Thresholds *thresholds); /* 0x41b64 */
void PastaDetectV2AdapterConditions(bool switchOn, bool aiIdle, PastaDetectV2Conditions *conditions); /* 0x41c28 */
/* 0x41f7c: count hits of the camera program's list; copyImages keeps the pictures of a hit. */
void PastaDetectV2AdapterResult(const AiDetection *detections, int count, float threshold, bool copyImages, int kind,
                                PastaDetectV2Result *result);

#endif
