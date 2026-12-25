// src/cloudManager/cloudManager.cpp of stock libcrealitycloud.so 1.1.8.0, 0x1d428-0x2016c.
#include "internal/util.hpp"  // first, for the order of the functions
#include "internal/cloudManager.hpp"

#include <unistd.h>

#include <iostream>

#include "internal/httpServer.hpp"
#include "internal/userMaterial.hpp"
#include "logc.h"

std::shared_ptr<cloudManager> cloudManager::m_instance(new cloudManager);

cloudManager::~cloudManager()
{
    logcImpl(1, "src/cloudManager/cloudManager.cpp:14", "~cloudManager");
}

cloudManager::cloudManager()
{
    mqttState = 0;
    status = CREALITYCLOUD_IDLE;
    isStop = false;
    registerCount = 0;
}

void cloudManager::init()
{
    mqtt = cloudMqttServer::getInstance();
    server = serverInfo::getInstance();
    user = userInfo::getInstance();
    tb = tbInfo::getInstance();
    tb->init();
    video = uploadVideo::getInstance();
    log = uploadLog::getInstance();
    picture = uploadPicture::getInstance();
    commond = commondProc::getInstance();
    attribute = attributeProc::m_Instance;
}

int cloudManager::start(std::function<void(int)> callback)
{
    if (status != CREALITYCLOUD_IDLE)
        return 0;
    isStop = false;
    video->start();
    tb->getTbFromFile();
    user->getUserFromFile();
    stateCallback = callback;
    mqtt->RegisterConStateCb([this](int state) {
        if (isStop)
            return -1;
        return mqttStateNotify(state);
    });
    mqtt->RegisterRecvJsonCb([this](int id, std::string text) {
        if (isStop)
            return -1;
        return commond->AppParseMethod(text, id);
    });
    setState(CREALITYCLOUD_REGISTER);
    StartTask();
    return 0;
}

int cloudManager::stop()
{
    if (isStop)
        return 0;
    isStop = true;
    video->stop();
    mqtt->Stop();
    mqtt->RegisterConStateCb(nullptr);
    mqtt->RegisterRecvJsonCb(nullptr);
    if (status != CREALITYCLOUD_IDLE) {
        setState(CREALITYCLOUD_IDLE);
        StopTask();
        stateCallback = nullptr;
    }
    mqttState = 0;
    return 0;
}

int cloudManager::reset(CLOUD_SERVER_TYPE server)
{
    tb->reset();
    user->reset();
    this->server->setCurServer(server);
    std::function<void(int)> callback = stateCallback;
    stop();
    sleep(1);
    return start(callback);
}

void cloudManager::setState(CREALITYCLOUD_STATUS status)
{
    if (this->status == status)
        return;
    this->status = status;
    if (stateCallback)
        stateCallback(status);
}

int cloudManager::mqttStateNotify(int state)
{
    if (mqttState == state)
        return 0;
    if (state == CLOUD_MQTT_SUBSCRIBED) {
        setState(CREALITYCLOUD_CONNECTED);
        NotifyOne();
    } else if (state != CLOUD_MQTT_IDLE && mqttState == CLOUD_MQTT_SUBSCRIBED) {
        setState(CREALITYCLOUD_CONNECT);
        NotifyOne();
    }
    mqttState = state;
    return 0;
}

bool cloudManager::getTbInfo()
{
    bool isValid = tb->tbIsValid();
    if (isValid)
        return isValid;
    httpServer http;
    if (registerCount <= 10) {
        std::string answer = http.httpRegistorDevice();
        logcImpl(1, "src/cloudManager/cloudManager.cpp:172", "register device [%d] success %s\n", registerCount, answer.c_str());
        if (tb->parseTbInfo(answer) != 0) {
            logcImpl(1, "src/cloudManager/cloudManager.cpp:176", "register device error code: %d\n", tb->code);
        } else {
            registerCount++;
            isValid = true;
        }
    }
    return isValid;
}

int cloudManager::taskRun()
{
    switch (status) {
    case CREALITYCLOUD_REGISTER:
        interval = 30;
        if (getTbInfo()) {
            setState(CREALITYCLOUD_CONNECT);
            notified = true;
        }
        break;
    case CREALITYCLOUD_CONNECT:
        interval = 30;
        if (mqttState == CLOUD_MQTT_IDLE) {
            std::string token = tb->token;
            std::string uri = server->get_curServerInfo()->mqtt;
            mqtt->Start(token, uri);
        }
        break;
    case CREALITYCLOUD_CONNECTED:
        interval = 3;
        attribute->detectAllAttr(ATTR_TELEMETRY);
        attribute->detectAllAttr(ATTR_STATE);
        setState(CREALITYCLOUD_RUNNING);
        notified = true;
        break;
    case CREALITYCLOUD_RUNNING:
        interval = 1;
        attribute->detectTimeoutAttr(ATTR_TELEMETRY);
        attribute->detectTimeoutAttr(ATTR_STATE);
        break;
    default:
        break;
    }
    return 0;
}

std::vector<std::string> cloudManager::getUserMaterials(const std::string &path)
{
    std::vector<std::string> materials;
    if (isStop)
        return materials;
    userMaterial material(path);
    return material.getUserMaterials();
}
