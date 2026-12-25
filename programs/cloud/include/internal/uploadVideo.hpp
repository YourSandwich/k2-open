// Sends timelapse videos to Alibaba Cloud's video service, one after the other.
#pragma once
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "crealityCloud.h"
#include "internal/tbInfo.hpp"
#include "internal/userInfo.hpp"
#include "internal/vodApi.hpp"

// Keys to the video service that the cloud lends for one upload.
struct vodAuthority {
    std::string regionId;
    std::string accessKeyId;
    std::string accessKeySecret;
    std::string securityToken;
};

class uploadVideo {
public:
    uploadVideo();
    ~uploadVideo();
    static std::shared_ptr<uploadVideo> getInstance() { return m_instance; }
    void start();
    void stop();
    void StartUploadVideo(UploadVideoOptions_t &options);
    UploadVideoOptions_t *getCurOption()
    {
        if (options.empty())
            return NULL;
        return &options[0];
    }

    std::vector<UploadVideoOptions_t> options;
    std::mutex mutex;
    std::string path;
    std::string name;
    std::string videoId;
    std::thread thread;
    bool isRunning;
    std::mutex waitMutex;
    std::condition_variable condition;
    vodAuthority credential;
    int unused[2];
    std::string tags;
    std::string workflowId;
    std::string userData;
    std::string region;
    std::string mac;
    std::shared_ptr<userInfo> user;
    std::shared_ptr<tbInfo> tb;

    static std::shared_ptr<uploadVideo> m_instance;

private:
    bool PreSubmitTimelapseAnl(std::string text);
    bool requestPreSubmitTimelapse(std::string token, std::string printId);
    VodApiResponse UploadLocalFileToVod(VodCredential credential, UploadVideoOptions_t options);
    bool GetVideoIdFromUploadResult(VodApiResponse response);
    long long GetFileSize(const char *path);
    void UploadOne(UploadVideoOptions_t &options);
    void UploadFileThread(void *);
    void AddOneOption(UploadVideoOptions_t &options);
    void DeleteFirstOption();
    void WaitCond();
    void NotifyOne();
    static void UploadProgress(long long done, long long total);
};
