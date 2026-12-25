/* The commands of the LAN page: which function answers which name. web-server 1.1.8.0's DataManager/CommondProc.h, inline
 * parts from 0x29428, 0x51eac and 0xd1940. GPLv3. */
#ifndef COMMOND_PROC_H
#define COMMOND_PROC_H

#include <json-c/json.h>
#include <stdint.h>
#include <time.h>

#include <string>
#include <memory>
#include <functional>
#include <map>
#include <mutex>
#include <vector>

#include "SystemServer.pb-c.h"
#include "logc.h"
#include "multiColor/multiColor.h"

/* A command the page still waits for. */
class CmdInfo {
public:
    CmdInfo(int sockId, const std::string &cmd, uint16_t timeout) : m_cmd(cmd)
    {
        m_sockId = sockId;
        m_time = time(NULL);
        m_timeout = timeout;
    }

    int getSockId()
    {
        return m_sockId;
    }

    std::string getCmd()
    {
        return m_cmd;
    }

    int64_t getTime()
    {
        return m_time;
    }

    uint16_t getTimeout()
    {
        return m_timeout;
    }

private:
    int m_sockId;
    std::string m_cmd;
    int64_t m_time;
    uint16_t m_timeout;
};

class CmdList {
public:
    void add(const CmdInfo &cmd)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        m_cmds.push_back(cmd);
    }

    void checkTimeout()
    {
        if (m_cmds.size() == 0) {
            return;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        int64_t now = time(NULL);
        for (auto it = m_cmds.begin(); it != m_cmds.end();) {
            if (now - it->getTime() > it->getTimeout()) {
                logcImpl(1, __FILE__ ":61", "timeout cmd sockid: %d ,cmd:%s", it->getSockId(), it->getCmd().c_str());
                it = m_cmds.erase(it);
            } else {
                it++;
            }
        }
    }

    bool find(const std::string &cmd)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        for (size_t i = 0; i < m_cmds.size(); i++) {
            if (m_cmds[i].getCmd() == cmd) {
                return true;
            }
        }
        return false;
    }

    std::vector<CmdInfo> remove(const std::string &cmd)
    {
        std::vector<CmdInfo> removed;
        std::lock_guard<std::mutex> lock(m_mutex);
        for (auto it = m_cmds.begin(); it != m_cmds.end();) {
            if (it->getCmd() == cmd) {
                removed.push_back(*it);
                it = m_cmds.erase(it);
            } else {
                it++;
            }
        }
        return removed;
    }

private:
    std::vector<CmdInfo> m_cmds;
    std::mutex m_mutex;
};

class CommondProc {
public:
    CommondProc();

    ~CommondProc()
    {
    }

    static CommondProc *GetInstance()
    {
        if (m_instance == NULL) {
            m_instance = new CommondProc();
        }
        return m_instance;
    }

    void setForce(bool force)
    {
        m_force = force;
    }

    void removeLogs();
    char *exportLog();
    std::string exportLogInfo(const char *fileName);
    std::string getPrinterConfig();
    std::string setPrinterConfig(json_object *obj);
    std::string removeProbedMatrix();
    int removeVideo(std::string printId, std::string file);
    int renameVideo(std::string printId, std::string file, std::string target);
    std::string ratesToJson(std::string feedrate, std::string flowrate);
    std::string getGcodeFileList(const std::string &path);
    int sendExportLogState(int state, int progress);
    std::string setHostnameProc(json_object *obj, int sockId);
    void sendResponse(const std::string &cmd, int result, const std::string &msg);
    std::string positionToJson(std::string position);
    std::string getToken();
    std::string getMaterials();
    std::string getProbedMatrix();
    std::string getGcodeFiles(std::string path);
    std::string getHistory();
    std::string getElapseVideos();
    int setRfidResult(const WebControlPrint *result);
    std::string GetCmdProc(int sockId, const std::string &key, json_object *obj);
    std::string SetCmdProc(int sockId, const std::string &key, json_object *obj);
    std::string reqMaterialsProc(json_object *obj, int sockId);
    std::string reportDiskInfoProc(json_object *obj, int sockId);
    std::string fanProc(json_object *obj, int sockId);
    std::string fanCaseProc(json_object *obj, int sockId);
    std::string fanAuxiliaryProc(json_object *obj, int sockId);
    std::string nozzleTempControlProc(json_object *obj, int sockId);
    std::string boxTempControlProc(json_object *obj, int sockId);
    std::string bedTempControlProc(json_object *obj, int sockId);
    std::string stopProc(json_object *obj, int sockId);
    std::string pauseProc(json_object *obj, int sockId);
    std::string repoPlrStatusProc(json_object *obj, int sockId);
    std::string gcodeCmdProc(json_object *obj, int sockId);
    std::string setFeedratePctProc(json_object *obj, int sockId);
    std::string setFlowratePctProc(json_object *obj, int sockId);
    std::string setPositionProc(json_object *obj, int sockId);
    std::string autohomeProc(json_object *obj, int sockId);
    std::string enableSelfTestProc(json_object *obj, int sockId);
    std::string opGcodeFileProc(json_object *obj, int sockId);
    std::string setZOffsetProc(json_object *obj, int sockId);
    std::string motorLockProc(json_object *obj, int sockId);
    std::string heatersOffProc(json_object *obj, int sockId);
    std::string velocityLimitsProc(json_object *obj, int sockId);
    std::string accelerationLimitsProc(json_object *obj, int sockId);
    std::string cornerVelocityLimitsProc(json_object *obj, int sockId);
    std::string accelToDecelLimitsProc(json_object *obj, int sockId);
    std::string pressureAdvanceProc(json_object *obj, int sockId);
    std::string smoothTimeProc(json_object *obj, int sockId);
    std::string videoElapseProc(json_object *obj, int sockId);
    std::string nozzleMoveSnapshotProc(json_object *obj, int sockId);
    std::string videoElapseFrameProc(json_object *obj, int sockId);
    std::string videoElapseIntervalProc(json_object *obj, int sockId);
    std::string bedTempAutoPidProc(json_object *obj, int sockId);
    std::string nozzleTempAutoPidProc(json_object *obj, int sockId);
    std::string startAutoPidProc(json_object *obj, int sockId);
    std::string materialDetectProc(json_object *obj, int sockId);
    std::string powerLossSwProc(json_object *obj, int sockId);
    std::string resonanceTestProc(json_object *obj, int sockId);
    std::string manualLevelProc(json_object *obj, int sockId);
    std::string autoLevelProc(json_object *obj, int sockId);
    std::string restartKlipperProc(json_object *obj, int sockId);
    std::string restartFirmwareProc(json_object *obj, int sockId);
    std::string resetSystemProc(json_object *obj, int sockId);
    std::string exportLogProc(json_object *obj, int sockId);
    std::string linuxUpgradeProc(json_object *obj, int sockId);
    std::string mcuUpgradeProc(json_object *obj, int sockId);
    std::string lightSwProc(json_object *obj, int sockId);
    std::string setPrinterCfgProc(json_object *obj, int sockId);
    std::string rmProbedMatrixProc(json_object *obj, int sockId);
    std::string saveParaProc(json_object *obj, int sockId);
    std::string aiSwProc(json_object *obj, int sockId);
    std::string aiDetectionProc(json_object *obj, int sockId);
    std::string aiPausePrintProc(json_object *obj, int sockId);
    std::string aiFirstFloorProc(json_object *obj, int sockId);
    std::string deleteHistoryProc(json_object *obj, int sockId);
    std::string cleanErrProc(json_object *obj, int sockId);
    std::string ctrlVideoFilesProc(json_object *obj, int sockId);
    std::string excludeObjectsProc(json_object *obj, int sockId);
    std::string setSpeedModeProc(json_object *obj, int sockId);
    std::string hostnameProc(json_object *obj, int sockId);
    std::string ReqPrinterParaProc(json_object *obj, int sockId);
    std::string reqGcodeFileProc(json_object *obj, int sockId);
    std::string reqHistoryProc(json_object *obj, int sockId);
    std::string reqElapseVideoListProc(json_object *obj, int sockId);
    std::string reqOtaInfoProc(json_object *obj, int sockId);
    std::string reqPrinterCfgProc(json_object *obj, int sockId);
    std::string reqProbedMatrixProc(json_object *obj, int sockId);
    std::string reqPrintObjectsProc(json_object *obj, int sockId);
    std::string getTokenProc(json_object *obj, int sockId);

    void addFailNum()
    {
        m_failNum++;
        logcImpl(1, __FILE__ ":135", "failNum : %d\n", m_failNum);
    }

    void checkTimeout()
    {
        m_cmds.checkTimeout();
    }

    int isCmdRunning(int sockId, const std::string &cmd);
    std::string response(const std::string &cmd, int result, const std::string &msg);

private:
    bool m_force = false;
    int m_failNum;
    std::map<std::string, std::function<std::string(json_object *, int)>> m_getFunc;
    std::map<std::string, std::function<std::string(json_object *, int)>> m_setFunc;
    CmdList m_cmds;
    std::string m_token;
    static CommondProc *m_instance;
};

#endif
