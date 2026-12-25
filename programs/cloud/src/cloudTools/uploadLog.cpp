// src/cloudTools/uploadLog.cpp of stock libcrealitycloud.so 1.1.8.0, 0x292f0-0x29b30.
#include "internal/uploadLog.hpp"

#include <unistd.h>

#include <iostream>

#include "internal/JsonInter.hpp"
#include "internal/httpServer.hpp"
#include "internal/util.hpp"
#include "logc.h"

std::shared_ptr<uploadLog> uploadLog::m_instance __attribute__((init_priority(101))) (new uploadLog);

std::string getMd5(std::string &path)
{
    std::string result;
    if (path.empty() || access(path.c_str(), R_OK) != 0)
        logcImpl(2, "src/cloudTools/uploadLog.cpp:7", "file not exit");
    char md5[256];
    memset(md5, 0, sizeof(md5));
    if (util::getFileMD5((char *)path.c_str(), md5))
        result = md5;
    return result;
}

void uploadLog::uploadStatus(FileUploadState_t state, int percent, void *user)
{
    if (callback)
        callback(state, percent, user);
    if (state == FILE_UPLOAD_DONE || state == FILE_UPLOAD_FAILED || state == FILE_UPLOAD_CANCELLED)
        this->state = FILE_UPLOAD_IDLE;
}

int uploadLog::upload_start(std::string &path, std::function<int(FileUploadState_t, int, void *)> callback, void *user)
{
    this->user = userInfo::getInstance();
    param = cloudParam::getInstance();
    std::string token = getToken();
    if (state != FILE_UPLOAD_IDLE) {
        logcImpl(2, "src/cloudTools/uploadLog.cpp:30", "upstatus!=FILE_UPLOAD_IDLE");
        if (callback)
            callback(FILE_UPLOAD_FAILED, 0, user);
        return 0;
    }
    this->callback = callback;
    state = FILE_UPLOAD_RUNNING;
    std::string md5 = getMd5(path);
    if (md5.empty()) {
        logcImpl(2, "src/cloudTools/uploadLog.cpp:39", "md5 get fail");
        uploadStatus(FILE_UPLOAD_FAILED, 0, user);
        return -1;
    }
    std::string dn = param->sn;
    logcImpl(1, "src/cloudTools/uploadLog.cpp:45", "uploadlog token:%s \n,dn:%s \n,md5:%s", token.c_str(), dn.c_str(), md5.c_str());
    httpServer http;
    std::string answer = http.HttpCallRecordUploadLog2server(token, dn, md5);
    logcImpl(1, "src/cloudTools/uploadLog.cpp:48", "uploadlog ret:%s", answer.c_str());
    JsonInter root(json_tokener_parse(answer.c_str()));
    json_object *result = JsonInter::getobject(root.object, "result");
    logId = JsonInter::getstring(result, "logFileId");
    json_object *policy = JsonInter::getobject(result, "uploadPolicy");
    if (policy) {
        if (upload(
                path, policy,
                [this](void *user, int percent) {
                    if (percent == 101)
                        uploadStatus(FILE_UPLOAD_DONE, 0, user);
                    else if (percent == -1)
                        uploadStatus(FILE_UPLOAD_FAILED, percent, user);
                    else
                        uploadStatus(FILE_UPLOAD_RUNNING, percent, user);
                    if (isStop) {
                        uploadStatus(FILE_UPLOAD_CANCELLED, percent, user);
                        return 1;
                    }
                    return 0;
                },
                user) != 0)
            uploadStatus(FILE_UPLOAD_FAILED, 0, user);
    } else {
        uploadStatus(FILE_UPLOAD_FAILED, 0, user);
    }
    return 0;
}
