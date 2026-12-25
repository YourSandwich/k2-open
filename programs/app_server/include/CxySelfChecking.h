/* Function/CxySelfChecking.cpp of stock 1.1.8.0's app-server: bed leveling and the vibration test, one after the other. GPLv3. */
#ifndef CXYSELFCHECKING_H
#define CXYSELFCHECKING_H

#include <time.h>

#include "ServerMessage.h"

#include <algorithm>
#include <memory>
#include <mutex>
#include <vector>

enum CheckingType { CHECKING_NONE, CHECKING_LEVEL, CHECKING_RESONANCE };

class SelfChecking
{
public:
    SelfChecking() { nowType = CHECKING_NONE; }
    static std::shared_ptr<SelfChecking> &GetInstance() { return instance; }
    void setChecking(CheckingType type);
    void endChecking(CheckingType type);

private:
    void start(CheckingType type);
    bool isWaiting(CheckingType type) { return !(std::find(waiting.begin(), waiting.end(), type) == waiting.end()); }

    std::vector<CheckingType> waiting;
    CheckingType nowType;
    std::mutex mutex;
    unsigned long long startTime;
    static std::shared_ptr<SelfChecking> instance;
};

#endif
