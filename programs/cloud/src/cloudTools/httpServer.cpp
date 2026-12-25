// src/cloudTools/httpServer.cpp of stock libcrealitycloud.so 1.1.8.0, 0x26610-0x292f0.
#include "internal/httpServer.hpp"
#include "internal/serverInfo.hpp"

#include <fstream>
#include <iostream>

#include "internal/JsonInter.hpp"
#include "internal/cloudCurl.hpp"
#include "internal/userInfo.hpp"
#include "internal/util.hpp"
#include "logc.h"

curl_slist *httpServer::getCommonHearder(std::string requestId)
{
    curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json; charset=UTF-8");
    headers = curl_slist_append(headers, ("__CXY_BRAND_: " + param->brand).c_str());
    headers = curl_slist_append(headers, ("__CXY_OS_VER_: " + param->osVersion).c_str());
    headers = curl_slist_append(headers, ("__CXY_OS_LANG_: " + std::to_string(param->language)).c_str());
    headers = curl_slist_append(headers, ("__CXY_PLATFORM_: " + param->platform).c_str());
    headers = curl_slist_append(headers, ("__CXY_DUID_: " + param->sn).c_str());
    headers = curl_slist_append(headers, ("__CXY_APP_VER_: " + param->systemVersion).c_str());
    headers = curl_slist_append(headers, ("__CXY_APP_CH_: " + param->vendor).c_str());
    headers = curl_slist_append(headers, ("__CXY_APP_ID_: " + param->productName).c_str());
    headers = curl_slist_append(headers, ("__CXY_REQUESTID_: " + requestId).c_str());
    headers = curl_slist_append(headers, ("__CXY_TIMEZONE_: " + std::to_string(util::get_timezone())).c_str());
    return headers;
}

httpServer::httpServer()
{
    param = cloudParam::getInstance();
    server = serverInfo::getInstance();
}

std::string httpServer::httpCommonReq(const std::string &method, std::string &url, const std::string &body, curl_slist *headers)
{
    std::string answer;
    cloudCurl curl(method, url, body, headers, {});
    curl.setWriteCb(&answer, [this](void *user, void *data, int length) {
        std::string *answer = (std::string *)user;
        *answer += std::string((char *)data, length);
        return length;
    });
    if (curl.curlRun() == 0)
        return answer;
    return "";
}

int httpServer::HttpDownloadFile(std::string &url, std::string &path, std::function<void(int)> progress)
{
    std::ofstream file(path, std::ios::out);
    if (!file.is_open()) {
        logcImpl(2, "src/cloudTools/httpServer.cpp:184", "Failed to open file: %s", path.c_str());
        return -1;
    }
    cloudCurl curl("GET", url, "", NULL, {});
    curl.setWriteCb(&file, [](void *user, void *data, int length) {
        ((std::ofstream *)user)->write((char *)data, length);
        return length;
    });
    if (progress) {
        curl.setProgressCb(&progress, [](void *user, int percent) {
            std::function<void(int)> progress = *(std::function<void(int)> *)user;
            progress(percent);
            return 0;
        }, true);
    }
    int ret = curl.curlRun();
    return ret != 0 ? -1 : 0;
}

std::string httpServer::httpRegistorDevice()
{
    std::string url = server->getRegisterDeviceUrl();
    std::string random = util::get_randstring();
    json_object *root = json_object_new_object();
    JsonInter::add(root, "iotType", param->iotType);
    JsonInter::add(root, "mac", param->mac);
    JsonInter::add(root, "sign", util::get_tbsignstring(param->mac, random, param->productSecret));
    JsonInter::add(root, "type", param->deviceType);
    JsonInter::add(root, "printerName", param->model);
    JsonInter::add(root, "factorySN", param->productionSn);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, getCommonHearder(random));
}

std::string httpServer::httpGetUpdateInfo(std::string &model, std::string &version, std::string &hardware, int type, const std::string &dn)
{
    std::string url = server->getCheckUpgradeUrl();
    json_object *root = json_object_new_object();
    JsonInter::add(root, "type", type);
    JsonInter::add(root, "printerIntName", model);
    JsonInter::add(root, "version", version);
    JsonInter::add(root, "hardwareVersion", hardware);
    if (!dn.empty())
        JsonInter::add(root, "dn", dn);
    if (type == 27)
        JsonInter::add(root, "cfsModel", model);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    logcImpl(1, "src/cloudTools/httpServer.cpp:80", "httpGetUpdateInfo body:%s\n", body.c_str());
    curl_slist *headers = getCommonHearder(util::get_randstring());
    std::string token = userInfo::getInstance()->token;
    uint64_t userId = userInfo::getInstance()->userId;
    if (!token.empty()) {
        headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
        headers = curl_slist_append(headers, ("__CXY_UID_: " + std::to_string(userId)).c_str());
    }
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::httpGetTmplyAuthorityInfo(std::string &token)
{
    std::string url = server->getStorageAccessUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    std::string body = "{}";
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpGetPreSubmitTimelapse(std::string &token, VideoAssociate_t &video)
{
    std::string url = server->getPreSubmitTimelapseUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    json_object *root = json_object_new_object();
    json_object_object_add(root, "mac", json_object_new_string(video.mac.c_str()));
    json_object_object_add(root, "printId", json_object_new_string(video.printId.c_str()));
    json_object_object_add(root, "deviceName", json_object_new_string(video.deviceName.c_str()));
    json_object_object_add(root, "md5", json_object_new_string(video.md5.c_str()));
    json_object_object_add(root, "manually", json_object_new_boolean(video.isManual));
    json_object_object_add(root, "name", json_object_new_string(video.name.c_str()));
    json_object_object_add(root, "size", json_object_new_uint64(video.size));
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpCallRecordUploadLog2server(std::string &token, std::string &dn, std::string &md5)
{
    std::string url = server->getPreCommitLogUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    json_object *root = json_object_new_object();
    json_object_object_add(root, "dn", json_object_new_string(dn.c_str()));
    json_object_object_add(root, "md5", json_object_new_string(md5.c_str()));
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpGetOwnerInfo(std::string &token)
{
    std::string url = server->getOwnerInfoUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    std::string body = "{}";
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpReportAiNotice(std::string &token, std::string &printId)
{
    std::string url = server->getReportAiNoticeUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    json_object *root = json_object_new_object();
    json_object *methods = json_object_new_array();
    json_object_array_add(methods, json_object_new_int(1));
    JsonInter::add(root, "printId", printId);
    JsonInter::add(root, "notifyMethods", methods);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpLocalPrint(std::string &token, std::string &printId, std::string &fileName, std::string &model, std::string &md5)
{
    std::string url = server->getLocalPrintUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    json_object *root = json_object_new_object();
    json_object *printer = json_object_new_object();
    std::string name = model;
    name = name.substr(name.find('-') + 1);
    JsonInter::add(printer, "internalName", model);
    JsonInter::add(printer, "name", name);
    JsonInter::add(printer, "type", 1);
    JsonInter::add(root, "printer", printer);
    JsonInter::add(root, "localPrintId", printId);
    JsonInter::add(root, "fileName", fileName);
    if (!md5.empty())
        JsonInter::add(root, "thumbnailMd5", md5);
    JsonInter::add(root, "type", 1);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpGetMaterials(std::string &body)
{
    std::string url = server->getMaterialsUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpGcodeSubmit(std::string &token, std::string &printId, std::string &fileName, std::string &model, std::string &md5)
{
    std::string url = server->getLocalGcodeSubmitUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    json_object *root = json_object_new_object();
    json_object *printer = json_object_new_object();
    std::string name = model;
    name = name.substr(name.find('-') + 1);
    JsonInter::add(printer, "internalName", model);
    JsonInter::add(printer, "name", name);
    JsonInter::add(printer, "type", 1);
    JsonInter::add(root, "printer", printer);
    JsonInter::add(root, "printId", printId);
    JsonInter::add(root, "fileName", fileName);
    if (!md5.empty())
        JsonInter::add(root, "thumbnailMd5", md5);
    JsonInter::add(root, "type", 1);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpSubmitPicture(std::string &token, std::string &printId, std::string &deviceName, std::string &key)
{
    std::string url = server->getSubmitPictureUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    json_object *root = json_object_new_object();
    JsonInter::add(root, "printId", printId);
    JsonInter::add(root, "deviceName", deviceName);
    JsonInter::add(root, "h264JPGFileKey", key);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpGetUserMaterials(std::string token, const std::string &type, const std::string &version)
{
    std::string url = server->getUserMaterialsUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    headers = curl_slist_append(headers, ("__CXY_JWTOKEN_: " + token).c_str());
    json_object *root = json_object_new_object();
    JsonInter::add(root, "type", type);
    JsonInter::add(root, "version", version);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpGetPrinterTypeList()
{
    std::string url = server->getPrinterTypeListUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    return httpCommonReq("POST", url, "{}", headers);
}

std::string httpServer::HttpGetStemModeList(const std::string &body)
{
    std::string url = server->getStemModelListUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    logcImpl(1, "src/cloudTools/httpServer.cpp:275", "HttpGetStemModeList url:%s\n body:%s", url.c_str(), body.c_str());
    return httpCommonReq("POST", url, body, headers);
}

std::string httpServer::HttpGetStemModeDetail(const std::string &id)
{
    std::string url = server->getStemModelDetailUrl();
    curl_slist *headers = getCommonHearder(util::get_randstring());
    json_object *root = json_object_new_object();
    JsonInter::add(root, "modelGroupId", id);
    std::string body = json_object_to_json_string_ext(root, 0);
    json_object_put(root);
    logcImpl(1, "src/cloudTools/httpServer.cpp:287", "HttpGetStemModeDetail url:%s\n body:%s", url.c_str(), body.c_str());
    return httpCommonReq("POST", url, body, headers);
}
