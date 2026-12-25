// src/crealityCloud.cpp of stock libcrealitycloud.so 1.1.8.0, 0x15a38-0x1a020.
#include <string.h>

#include <iostream>

// This order gives the functions stock's places.
#include "internal/JsonInter.hpp"
#include "crealityCloud.h"
#include "internal/condTask.hpp"
#include "internal/cloudCurl.hpp"
#include "internal/util.hpp"
#include "internal/cloudUpgrade.hpp"
#include "internal/uploadFileNew.hpp"
#include "internal/cloudManager.hpp"
#include "internal/attributeProc.hpp"
#include "internal/commondProc.hpp"
#include "internal/httpServer.hpp"
#include "logc.h"

static bool isInit = false;

void printParam(CREALITYCLOUD_INIT_PARAM &param)
{
    printf("##############first\n");
    logcImpl(1, "src/crealityCloud.cpp:17", "init param filePath %s mac %s sn %s model %s", param.filePath.c_str(), param.mac.c_str(),
             param.sn.c_str(), param.model.c_str());
    logcImpl(1, "src/crealityCloud.cpp:18", "init param productionSn %s sysVersion %s hwVersion %s osVersion %s", param.productionSn.c_str(),
             param.systemVersion.c_str(), param.hardwareVersion.c_str(), param.osVersion.c_str());
    logcImpl(1, "src/crealityCloud.cpp:19", "init param server %d platform %s devType %d iotType %d", param.server, param.platform.c_str(),
             param.deviceType, param.iotType);
}

bool checkParam(CREALITYCLOUD_INIT_PARAM &param)
{
    printParam(param);
    if (param.filePath.empty() || param.mac.empty() || param.sn.empty() || param.model.empty() || param.productionSn.empty() ||
        param.systemVersion.empty() || param.hardwareVersion.empty() || param.osVersion.empty() || param.server > CLOUD_SERVER_5)
        return false;
    return true;
}

int crealitycloud_init(CREALITYCLOUD_INIT_PARAM &param)
{
    if (!checkParam(param))
        return 2;
    cloudParam::getInstance()->set_deviceinfo(param.sn, param.mac, param.model, param.productionSn);
    cloudParam::getInstance()->set_filepath(param.filePath);
    cloudParam::getInstance()->set_versioninfo(param.systemVersion, param.hardwareVersion, param.osVersion);
    cloudParam::getInstance()->set_language(param.language);
    cloudParam::getInstance()->set_platforminfo(param.platform, param.deviceType, param.iotType);
    serverInfo::getInstance()->setCurServer(param.server);
    cloudManager::getInstance()->init();
    isInit = true;
    return 0;
}

int crealitycloud_uninit()
{
    if (isInit) {
        crealitycloud_stop();
        isInit = false;
    }
    return 0;
}

int crealitycloud_start(std::function<void(int)> onStatus)
{
    if (!isInit)
        return 1;
    return cloudManager::getInstance()->start(onStatus) != 0 ? 1 : 0;
}

int crealitycloud_stop()
{
    if (!isInit)
        return 1;
    return cloudManager::getInstance()->stop() != 0 ? 1 : 0;
}

int crealitycloud_reset(CLOUD_SERVER_TYPE server)
{
    return cloudManager::getInstance()->reset(server) != 0 ? 1 : 0;
}

CREALITYCLOUD_STATUS crealitycloud_getstatus()
{
    return cloudManager::getInstance()->status;
}

void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, int value, int interval)
{
    cloudManager::getInstance()->registorAttr(type, name, value, interval);
}

void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, double value, int interval)
{
    cloudManager::getInstance()->registorAttr(type, name, value, interval);
}

void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, std::string value, int interval)
{
    cloudManager::getInstance()->registorAttr(type, name, value, interval);
}

void crealitycloud_registorattr(ATTR_TYPE type, const std::string &name, const JsonObject &value, int interval)
{
    cloudManager::getInstance()->registorAttr(type, name, value, interval);
}

void crealitycloud_updateattr(ATTR_TYPE type, const std::string &name, void *value)
{
    cloudManager::getInstance()->updateAttr(type, name, value);
}

void crealitycloud_changInterval(const std::string &name, int interval)
{
    cloudManager::getInstance()->changInterval(name, interval);
}

void crealitycloud_registorcmd(CMD_TYPE type, const std::string &name, std::function<int(int, json_object *, void *)> onCmd, void *userData)
{
    commondProc::getInstance()->RegistorCmd(type, name, onCmd, userData);
}

void crealitycloud_responsecmd(int id, std::string &text)
{
    if (isInit)
        cloudManager::getInstance()->responseCmd(id, text);
}

void crealitycloud_sendattr(std::string &text)
{
    if (isInit)
        cloudManager::getInstance()->sendAttr(text);
}

bool crealitycloud_check_upgrade(NewImageInfo *info, UpgradeTarget_t target)
{
    if (!isInit)
        return false;
    return cloudUpgrade::getInstance()->CheckForUpgrade(info, target);
}

int crealitycloud_start_upgrade(std::string &folder, NewImageInfo &info, UpgradeTarget_t target,
                                std::function<int(CloudDownloadState_t, int, UpgradeTarget_t, const std::string &)> onState)
{
    if (!isInit)
        return 1;
    return cloudUpgrade::getInstance()->UserStartUpgrade(folder, info, target, onState);
}

int crealitycloud_stop_upgrade()
{
    if (!isInit)
        return 1;
    return cloudUpgrade::getInstance()->UserCancelUpgrade();
}

int crealitycloud_upload_log(std::string &path, std::function<int(FileUploadState_t, int, void *)> onState, void *userData)
{
    if (!isInit)
        return 1;
    CLOUD_RESULT ret = cloudManager::getInstance()->uploadLogStart(path, onState, userData);
    return ret;
}

std::string crealitycloud_get_logid()
{
    if (!isInit)
        return "";
    return cloudManager::getInstance()->getLogId();
}

void crealitycloud_stopload_log()
{
    if (isInit)
        cloudManager::getInstance()->uploadLogStop();
}

int crealitycloud_submit_picture(std::string &path, std::function<int(FileUploadState_t, int, void *)> onState, void *userData)
{
    if (!isInit)
        return 1;
    CLOUD_RESULT ret = cloudManager::getInstance()->submitPicture(path, onState, userData);
    return ret;
}

CLOUD_RESULT crealitycloud_upload_video(UploadVideoOptions_t &options)
{
    if (!isInit)
        return CLOUD_RESULT_FAIL;
    cloudManager::getInstance()->startUploadVideo(options);
    return CLOUD_RESULT_OK;
}

std::string crealitycloud_get_uploading_videopath()
{
    if (!isInit)
        return "";
    return cloudManager::getInstance()->getUploadingVideoPath();
}

std::string crealitycloud_get_uploaded_videoid()
{
    if (!isInit)
        return "";
    return cloudManager::getInstance()->getUploadedVideoId();
}

void crealitycloud_set_printid(std::string &id)
{
    if (isInit)
        userInfo::getInstance()->setPrintId(id);
}

std::string crealitycloud_get_printid()
{
    if (!isInit)
        return "";
    return userInfo::getInstance()->printId;
}

std::string crealitycloud_get_jwttoken()
{
    if (!isInit)
        return "";
    return userInfo::getInstance()->token;
}

int crealitycloud_download_userinfo()
{
    if (!isInit)
        return 1;
    return userInfo::getInstance()->getUserInfoFromServer();
}

void crealitycloud_get_userinfo(std::string &nickName, std::string &userId, std::string &avatar, std::string &avatarFile)
{
    if (!isInit)
        return;
    nickName = userInfo::getInstance()->nickName;
    userId = std::to_string(userInfo::getInstance()->userId);
    avatar = userInfo::getInstance()->avatar;
    avatarFile = userInfo::getInstance()->avatarFile;
}

void crealitycloud_get_tbinfo(std::string &token, std::string &id, std::string &deviceName)
{
    if (!isInit)
        return;
    token = tbInfo::getInstance()->token;
    id = tbInfo::getInstance()->id;
    deviceName = tbInfo::getInstance()->deviceName;
}

std::string crealitycloud_local_print(std::string &workId, std::string &fileName, const std::string &thumbnail)
{
    std::string id;
    httpServer http;
    if (!isInit)
        return "";
    logcImpl(1, "src/crealityCloud.cpp:208", "HttpLocalPrint thumbnail:%s", thumbnail.c_str());
    if (!userInfo::getInstance()->token.empty()) {
        std::string md5;
        char text[256];
        memset(text, 0, sizeof(text));
        if (!thumbnail.empty() && util::getFileMD5((char *)thumbnail.c_str(), text))
            md5 = text;
        json_object *root = NULL, *result = NULL;
        if (!workId.empty()) {
            std::string answer = http.HttpLocalPrint(userInfo::getInstance()->token, workId, fileName, cloudParam::getInstance()->model, md5);
            logcImpl(1, "src/crealityCloud.cpp:219", "HttpLocalPrint ret:%s", answer.c_str());
            root = json_tokener_parse(answer.c_str());
            result = JsonInter::getobject(root, "result");
            id = JsonInter::getstring(result, "id");
        } else {
            id = crealitycloud_get_printid();
            std::string answer = http.HttpGcodeSubmit(userInfo::getInstance()->token, id, fileName, cloudParam::getInstance()->model, md5);
            logcImpl(1, "src/crealityCloud.cpp:228", "HttpGcodeSubmit ret:%s", answer.c_str());
            root = json_tokener_parse(answer.c_str());
            result = JsonInter::getobject(root, "result");
        }
        json_object *policy = JsonInter::getobject(result, "uploadPolicy");
        if (!md5.empty() && policy) {
            uploadFileNew upload;
            upload.upload(thumbnail, policy, NULL, NULL);
        }
        if (root)
            json_object_put(root);
    }
    if (id.empty() && !workId.empty())
        id = "local_" + workId;
    return id;
}

void crealitycloud_change_language(CloudLang_t language)
{
    cloudParam::getInstance()->set_language(language);
}

std::string crealitycloud_get_cur_server()
{
    return serverInfo::getInstance()->get_curServerInfo()->url;
}

std::string crealitycloud_get_user_server()
{
    if (!isInit)
        return "";
    return serverInfo::getInstance()->productUrl;
}

void crealitycloud_addtogethor(const std::string &name, std::vector<std::string> &others)
{
    attributeProc::m_Instance->addTogethor(name, others);
}

std::string crealitycloud_get_materials(std::string &body)
{
    if (!isInit)
        return "";
    httpServer http;
    return http.HttpGetMaterials(body);
}

std::string crealitycloud_get_stem_mode_list(const std::string &body)
{
    if (!isInit)
        return "";
    httpServer http;
    return http.HttpGetStemModeList(body);
}

std::string crealitycloud_get_stem_mode_detail(const std::string &id)
{
    if (!isInit)
        return "";
    httpServer http;
    return http.HttpGetStemModeDetail(id);
}

std::vector<std::string> crealitycloud_get_user_materials(const std::string &path)
{
    std::vector<std::string> materials;
    if (!isInit)
        return materials;
    return cloudManager::getInstance()->getUserMaterials(path);
}

int crealitycloud_download_file(std::string &url, std::string &path, std::function<void(int)> onProgress)
{
    httpServer http;
    if (!isInit)
        return 1;
    return http.HttpDownloadFile(url, path, onProgress);
}

int crealitycloud_download_file(cloudDownloadOptions_t &options)
{
    if (!isInit)
        return 1;
    return singleDowload::getInstance()->Start(options);
}
