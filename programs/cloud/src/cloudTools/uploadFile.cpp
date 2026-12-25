// src/cloudTools/uploadFile.cpp of stock libcrealitycloud.so 1.1.8.0, 0x2bd30-0x2d2ec.
#include "internal/uploadFile.hpp"

#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <iostream>
#include <thread>

#include "stock_data.h"

std::shared_ptr<uploadPicture> uploadPicture::m_instance(new uploadPicture);

int uploadFile::upload_start(std::string &path, std::function<int(FileUploadState_t, int, void *)> callback, void *user)
{
    this->user = userInfo::getInstance();
    server = serverInfo::getInstance();
    param = cloudParam::getInstance();
    tb = tbInfo::getInstance();
    if (!this->user->checkTokenIsValid()) {
        logcImpl(2, "src/cloudTools/uploadFile.cpp:13", "Token Is not Valid");
        if (callback)
            callback(FILE_UPLOAD_FAILED, 0, user);
        return -1;
    }
    if (state != FILE_UPLOAD_IDLE) {
        logcImpl(2, "src/cloudTools/uploadFile.cpp:19", "upstatus!=FILE_UPLOAD_IDLE");
        if (callback)
            callback(FILE_UPLOAD_FAILED, 0, user);
        return 0;
    }
    if (access(path.c_str(), R_OK) != 0) {
        logcImpl(2, "src/cloudTools/uploadFile.cpp:25", "file not exit");
        if (callback)
            callback(FILE_UPLOAD_FAILED, 0, user);
        return -1;
    }
    filePath = path;
    if (!this->user->appToken.empty()) {
        token = this->user->appToken;
        this->user->setAppToken("");
    } else {
        token = this->user->token;
    }
    logcImpl(1, "src/cloudTools/uploadFile.cpp:37", "token:%s", token.c_str());
    this->callback = callback;
    callbackUser = user;
    memset(objectName, 0, sizeof(objectName));
    isStop = false;
    upload_setstatus(FILE_UPLOAD_RUNNING);
    std::thread(&uploadFile::UploadFileThread, this, (void *)NULL).detach();
    return 0;
}

int uploadFile::upload_stop()
{
    upload_setstatus(FILE_UPLOAD_STOPPED);
    isStop = true;
    return 0;
}

void uploadFile::upload_setstatus(FileUploadState_t state)
{
    this->state = state;
    if (callback)
        callback(state, 0, callbackUser);
}

void uploadFile::UploadFileThread(void *)
{
    httpServer http;
    std::string answer = http.httpGetTmplyAuthorityInfo(token);
    bool ok = false;
    if (!TmplyAuthorityInfoAnl(answer)) {
        logcImpl(2, "src/cloudTools/uploadFile.cpp:67", "get aliyun tmply authority fail\n");
    } else if (aos_http_io_initialize(NULL, 0) != 0) {
        logcImpl(3, "src/cloudTools/uploadFile.cpp:73", "aos_http_io_initialize fail\r\n");
    } else {
        ok = true;
        generate_filekey();
        logcImpl(1, "src/cloudTools/uploadFile.cpp:78", "object_name:%s", objectName);
        UploadFileToOssMultipart(filePath.c_str(), objectName);
        aos_http_io_deinitialize();
    }
    if (!ok)
        upload_setstatus(state == FILE_UPLOAD_STOPPED ? FILE_UPLOAD_CANCELLED : FILE_UPLOAD_FAILED);
    state = FILE_UPLOAD_IDLE;
}

int uploadFile::TmplyAuthorityInfoAnl(std::string text)
{
    JsonInter root(json_tokener_parse(text.c_str()));
    int code = JsonInter::getint(root.object, "code", 0);
    std::string message = JsonInter::getstring(root.object, "msg");
    if (code != 0 || message != "ok") {
        logcImpl(2, "src/cloudTools/uploadFile.cpp:104", "code or msg fail\n");
        return 0;
    }
    json_object *result = JsonInter::getobject(root.object, "result");
    if (!result) {
        logcImpl(2, "src/cloudTools/uploadFile.cpp:112", "no return result\n");
        return 0;
    }
    authority.accessKeyId = JsonInter::getstring(result, "accessKeyId");
    authority.accessKeySecret = JsonInter::getstring(result, "secretAccessKey");
    authority.expiredTime = JsonInter::getint(result, "expiredTime", 0);
    authority.sessionToken = JsonInter::getstring(result, "sessionToken");
    return 1;
}

void uploadFile::InitOptions22(oss_request_options_t *options)
{
    const char *endpoint = server->get_curServerInfo()->storage.c_str();
    options->config = oss_config_create(options->pool);
    aos_str_set(&options->config->endpoint, endpoint);
    aos_str_set(&options->config->access_key_id, authority.accessKeyId.c_str());
    aos_str_set(&options->config->access_key_secret, authority.accessKeySecret.c_str());
    aos_str_set(&options->config->sts_token, authority.sessionToken.c_str());
    options->config->is_cname = 0;
    options->ctl = aos_http_controller_create(options->pool, 0);
}

static int64_t get_file_size(const char *path)
{
    struct stat about;
    if (stat(path, &about) >= 0)
        return about.st_size;
    return 0;
}

int uploadFile::UploadFileToOssMultipart(const char *path, char *object)
{
    int ret = 0;
    apr_pool_t *pool;
    apr_pool_create_ex(&pool, NULL, NULL, NULL);
    oss_request_options_t *options = oss_request_options_create(pool);
    InitOptions22(options);
    apr_table_t *answerHeaders = NULL;
    char bucketName[32] = {0};
    aos_string_t bucket, name, uploadId;
    const char *chosen = get_bucket();
    logcImpl(1, "src/cloudTools/uploadFile.cpp:154", "get_bucket %s\n", chosen);
    snprintf(bucketName, sizeof(bucketName), "%s", chosen);
    aos_str_set(&bucket, bucketName);
    aos_str_set(&name, object);
    apr_table_t *headers = apr_table_make(pool, 1);
    apr_table_t *completeHeaders = apr_table_make(pool, 1);
    aos_str_null(&uploadId);
    aos_status_t *status = oss_init_multipart_upload(options, &bucket, &name, &uploadId, headers, &answerHeaders);
    if (aos_status_is_ok(status)) {
        logcImpl(1, "src/cloudTools/uploadFile.cpp:167", "UploadFileToOssMultipart upload_id:%.*s\n", uploadId.len, uploadId.data);
    } else {
        logcImpl(2, "src/cloudTools/uploadFile.cpp:169", "UploadFileToOssMultipart fail upload_id:%.*s\n", uploadId.len, uploadId.data);
        upload_setstatus(FILE_UPLOAD_FAILED);
        apr_pool_destroy(pool);
        return -1;
    }
    aos_list_t parts;
    aos_list_init(&parts);
    int64_t size = get_file_size(path), at = 0;
    int part = 1;
    if (size < 0) {
        goto fail;
    }
    while (at < size) {
        oss_upload_file_t *file = oss_create_upload_file(pool);
        aos_str_set(&file->filename, path);
        file->file_pos = at;
        at += 100 * 1024;
        file->file_last = at < size ? at : size;
        status = UploadPartTrys(options, &bucket, &name, &uploadId, part++, file, &answerHeaders);
        if (aos_status_is_ok(status)) {
            if (callback) {
                int percent = at * 100 / size;
                callback(FILE_UPLOAD_RUNNING, percent < 100 ? percent : 100, callbackUser);
            }
        } else {
            logcImpl(1, "src/cloudTools/uploadFile.cpp:203", "Multipart upload part from file failed\n");
            goto fail;
        }
        if (isStop) {
            status = oss_abort_multipart_upload(options, &bucket, &name, &uploadId, &answerHeaders);
            if (aos_status_is_ok(status)) {
                upload_setstatus(FILE_UPLOAD_CANCELLED);
                goto end;
            }
            logcImpl(2, "src/cloudTools/uploadFile.cpp:217", "Abort multipart upload failed\n");
            goto fail;
        }
        oss_complete_part_content_t *content = oss_create_complete_part_content(pool);
        const char *number = apr_psprintf(pool, "%d", part - 1);
        aos_str_set(&content->part_number, number);
        const char *etag = apr_pstrdup(pool, apr_table_get(answerHeaders, "ETag"));
        aos_str_set(&content->etag, etag);
        aos_list_add_tail(&content->node, &parts);
    }
    status = oss_complete_multipart_upload(options, &bucket, &name, &uploadId, &parts, completeHeaders, &answerHeaders);
    if (aos_status_is_ok(status)) {
        if (callbackUser) {
            if (server->curServer == 0 || server->curServer == 2)
                snprintf((char *)callbackUser, 511, FILE_LINK_CHINA, object);
            else if (server->curServer == 1 || server->curServer == 3)
                snprintf((char *)callbackUser, 511, FILE_LINK_WORLD, object);
            else if (server->curServer == 4 || server->curServer == 5)
                snprintf((char *)callbackUser, 511, FILE_LINK_TEST, object);
        }
        upload_setstatus(FILE_UPLOAD_DONE);
        logcImpl(1, "src/cloudTools/uploadFile.cpp:253", "Complete multipart upload from file success\n");
    } else {
        logcImpl(1, "src/cloudTools/uploadFile.cpp:255", "Complete multipart upload from file failed\n");
        goto fail;
    }
end:
    apr_pool_destroy(pool);
    return ret;
fail:
    upload_setstatus(FILE_UPLOAD_FAILED);
    ret = -1;
    goto end;
}

aos_status_t *uploadFile::UploadPartTrys(const oss_request_options_t *options, const aos_string_t *bucket, const aos_string_t *object,
                                         const aos_string_t *uploadId, int part, oss_upload_file_t *file, apr_table_t **headers)
{
    aos_status_t *status = NULL;
    for (int i = 0; i < 4; i++) {
        if (i > 0) {
            logcImpl(2, "src/cloudTools/uploadFile.cpp:278", "code = %d", status->code);
            if (status->error_code)
                logcImpl(2, "src/cloudTools/uploadFile.cpp:279", "error_code = %s", status->error_code);
            if (status->error_msg)
                logcImpl(2, "src/cloudTools/uploadFile.cpp:280", "error_msg = %s", status->error_msg);
            if (status->req_id)
                logcImpl(2, "src/cloudTools/uploadFile.cpp:281", "req_id = %s", status->req_id);
            logcImpl(2, "src/cloudTools/uploadFile.cpp:282", "part trys upload log fail, restart upload\n");
            usleep(100000);
        }
        status = oss_upload_part_from_file(options, bucket, object, uploadId, part, file, headers);
        if (aos_status_is_ok(status))
            break;
    }
    return status;
}
