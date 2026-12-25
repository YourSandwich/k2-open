// Creality's cloud: the servers, one set for each region and test stage, and the paths of the requests.
#pragma once
#include <map>
#include <memory>
#include <string>

struct serverAddr {
    serverAddr(std::string url, std::string region, std::string storage, std::string files, std::string pictures, std::string mqtt)
    {
        this->url = url;
        this->region = region;
        this->storage = storage;
        this->files = files;
        this->pictures = pictures;
        this->mqtt = mqtt;
    }

    std::string url;
    std::string region;
    std::string storage;   // the object storage, and the two buckets in it
    std::string files;
    std::string pictures;
    std::string mqtt;
};

struct httpAddr {
    httpAddr()
    {
        registerDevice = "/api/cxy/v2/device/registerDevice";
        checkUpgrade = "/api/cxy/v2/firmware/checkUpgrade";
        storageAccess = "/api/cxy/v2/device/user/getAliyunSts";
        submitVideo = "/api/cxy/v2/device/submitVideoJwt";
        preCommitLog = "/api/cxy/v2/device/user/preCommitLog";
        ownerInfo = "/api/cxy/v2/device/user/onwerInfo";
        reportAiNotice = "/api/cxy/v2/device/user/reportAiNotice";
        localPrint = "/api/cxy/v2/device/user/localPrint";
        preSubmitTimelapse = "/api/cxy/v2/device/preSubmitTimelapse";
        materials = "/api/cxy/v2/slice/profile/official/material/printerParameter";
        localGcodeSubmit = "/api/cxy/v2/device/user/localGcodeSubmit";
        submitPicture = "/api/cxy/v2/device/user/submitH264JPG";
        userMaterials = "/api/cxy/v2/slice/profile/user/listJwt";
        printerTypeList = "/api/cxy/v2/device/printerTypeListNew";
        stemModelList = "/api/cxy/v3/stem/firmware/stemModelList";
        stemModelDetail = "/api/cxy/v3/stem/firmware/stemModelDetail";
    }

    std::string registerDevice;
    std::string checkUpgrade;
    std::string storageAccess;
    std::string submitVideo;
    std::string preCommitLog;
    std::string ownerInfo;
    std::string reportAiNotice;
    std::string localPrint;
    std::string preSubmitTimelapse;
    std::string materials;
    std::string localGcodeSubmit;
    std::string submitPicture;
    std::string userMaterials;
    std::string printerTypeList;
    std::string stemModelList;
    std::string stemModelDetail;
};

class serverInfo {
public:
    serverInfo();
    ~serverInfo();
    static std::shared_ptr<serverInfo> getInstance() { return m_instance; }
    serverAddr *get_curServerInfo() { return servers[curServer]; }
    std::string getRegisterDeviceUrl() { return servers[curServer]->url + http.registerDevice; }
    std::string getCheckUpgradeUrl() { return servers[curServer]->url + http.checkUpgrade; }
    std::string getStorageAccessUrl() { return servers[curServer]->url + http.storageAccess; }
    std::string getPreCommitLogUrl() { return servers[curServer]->url + http.preCommitLog; }
    std::string getOwnerInfoUrl() { return servers[curServer]->url + http.ownerInfo; }
    std::string getReportAiNoticeUrl() { return servers[curServer]->url + http.reportAiNotice; }
    std::string getLocalPrintUrl() { return servers[curServer]->url + http.localPrint; }
    std::string getPreSubmitTimelapseUrl() { return servers[curServer]->url + http.preSubmitTimelapse; }
    std::string getMaterialsUrl() { return servers[curServer]->url + http.materials; }
    std::string getLocalGcodeSubmitUrl() { return servers[curServer]->url + http.localGcodeSubmit; }
    std::string getSubmitPictureUrl() { return servers[curServer]->url + http.submitPicture; }
    std::string getUserMaterialsUrl() { return servers[curServer]->url + http.userMaterials; }
    std::string getPrinterTypeListUrl() { return servers[curServer]->url + http.printerTypeList; }
    std::string getStemModelListUrl() { return servers[curServer]->url + http.stemModelList; }
    std::string getStemModelDetailUrl() { return servers[curServer]->url + http.stemModelDetail; }
    void setCurServer(unsigned short server)
    {
        if (server <= 5)
            curServer = server;
    }

    std::map<int, serverAddr *> servers;
    httpAddr http;
    std::string productUrl;
    unsigned short curServer;

    static std::shared_ptr<serverInfo> m_instance;
};
