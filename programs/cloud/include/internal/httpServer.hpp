// The requests to Creality's cloud over HTTPS.
#pragma once
#include <curl/curl.h>
#include <stdint.h>

#include <functional>
#include <memory>
#include <string>

#include "internal/cloudParam.hpp"

class serverInfo;

struct VideoAssociate_t {
    std::string mac;
    std::string unused;
    std::string printId;
    std::string deviceName;
    std::string md5;
    bool isManual;
    std::string name;
    uint64_t size;
};

class httpServer {
public:
    httpServer();
    int HttpDownloadFile(std::string &url, std::string &path, std::function<void(int)> progress);
    std::string httpRegistorDevice();
    std::string httpGetUpdateInfo(std::string &model, std::string &version, std::string &hardware, int type, const std::string &dn);
    std::string httpGetTmplyAuthorityInfo(std::string &token);
    std::string HttpGetPreSubmitTimelapse(std::string &token, VideoAssociate_t &video);
    std::string HttpCallRecordUploadLog2server(std::string &token, std::string &dn, std::string &md5);
    std::string HttpGetOwnerInfo(std::string &token);
    std::string HttpReportAiNotice(std::string &token, std::string &printId);
    std::string HttpLocalPrint(std::string &token, std::string &printId, std::string &fileName, std::string &model, std::string &md5);
    std::string HttpGetMaterials(std::string &body);
    std::string HttpGcodeSubmit(std::string &token, std::string &printId, std::string &fileName, std::string &model, std::string &md5);
    std::string HttpSubmitPicture(std::string &token, std::string &printId, std::string &deviceName, std::string &key);
    std::string HttpGetUserMaterials(std::string token, const std::string &type, const std::string &version);
    std::string HttpGetPrinterTypeList();
    std::string HttpGetStemModeList(const std::string &body);
    std::string HttpGetStemModeDetail(const std::string &id);

    std::shared_ptr<cloudParam> param;
    std::shared_ptr<serverInfo> server;

private:
    curl_slist *getCommonHearder(std::string requestId);
    std::string httpCommonReq(const std::string &method, std::string &url, const std::string &body, curl_slist *headers);
};
