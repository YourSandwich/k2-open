/* Function/darkUpgrade.h of stock 1.1.8.0's app-server: installs a newer version between two and four at night, when the switch for it is on. GPLv3. */
#ifndef DARKUPGRADE_H
#define DARKUPGRADE_H

#include <time.h>

#include <mutex>
#include <string>

#include "condTask.h"
#include "crealityCloud.h"
#include "deviceinfo.h"
#include "logc.h"
#include "systemconfig.h"
#include "upgrade.h"

#define DARK_UPGRADE_ITEMS 8

struct DarkUpgradeItem {
    DarkUpgradeItem() {}
    DarkUpgradeItem(const std::string &itemUrl, int itemForce, const std::string &itemVersion, UpgradeTarget_t itemType)
        : url(itemUrl), force(itemForce), version(itemVersion), type(itemType)
    {
    }
    ~DarkUpgradeItem() {}

    std::string url;
    int force;
    std::string version;
    UpgradeTarget_t type;
};

class darkUpgrade : public condTask
{
public:
    darkUpgrade() { setWaitSeconds(60); }
    ~darkUpgrade() {}
    void add(const DarkUpgradeItem &item)
    {
        std::lock_guard<std::mutex> lock(mutex);
        items[item.type] = item;
    }
    void remove(UpgradeTarget_t type)
    {
        std::lock_guard<std::mutex> lock(mutex);
        items[type] = DarkUpgradeItem("", 0, "", type);
    }
    int getNowHour()
    {
        time_t now = time(NULL);
        struct tm *local = localtime(&now);
        logcImpl(1, "Function/darkUpgrade.h:61", "getNowHour  = %d", local->tm_hour);
        return local->tm_hour;
    }
    int taskRun()
    {
        logcImpl(1, "Function/darkUpgrade.h:66", "darkUpgrade run mqtt = %d", GetCloudState());
        logcImpl(1, "Function/darkUpgrade.h:67", "darkUpgrade run deviceState = %d", GetDeviceState());
        if (GetCloudState() != 4) {
            return 0;
        }
        if (GetDeviceState() != 0) {
            return 0;
        }
        if (getNowHour() >= endHour || getNowHour() < startHour - 1) {
            setWaitSeconds(3600);
            return 0;
        }
        if (getNowHour() < startHour) {
            setWaitSeconds(60);
            return 0;
        }
        getNowHour();
        for (int i = 0; i < DARK_UPGRADE_ITEMS; i++) {
            std::lock_guard<std::mutex> lock(mutex);
            if (items[i].url.size() == 0) {
                continue;
            }
            if (AppUpgradeCmd(items[i].url, true, items[i].version, items[i].force) == 0) {
                logcImpl(1, "Function/darkUpgrade.h:87", "darkUpgrade run upgrade success type = %d", items[i].type);
                if (items[i].type == 0) {
                    dark = true;
                }
                setRunning(false);
                break;
            }
        }
        return 0;
    }
    bool isDark() { return dark; }
    void setDark(bool value) { dark = value; }
    int getFailNum() { return failNum; }
    void addFail()
    {
        if (items[0].force) {
            failNum++;
            logcImpl(1, "Function/darkUpgrade.h:103", "darkUpgrade failNum = %d,isForce = %d", failNum, items[0].force);
        }
    }
    int isForce() { return items[0].force; }

private:
    int startHour = 2;
    int endHour = 4;
    DarkUpgradeItem items[DARK_UPGRADE_ITEMS];
    std::mutex mutex;
    bool dark = false;
    int failNum = 0;
};

#endif
