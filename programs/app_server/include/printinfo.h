/* Information/printinfo.cpp of stock 1.1.8.0's app-server: the running print as the cloud sees it. GPLv3. */
#ifndef PRINTINFO_H
#define PRINTINFO_H

#include "MsgFrame.h"

void SetPrintLocalFile(bool local);
void RegisterPrintInfo();
void HandlePrintWork(MsgFrame *msg);
void HandleDelayImage(MsgFrame *msg);

#endif
