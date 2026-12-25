/* Answers of master-server that go on to the page as they come. web-server 1.1.8.0's DataManager/DataManager.h. Names are
 * ours. GPLv3. */
#ifndef DATA_MANAGER_H
#define DATA_MANAGER_H

#include <string>

#include "SystemServer.pb-c.h"

class DataManager {
public:
    DataManager();
    ~DataManager();

    static DataManager *GetInstance()
    {
        if (m_instance == NULL) {
            m_instance = new DataManager();
        }
        return m_instance;
    }

    int setResonanceResult(int result);
    int setPrintObjects(std::string text, bool excludable);
    int sumFile(std::string path);
    int setOtaInfo(const UpgradeInfoList *list);
    void sendJson(std::string text);

private:
    static DataManager *m_instance;
};

#endif
