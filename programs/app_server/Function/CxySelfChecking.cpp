/* Function/CxySelfChecking.cpp of stock 1.1.8.0's app-server, 0x2b688-0x2bd08: starts bed leveling and the vibration test one
 * after the other. Both move the printer. Names but the file's and the two in the log are ours. GPLv3. */
#include "CxySelfChecking.h"

#include <string.h>
#include <time.h>

#include <iostream>

#include "MsgFrame.h"
#include "MsgSend.h"
#include "ServerMessage.h"
#include "SystemServer.pb-c.h"
#include "crealityCloud.h"
#include "deviceinfo.h"
#include "logc.h"

#define LONGEST_CHECK 900 /* s */

std::shared_ptr<SelfChecking> SelfChecking::instance(new SelfChecking);

void SelfChecking::start(CheckingType type)
{
    AppControlPrint control = APP_CONTROL_PRINT__INIT;
    if (type == CHECKING_LEVEL) {
        control.has_autoleveling = 1;
        control.autoleveling = 1;
        SetAutoLeveling(1);
        SetChatteringOpt(0);
    } else if (type == CHECKING_RESONANCE) {
        control.has_chatteringopt = 1;
        control.chatteringopt = 1;
        SetChatteringOpt(1);
        SetAutoLeveling(0);
    }
    MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
    SendToManager(&frame, size);
    startTime = time(NULL);
}

void SelfChecking::setChecking(CheckingType type)
{
    logcImpl(1, "Function/CxySelfChecking.cpp:38", "setChecking type = %d,nowtype = %d", type, nowType);
    if (time(NULL) - startTime > LONGEST_CHECK) {
        if (nowType != CHECKING_NONE) {
            logcImpl(1, "Function/CxySelfChecking.cpp:43", "setChecking nowtime = %d,starttime = %d", time(NULL), startTime);
            endChecking(nowType);
        }
    }
    std::lock_guard<std::mutex> lock(mutex);
    if (nowType == type) {
        return;
    }
    if (!isWaiting(type)) {
        logcImpl(1, "Function/CxySelfChecking.cpp:53", "setChecking no find type");
        if (nowType == CHECKING_NONE) {
            nowType = type;
            start(type);
        } else {
            waiting.push_back(type);
        }
    } else {
        logcImpl(1, "Function/CxySelfChecking.cpp:62", "setChecking type already in list");
    }
}

void SelfChecking::endChecking(CheckingType type)
{
    std::lock_guard<std::mutex> lock(mutex);
    logcImpl(1, "Function/CxySelfChecking.cpp:68", "endChecking type = %d,nowtype = %d,checkingsize = %d", type, nowType,
             waiting.size());
    if (type != nowType) {
        logcImpl(2, "Function/CxySelfChecking.cpp:72", "endChecking tpyeinvalid type = %d,nowtype = %d,checkingsize = %d", type,
                 nowType, waiting.size());
        return;
    }
    if (waiting.size() > 0) {
        nowType = waiting[0];
        waiting.erase(waiting.begin());
        logcImpl(1, "Function/CxySelfChecking.cpp:80", "endChecking start new nowtype = %d,checkingsize = %d", nowType,
                 waiting.size());
        start(nowType);
    } else {
        logcImpl(1, "Function/CxySelfChecking.cpp:84", "endChecking empty end");
        nowType = CHECKING_NONE;
    }
}
