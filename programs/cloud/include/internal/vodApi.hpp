// What uploadVideo.cpp uses of Alibaba Cloud's VOD upload kit, libvod_sdk.so ("aliyun-vod-sdk-1.0.0"): layouts and member names by use.
#pragma once
#include <string>

struct VodCredential {
    std::string regionId;
    std::string accessKeyId;
    std::string accessKeySecret;
    std::string securityToken;
};
struct CreateUploadVideoRequest {
    std::string title;
    std::string fileName;
    std::string fileSize;
    std::string description;
    std::string coverUrl;
    std::string cateId;
    std::string tags;
    std::string templateGroupId;
    std::string workflowId;
    std::string userData;
    std::string storageLocation;
};
struct VodApiResponse {
    int httpCode;
    std::string result;
};
void percentage(long long done, long long total);

struct UploadOptions {
    UploadOptions()
    {
        onProgress = percentage;
        multipartThreshold = 10 * 1024 * 1024;
        partSize = 10 * 1024 * 1024;
        temporaryPath = "/tmp/";
    }

    void (*onProgress)(long long done, long long total);
    std::string checkpointPath;
    int multipartThreshold;
    int partSize;
    std::string temporaryPath;
};

VodApiResponse uploadLocalVideo(VodCredential credential, CreateUploadVideoRequest request, std::string path, UploadOptions &options);
