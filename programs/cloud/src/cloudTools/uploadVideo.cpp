// src/cloudTools/uploadVideo.cpp of stock libcrealitycloud.so 1.1.8.0, 0x29b30-0x2bd30.
#include "internal/uploadVideo.hpp"

#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <iostream>

#include "internal/JsonInter.hpp"
#include "internal/httpServer.hpp"
#include "internal/util.hpp"
#include "logc.h"

std::shared_ptr<uploadVideo> uploadVideo::m_instance(new uploadVideo);

uploadVideo::uploadVideo()
{
    isRunning = false;
}

uploadVideo::~uploadVideo()
{
    stop();
}

void uploadVideo::start()
{
    if (isRunning)
        return;
    isRunning = true;
    tb = tbInfo::getInstance();
    user = userInfo::getInstance();
    mac = cloudParam::getInstance()->mac;
    region = serverInfo::getInstance()->get_curServerInfo()->region;
    thread = std::thread(&uploadVideo::UploadFileThread, this, (void *)NULL);
}

void uploadVideo::stop()
{
    if (!isRunning)
        return;
    isRunning = false;
    condition.notify_all();
    if (thread.joinable())
        thread.join();
}

bool uploadVideo::PreSubmitTimelapseAnl(std::string text)
{
    JsonInter root(json_tokener_parse(text.c_str()));
    int code = JsonInter::getint(root.object, "code", 0);
    std::string message = JsonInter::getstring(root.object, "msg");
    if (code != 0 || message != "ok") {
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:63", "code or msg fail\n");
        return false;
    }
    json_object *result = JsonInter::getobject(root.object, "result");
    bool enough = JsonInter::getbool(result, "enough");
    if (!enough) {
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:72", "no enough space\n");
        return false;
    }
    json_object *access = JsonInter::getobject(result, "vodCredential");
    if (!access) {
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:79", "no return vodCredential\n");
        return false;
    }
    credential.regionId = JsonInter::getstring(access, "regionId");
    credential.accessKeyId = JsonInter::getstring(access, "accessKeyId");
    credential.accessKeySecret = JsonInter::getstring(access, "accessKeySecret");
    credential.securityToken = JsonInter::getstring(access, "securityToken");
    json_object *request = JsonInter::getobject(result, "createUploadVideoRequest");
    if (!request) {
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:92", "no return VideoRequest\n");
        return false;
    }
    tags = JsonInter::getstring(request, "tags");
    userData = JsonInter::getstring(request, "userData");
    workflowId = JsonInter::getstring(request, "workflowId");
    return enough;
}

bool uploadVideo::requestPreSubmitTimelapse(std::string token, std::string printId)
{
    char md5[256];
    memset(md5, 0, sizeof(md5));
    if (!util::getFileMD5((char *)path.c_str(), md5))
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:110", "get file Md5 fail!\n");
    VideoAssociate_t video;
    video.mac = mac;
    if (printId.empty() || printId.compare(0, 5, "local") == 0) {
        video.printId = "";
        video.isManual = true;
    } else {
        video.printId = printId;
        video.isManual = false;
    }
    video.deviceName = tb->id;
    video.md5 = md5;
    video.name = name;
    video.size = GetFileSize(path.c_str());
    httpServer http;
    std::string answer = http.HttpGetPreSubmitTimelapse(token, video);
    if (!PreSubmitTimelapseAnl(answer)) {
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:132", "PreSubmitTimelapseAnl fail\n");
        return false;
    }
    return true;
}

void uploadVideo::UploadProgress(long long done, long long total)
{
    std::lock_guard<std::mutex> lock(getInstance()->mutex);
    if (getInstance()->options.size() > 0 && getInstance()->options[0].onState)
        getInstance()->options[0].onState(FILE_UPLOAD_RUNNING, done * 100 / total, getInstance()->options[0].userData);
}

VodApiResponse uploadVideo::UploadLocalFileToVod(VodCredential credential, UploadVideoOptions_t options)
{
    std::string path = options.path;
    CreateUploadVideoRequest request;
    request.fileName = name;
    request.title = options.name;
    request.tags = tags;
    request.workflowId = workflowId;
    request.userData = userData;
    UploadOptions uploadOptions;
    uploadOptions.onProgress = UploadProgress;
    logcImpl(1, "src/cloudTools/uploadVideo.cpp:173", "filePath = %s", path.c_str());
    VodApiResponse response;
    for (int i = 0; i < 4; i++) {
        if (i > 0) {
            logcImpl(2, "src/cloudTools/uploadVideo.cpp:179", "httpCode = %d", response.httpCode);
            usleep(100000);
        }
        response = uploadLocalVideo(credential, request, path, uploadOptions);
        if (response.httpCode == 200)
            break;
    }
    return response;
}

bool uploadVideo::GetVideoIdFromUploadResult(VodApiResponse response)
{
    int code = response.httpCode;
    std::string text = response.result;
    videoId.clear();
    JsonInter root(json_tokener_parse(text.c_str()));
    switch (code) {
    case 200:
        break;
    case -1:
        logcImpl(3, "src/cloudTools/uploadVideo.cpp:206", "code = %d, error: %s\n", code, text.c_str());
        return false;
    case 400:
    case 404: {
        std::string message = JsonInter::getstring(root.object, "Message");
        logcImpl(3, "src/cloudTools/uploadVideo.cpp:213", "code = %d, error: %s\n", code, message.c_str());
        return false;
    }
    default: {
        std::string message = JsonInter::getstring(root.object, "Message");
        logcImpl(3, "src/cloudTools/uploadVideo.cpp:219", "code = %d, error: %s\n", code, message.c_str());
        return false;
    }
    }
    videoId = JsonInter::getstring(root.object, "VideoId");
    if (videoId.empty())
        logcImpl(3, "src/cloudTools/uploadVideo.cpp:225", "code = %d, error: not find VideoId infor\n", code);
    return true;
}

long long uploadVideo::GetFileSize(const char *path)
{
    struct stat about;
    if (stat(path, &about) < 0)
        return 0;
    return about.st_size;
}

void uploadVideo::UploadOne(UploadVideoOptions_t &options)
{
    path = options.path;
    size_t slash = path.rfind("/");
    if (slash != std::string::npos)
        name = path.substr(slash + 1);
    if (!user->checkTokenIsValid()) {
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:312", "Token Is not Valid\n");
        if (options.onState)
            options.onState(FILE_UPLOAD_FAILED, 0, options.userData);
        return;
    }
    std::string token = user->token;
    if (!requestPreSubmitTimelapse(token, options.printId)) {
        logcImpl(2, "src/cloudTools/uploadVideo.cpp:320", "requestPreSubmitTimelapse fail\n");
        if (options.onState)
            options.onState(FILE_UPLOAD_FAILED, 0, options.userData);
        return;
    }
    logcImpl(1, "src/cloudTools/uploadVideo.cpp:325", "path = %s, title = %s", options.path.c_str(), options.name.c_str());
    if (options.onState)
        options.onState(FILE_UPLOAD_RUNNING, 0, options.userData);
    VodCredential access;
    access.regionId = credential.regionId;
    access.accessKeyId = credential.accessKeyId;
    access.accessKeySecret = credential.accessKeySecret;
    access.securityToken = credential.securityToken;
    access.regionId = region;
    VodApiResponse response = UploadLocalFileToVod(access, options);
    FileUploadState_t state = FILE_UPLOAD_FAILED;
    if (GetVideoIdFromUploadResult(response))
        state = FILE_UPLOAD_DONE;
    if (options.onState)
        options.onState(state, 0, options.userData);
}

void uploadVideo::WaitCond()
{
    std::unique_lock<std::mutex> lock(waitMutex);
    condition.wait(lock);
}

void uploadVideo::NotifyOne()
{
    std::unique_lock<std::mutex> lock(waitMutex);
    condition.notify_one();
}

void uploadVideo::DeleteFirstOption()
{
    std::lock_guard<std::mutex> lock(mutex);
    if (options.size() > 0)
        options.erase(options.begin());
}

void uploadVideo::UploadFileThread(void *)
{
    while (isRunning) {
        WaitCond();
        while (options.size() > 0) {
            UploadVideoOptions_t option;
            mutex.lock();
            option = options[0];
            mutex.unlock();
            UploadOne(option);
            DeleteFirstOption();
        }
    }
}

void uploadVideo::AddOneOption(UploadVideoOptions_t &options)
{
    std::lock_guard<std::mutex> lock(mutex);
    this->options.push_back(options);
}

void uploadVideo::StartUploadVideo(UploadVideoOptions_t &options)
{
    AddOneOption(options);
    NotifyOne();
}
