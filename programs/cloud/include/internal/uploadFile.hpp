// include/internal/uploadFile.hpp of stock libcrealitycloud.so 1.1.8.0, its functions within 0x2cd4c-0x2d2ec.
// Sends a file to Alibaba Cloud's object storage in parts of 100 KB, with keys that the cloud lends for it.
#pragma once
#include <stdio.h>
#include <time.h>

#include <functional>
#include <memory>
#include <string>

#include "crealityCloud.h"
#include "internal/JsonInter.hpp"
#include "internal/cloudParam.hpp"
#include "internal/httpServer.hpp"
#include "internal/ossApi.h"
#include "internal/serverInfo.hpp"
#include "internal/tbInfo.hpp"
#include "internal/userInfo.hpp"
#include "logc.h"

// Keys to the storage that the cloud lends for an hour or so.
struct tmplyAuthority {
    std::string unused1;
    std::string accessKeyId;
    std::string accessKeySecret;
    std::string sessionToken;
    int unused2;
    int expiredTime;
    std::string unused3;
    std::string unused4;
    std::string unused5;
};

class uploadFile {
public:
    uploadFile() { state = FILE_UPLOAD_IDLE; }
    ~uploadFile() {}
    virtual int report_upret() { return 1; }
    virtual void generate_filekey() {}
    virtual const char *get_bucket() { return server->get_curServerInfo()->files.c_str(); }

    int upload_start(std::string &path, std::function<int(FileUploadState_t, int, void *)> callback, void *user);
    int upload_stop();

    std::string filePath;
    std::string token;
    void *callbackUser;
    std::function<int(FileUploadState_t, int, void *)> callback;
    FileUploadState_t state;
    bool isStop;
    tmplyAuthority authority;
    char objectName[512];
    std::shared_ptr<userInfo> user;
    std::shared_ptr<serverInfo> server;
    std::shared_ptr<tbInfo> tb;
    std::shared_ptr<cloudParam> param;

private:
    void upload_setstatus(FileUploadState_t state);
    int TmplyAuthorityInfoAnl(std::string text);
    void UploadFileThread(void *);
    void InitOptions22(oss_request_options_t *options);
    int UploadFileToOssMultipart(const char *path, char *object);
    aos_status_t *UploadPartTrys(const oss_request_options_t *options, const aos_string_t *bucket, const aos_string_t *object,
                                 const aos_string_t *uploadId, int part, oss_upload_file_t *file, apr_table_t **headers);
};

class uploadPicture : public uploadFile {
public:
    static std::shared_ptr<uploadPicture> getInstance() { return m_instance; }
    int report_upret() override
    {
        httpServer http;
        std::string key = objectName;
        std::string answer = http.HttpSubmitPicture(token, user->printId, tb->deviceName, key);
        logcImpl(1, "include/internal/uploadFile.hpp:71", "HttpSubmitPicture ret :%s\n", answer.c_str());
        json_object *root = json_tokener_parse(answer.c_str());
        int ret = 0;
        int code = JsonInter::getint(root, "code", -1);
        std::string message = JsonInter::getstring(root, "msg");
        if (code != 0 || message != "ok")
            logcImpl(2, "include/internal/uploadFile.hpp:77", "code or msg fail\n");
        else
            ret = 1;
        logcImpl(1, "include/internal/uploadFile.hpp:80", "report upload picture ret :%d\n", ret);
        json_object_put(root);
        return ret;
    }
    void generate_filekey() override
    {
        time_t now = time(NULL);
        size_t slash = filePath.rfind("/");
        std::string name;
        char date[128];
        strftime(date, sizeof(date), "%Y-%m-%d", localtime(&now));
        if (slash != std::string::npos)
            name = std::string(filePath, slash + 1);
        snprintf(objectName, sizeof(objectName), "FDM_HS/%s/%s/thumb/%.10s/%s", param->model.c_str(), param->sn.c_str(), date, name.c_str());
    }
    const char *get_bucket() override { return server->get_curServerInfo()->pictures.c_str(); }

    static std::shared_ptr<uploadPicture> m_instance;
};
