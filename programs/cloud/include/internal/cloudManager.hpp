// Leads the connection to the cloud: registers the printer, starts MQTT and sends the values.
#pragma once
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "crealityCloud.h"
#include "internal/attributeProc.hpp"
#include "internal/cloudMqttServer.hpp"
#include "internal/commondProc.hpp"
#include "internal/condTask.hpp"
#include "internal/serverInfo.hpp"
#include "internal/tbInfo.hpp"
#include "internal/uploadFile.hpp"
#include "internal/uploadLog.hpp"
#include "internal/uploadVideo.hpp"
#include "internal/userInfo.hpp"

class cloudManager : public condTask {
public:
    cloudManager();
    ~cloudManager();
    static std::shared_ptr<cloudManager> getInstance() { return m_instance; }
    int taskRun() override;
    void init();
    int start(std::function<void(int)> callback);
    int stop();
    int reset(CLOUD_SERVER_TYPE server);
    std::vector<std::string> getUserMaterials(const std::string &path);

    template <typename T> void registorAttr(ATTR_TYPE type, const std::string &name, T value, int interval)
    {
        if (!isStop)
            attributeProc::m_Instance->registorAttr(type, name, value, interval);
    }
    void updateAttr(ATTR_TYPE type, const std::string &name, void *value)
    {
        if (!isStop)
            attributeProc::m_Instance->setAttr(type, name, value);
    }
    void changInterval(const std::string &name, int interval)
    {
        if (!isStop)
            attributeProc::m_Instance->changInterval(name, interval);
    }
    void responseCmd(int id, std::string &text)
    {
        if (!isStop)
            mqtt->ResponseRpc(text, id);
    }
    void sendAttr(std::string &text)
    {
        if (!isStop)
            mqtt->SendAttributes(text);
    }
    CLOUD_RESULT uploadLogStart(std::string &path, std::function<int(FileUploadState_t, int, void *)> onState, void *userData)
    {
        if (isStop)
            return CLOUD_RESULT_FAIL;
        if (log->upload_start(path, onState, userData) != 0)
            return CLOUD_RESULT_FAIL;
        return CLOUD_RESULT_OK;
    }
    std::string getLogId()
    {
        if (isStop)
            return "";
        return log->logId;
    }
    void uploadLogStop()
    {
        if (!isStop)
            log->isStop = true;
    }
    CLOUD_RESULT submitPicture(std::string &path, std::function<int(FileUploadState_t, int, void *)> onState, void *userData)
    {
        if (isStop)
            return CLOUD_RESULT_FAIL;
        if (picture->upload_start(path, onState, userData) != 0)
            return CLOUD_RESULT_FAIL;
        return CLOUD_RESULT_OK;
    }
    void startUploadVideo(UploadVideoOptions_t &options)
    {
        if (!isStop)
            video->StartUploadVideo(options);
    }
    std::string getUploadingVideoPath()
    {
        if (isStop)
            return "";
        UploadVideoOptions_t *option = video->getCurOption();
        if (option)
            return option->path;
        return "";
    }
    std::string getUploadedVideoId()
    {
        if (isStop)
            return "";
        return video->videoId;
    }

    int mqttState;
    CREALITYCLOUD_STATUS status;
    std::function<void(int)> stateCallback;
    bool isStop;
    unsigned short registerCount;
    std::shared_ptr<cloudMqttServer> mqtt;
    std::shared_ptr<tbInfo> tb;
    std::shared_ptr<userInfo> user;
    std::shared_ptr<serverInfo> server;
    std::shared_ptr<commondProc> commond;
    std::shared_ptr<attributeProc> attribute;
    std::shared_ptr<uploadVideo> video;
    std::shared_ptr<uploadLog> log;
    std::shared_ptr<uploadPicture> picture;

    static std::shared_ptr<cloudManager> m_instance;

private:
    void setState(CREALITYCLOUD_STATUS status);
    int mqttStateNotify(int state);
    bool getTbInfo();
};
