/* The printer's state as the page sees it: one named attribute for each value. web-server 1.1.8.0's
 * DataManager/AttributeProc.h, inline parts from 0x6f0b4. GPLv3. */
#ifndef ATTRIBUTE_PROC_H
#define ATTRIBUTE_PROC_H

#include <json-c/json.h>
#include <stdint.h>
#include <string.h>
#include <time.h>

#include <string>
#include <memory>
#include <map>

#include "JsonUtil.hpp"
#include "ShareStatePicture.h"
#include "SystemServer.pb-c.h"

class Attribute {
public:
    Attribute(const std::string &name, int delay)
    {
        m_changedAt = 0;
        m_name = name;
        m_delay = delay;
    }

    /* Puts the value into object. */
    virtual int get(json_object *object) = 0;
    /* Takes a new value; it goes into object at once when the attribute has no delay. */
    virtual int set(json_object *object, const void *value) = 0;
    /* Puts a value into object that changed longer than the delay ago. */
    virtual int getChanged(json_object *object) = 0;

    enum { NEVER = 0xffff }; /* as delay: goes out only with everything else */

protected:
    std::string m_name;
    uint64_t m_changedAt;
    uint64_t m_delay;
};

template <typename T>
class AttrAll : public Attribute {
public:
    AttrAll(const std::string &name, const T &value, int delay) : Attribute(name, delay)
    {
        m_value = value;
    }

    int get(json_object *object) override
    {
        m_changedAt = 0;
        return addJson(object, m_name, m_value);
    }

    int set(json_object *object, const void *value) override
    {
        if (m_value != *(const T *)value) {
            m_value = *(const T *)value;
            if (m_delay == 0) {
                if (object) {
                    return addJson(object, m_name, m_value);
                }
            } else if (m_delay != NEVER) {
                if (m_changedAt == 0) {
                    m_changedAt = time(NULL);
                }
            }
        }
        return 1;
    }

    int getChanged(json_object *object) override
    {
        if (m_changedAt != 0 && time(NULL) - m_changedAt > m_delay) {
            return get(object);
        }
        return -1;
    }

private:
    T m_value;
};

/* What other parts ask for, beside the attributes. */
struct PrinterState {
    int model;
    std::string gcodePath;
    std::string udiskPath;
    int printSpeed;
    int flow;
    ShareStateAxes position;
    ShareStateAxes homed;
    ShareStateAxes axisOffset;
    int faultCode;
    std::string faultText;
    bool hasCfs;
    std::string modelStr;
    std::string deviceName;
    int deviceStatus;
    int prepareStage;
    int printState;
};

class AttributeProc {
public:
    AttributeProc();
    ~AttributeProc()
    {
    }
    void initState();
    void addFeatures();
    void addAttribute(const std::string &name, int value, int delay);
    void addAttribute(const std::string &name, const std::string &value, int delay);
    void addAttribute(const std::string &name, const JsonObject &value, int delay);
    void setAttribute(const std::string &name, const void *value);
    std::shared_ptr<Attribute> findAttribute(const std::string &name);
    json_object *newChanges();
    std::string getChanged();
    std::string getAll();
    void setSystemConfig(SystemConfig config);
    void setUpdataPara(UpdataPara para);
    void setFault(int code, const char *text);
    void setDeviceState(DeviceState state);
    void setPrintId(const std::string &id);
    void setClientNum(int num);
    void setPrintWork(const PrintWorkInfo *info);
    void setDelayImagePrefer(const DelayImagePrefer *prefer);
    void setUpgradeState(const UpgradeInfoList *list);
    void setPowerLossPrefer(const PowerLossPrefer *prefer);
    void setAutoPidPrefer(const TempAutoPidPreferList *list);
    void setAutoLevelResult(const ReportAutoLevelRes *res);
    void setAiControlPrefer(const AiControlPrefer *prefer);
    void setPosition(const AxisPositionInfo *info);
    void sendChanges(json_object *changes);
    int getFeedState(int feedIn, int feedOut);

    static std::shared_ptr<AttributeProc> &GetInstance()
    {
        return m_instance;
    }

    PrinterState &getState()
    {
        return m_state;
    }

private:
    std::map<std::string, std::shared_ptr<Attribute>> m_attributes;
    PrinterState m_state;
    static std::shared_ptr<AttributeProc> m_instance;
};

#endif
