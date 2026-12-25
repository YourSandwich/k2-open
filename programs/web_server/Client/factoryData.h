/* Reports each print of a machine on Creality's own floor to their factory server. web-server 1.1.8.0's
 * Client/factoryData.h, inline parts from 0x6f440. GPLv3. */
#ifndef FACTORY_DATA_H
#define FACTORY_DATA_H

#include <stdlib.h>

#include <string>

#include "JsonUtil.hpp"

#include <map>
#include <vector>

#include "condTask.hpp"
#include "HttpClient.h"

struct FactoryReport {
    FactoryReport(const std::string &sn, const std::string &file, const std::string &time, const std::string &text,
                  const std::string &printTime, const std::string &code);

    void setErrorName(const std::string &name)
    {
        errorName = name;
    }

    /* Nothing calls it, so its text is unknown: the order of the library's functions in the program shows what it used. */
    bool isOtherError(const std::string &name) const
    {
        return errorName != name;
    }

    json_object *toJson();
    std::string toText();

    std::string dnNumber;
    std::string printDoc;
    std::string timeType;
    std::string textType;
    std::string printTime;
    std::string errorCode;
    std::string errorName;
};

class FactoryData : public condTask {
public:
    static FactoryData *GetInstance()
    {
        static FactoryData *instance = new FactoryData;
        static int atEnd = (atexit([] { delete instance; }), 0);
        (void)atEnd;
        return instance;
    }

    ~FactoryData()
    {
        stop();
        for (auto &report : m_reports) {
            delete report;
        }
        m_reports.clear();
    }

    int taskRun() override;
    int taskInit() override;
    void printStart(const std::string &file);
    void printEnd(bool isDone);
    void fault();
    void setType(int type);
    bool isOn();

private:
    std::string serverAddrByType();
    int getToken();
    int report(FactoryReport *report);
    FactoryReport *takeReport();
    std::string getSn();
    void clearReports();
    std::string timeText();
    void pausePrint(const std::string &reason);
    void stopPrint(const std::string &reason);
    void showText(const std::string &text);

    int m_connectTimeout = 30;
    int m_timeout = 10;
    int m_addrType = 2;
    int m_type = 0;
    std::string m_token;
    std::string m_fileName;
    bool m_isEnded = true;
    int m_lastFault = 0;
    std::string m_reason;
    std::mutex m_reasonMutex;
    std::vector<FactoryReport *> m_reports;
    std::mutex m_reportsMutex;
};

#endif
