/* web-server 1.1.8.0's Server/HttpdHandler.cpp (0xb0178-0xb525c). The functions up to restful, login, upload and sse are
 * libhv 1.3.3's examples/httpd/handler.cpp, copyright ithewei, under the BSD-3-Clause licence, and so is most of
 * recvLargeFile and sendLargeFile. The rest: GPLv3. */
#include "HttpdHandler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include <thread>
#include <chrono>

#include "hbase.h"
#include "htime.h"
#include "hfile.h"
#include "hstring.h"
#include "EventLoop.h"
#include "sendFile.h"
#include "JsonUtil.hpp"
#include "WebrtcMsg.h"

#include <iostream>

#include "DataManager/AttributeProc.h"
#include "DataManager/CommondProc.h"
#include "FileManager.h"
#include "Message/ServerMessage.h"
#include "MsgSend.h"
#include "SystemCmd.h"
#include "SystemServer.pb-c.h"
#include "base64.h"
#include "logc.h"
#include "urlDecode.h"

#pragma GCC diagnostic ignored "-Wreturn-type" /* sendOneFile and callWebrtc return nothing at their end */

WebrtcMsg *WebrtcMsg::m_instance = NULL;
static sendFile fileSender;

int Handler::preprocessor(HttpRequest *req, HttpResponse *resp)
{
    resp->headers["Access-Control-Allow-Origin"] = "*";
    if (req->method == HTTP_OPTIONS) {
        resp->headers["Access-Control-Allow-Origin"] = req->GetHeader("Origin", "*");
        resp->headers["Access-Control-Allow-Methods"] = req->GetHeader("Access-Control-Request-Method", "OPTIONS, HEAD, GET, POST, PUT, DELETE, PATCH");
        resp->headers["Access-Control-Allow-Headers"] = req->GetHeader("Access-Control-Request-Headers", "Content-Type");
        return HTTP_STATUS_NO_CONTENT;
    }
    req->ParseBody();
    resp->content_type = APPLICATION_JSON;
    return HTTP_STATUS_NEXT;
}

int Handler::postprocessor(HttpRequest *, HttpResponse *resp)
{
    return resp->status_code;
}

int Handler::errorHandler(const HttpContextPtr &ctx)
{
    int error_code = ctx->response->status_code;
    return response_status(ctx, error_code);
}

int Handler::sleep(const HttpRequestPtr &req, const HttpResponseWriterPtr &writer)
{
    writer->WriteHeader("X-Response-tid", hv_gettid());
    unsigned long long start_ms = gettimeofday_ms();
    writer->response->Set("start_ms", start_ms);
    std::string strTime = req->GetParam("t", "1000");
    if (!strTime.empty()) {
        int ms = atoi(strTime.c_str());
        if (ms > 0) {
            hv_delay(ms);
        }
    }
    unsigned long long end_ms = gettimeofday_ms();
    writer->response->Set("end_ms", end_ms);
    writer->response->Set("cost_ms", end_ms - start_ms);
    response_status(writer, 0, "OK");
    return 200;
}

int Handler::setTimeout(const HttpContextPtr &ctx)
{
    unsigned long long start_ms = gettimeofday_ms();
    ctx->set("start_ms", start_ms);
    std::string strTime = ctx->param("t", "1000");
    if (!strTime.empty()) {
        int ms = atoi(strTime.c_str());
        if (ms > 0) {
            hv::setTimeout(ms, [ctx, start_ms](hv::TimerID){
                unsigned long long end_ms = gettimeofday_ms();
                ctx->set("end_ms", end_ms);
                ctx->set("cost_ms", end_ms - start_ms);
                response_status(ctx, 0, "OK");
            });
        }
    }
    return HTTP_STATUS_UNFINISHED;
}

int Handler::query(const HttpContextPtr &ctx)
{
    for (auto& param : ctx->params()) {
        ctx->set(param.first.c_str(), param.second);
    }
    response_status(ctx, 0, "OK");
    return 200;
}

int Handler::kv(HttpRequest *req, HttpResponse *resp)
{
    if (req->content_type != APPLICATION_URLENCODED) {
        return response_status(resp, HTTP_STATUS_BAD_REQUEST);
    }
    resp->content_type = APPLICATION_URLENCODED;
    resp->kv = req->GetUrlEncoded();
    resp->SetUrlEncoded("int", 123);
    resp->SetUrlEncoded("float", 3.14);
    resp->SetUrlEncoded("string", "hello");
    return 200;
}

int Handler::json(HttpRequest *req, HttpResponse *resp)
{
    if (req->content_type != APPLICATION_JSON) {
        return response_status(resp, HTTP_STATUS_BAD_REQUEST);
    }
    resp->content_type = APPLICATION_JSON;
    resp->json = req->GetJson();
    resp->json["int"] = 123;
    resp->json["float"] = 3.14;
    resp->json["string"] = "hello";
    return 200;
}

int Handler::form(HttpRequest *req, HttpResponse *resp)
{
    if (req->content_type != MULTIPART_FORM_DATA) {
        return response_status(resp, HTTP_STATUS_BAD_REQUEST);
    }
    resp->content_type = MULTIPART_FORM_DATA;
    resp->form = req->GetForm();
    resp->SetFormData("int", 123);
    resp->SetFormData("float", 3.14);
    resp->SetFormData("string", "hello");
    return 200;
}

int Handler::grpc(HttpRequest *req, HttpResponse *resp)
{
    if (req->content_type != APPLICATION_GRPC) {
        return response_status(resp, HTTP_STATUS_BAD_REQUEST);
    }
    response_status(resp, 0, "OK");
    return 200;
}

int Handler::test(const HttpContextPtr &ctx)
{
    ctx->setContentType(ctx->type());
    ctx->set("bool", ctx->get<bool>("bool"));
    ctx->set("int", ctx->get<int>("int"));
    ctx->set("float", ctx->get<float>("float"));
    ctx->set("string", ctx->get("string"));
    response_status(ctx, 0, "OK");
    return 200;
}

int Handler::restful(const HttpContextPtr &ctx)
{
    std::string group_name = ctx->param("group_name");
    std::string user_id = ctx->param("user_id");
    ctx->set("group_name", group_name);
    ctx->set("user_id", user_id);
    response_status(ctx, 0, "OK");
    return 200;
}

int Handler::login(const HttpContextPtr &ctx)
{
    std::string username = ctx->get("username");
    std::string password = ctx->get("password");
    if (username.empty() || password.empty()) {
        response_status(ctx, 10001, "Miss username or password");
        return HTTP_STATUS_BAD_REQUEST;
    } else if (strcmp(username.c_str(), "admin") != 0) {
        response_status(ctx, 10002, "Username not exist");
        return HTTP_STATUS_BAD_REQUEST;
    } else if (strcmp(password.c_str(), "123456") != 0) {
        response_status(ctx, 10003, "Password wrong");
        return HTTP_STATUS_BAD_REQUEST;
    } else {
        ctx->set("token", "abcdefg");
        response_status(ctx, 0, "OK");
        return HTTP_STATUS_OK;
    }
}

int Handler::upload(const HttpContextPtr &ctx)
{
    int status_code = 200;
    std::string save_path(AttributeProc::GetInstance()->getState().gcodePath);
    if (ctx->is(MULTIPART_FORM_DATA)) {
        status_code = ctx->request->SaveFormFile("file", save_path.c_str());
    } else {
        std::string filename = ctx->param("filename", "unnamed.txt");
        std::string filepath = save_path + filename;
        status_code = ctx->request->SaveFile(filepath.c_str());
    }
    return response_status(ctx, status_code);
}

void UploadFile::report(uint64_t total, uint64_t received, UploadState state)
{
    int progress = 0;
    if (total != 0) {
        progress = received * 100 / total;
    }
    if (state == lastState && lastProgress == (unsigned int)progress) {
        return;
    }
    lastState = state;
    lastProgress = progress;
    logcImpl(1, "Server/HttpdHandler.cpp:253", "downloadState progress=%d state=%d file:%s", progress, state, name.c_str());
    DownloadGcode download = DOWNLOAD_GCODE__INIT;
    download.has_state = 1;
    download.state = state;
    download.has_progress = 1;
    download.progress = progress;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, 1845, download_gcode, &download);
    sendToMaster(&frame, size);
}

int Handler::recvLargeFile(const HttpContextPtr &ctx, http_parser_state state, const char *data, size_t size)
{
    UploadFile *upload = NULL;
    if (ctx->userdata == NULL) {
        upload = new UploadFile();
        ctx->userdata = upload;
    } else {
        upload = (UploadFile *)ctx->userdata;
    }
    int status_code = HTTP_STATUS_UNFINISHED;
    if (upload == NULL) {
        return HTTP_STATUS_BAD_REQUEST;
    }
    switch (state) {
    case HP_HEADERS_COMPLETE: {
        { /* a second block: a return out of the case's own block would leave a nop */
            if (ctx->is(MULTIPART_FORM_DATA)) {
                auto it = ctx->headers().find("Content-Type");
                if (it == ctx->headers().end()) {
                    ctx->close();
                    return HTTP_STATUS_BAD_REQUEST;
                }
                const char *boundary = strstr(it->second.c_str(), "boundary=");
                if (boundary == NULL) {
                    ctx->close();
                    return HTTP_STATUS_BAD_REQUEST;
                }
                boundary += strlen("boundary=");
                upload->boundary = boundary;
                upload->boundary = hv::trim_pairs(upload->boundary, "\"\"''");
                logcImpl(1, "Server/HttpdHandler.cpp:297", "strBoundary = %s", upload->boundary.c_str());
                it = ctx->headers().find("MD5");
                if (it != ctx->headers().end()) {
                    upload->md5 = it->second;
                }
            } else {
                ctx->close();
                return HTTP_STATUS_BAD_REQUEST;
            }
            logcImpl(1, "Server/HttpdHandler.cpp:306", "start upload file from http");
            logcImpl(1, "Server/HttpdHandler.cpp:307", "client_addr.ip = %s", ctx->ip().c_str());
            logcImpl(1, "Server/HttpdHandler.cpp:308", "client_addr.port = %d", ctx->port());
            char folder[256] = {0};
            snprintf(folder, sizeof(folder), "%s/", FileManagerGetPrinterDataGcodesPath());
            upload->folder = folder;
            char *decoded = urlDecode(ctx->param("filename", "unnamed.txt").c_str());
            std::string filename = decoded;
            logcImpl(1, "Server/HttpdHandler.cpp:315", "filename = %s", filename.c_str());
            upload->name = filename.substr(filename.find_last_of("/") + 1);
            upload->path = upload->folder + upload->name;
            remove(upload->path.c_str());
            free(decoded);
            upload->partPath = upload->path;
            size_t suffix = upload->partPath.find(".gcode");
            if (suffix != std::string::npos) {
                upload->partPath.replace(suffix + 1, 5, "tmp" + std::to_string((unsigned int)upload));
            } else {
                suffix = upload->partPath.find(".3mf");
                if (suffix != std::string::npos) {
                    upload->partPath.replace(suffix + 1, 3, "tmp" + std::to_string((unsigned int)upload));
                }
            }
            if (upload->partPath.length() >= 4096) {
                logcImpl(1, "Server/HttpdHandler.cpp:335", "file name too long");
                ctx->close();
                return HTTP_STATUS_BAD_REQUEST;
            }
            upload->file = new HFile;
            logcImpl(1, "Server/HttpdHandler.cpp:341", "filepath = %s", upload->partPath.c_str());
        }
        break;
    }
    case HP_BODY: {
        if (upload->file && data && size) {
            int skip = 0;
            int count = size;
            if (!upload->file->isopen()) {
                logcImpl(1, "Server/HttpdHandler.cpp:351", "first data = %s", data);
                if (upload->file->open(upload->partPath.c_str(), "wb") != 0) {
                    ctx->close();
                    upload->report(ctx->request->content_length, upload->received, UPLOAD_FAILED);
                    return HTTP_STATUS_INTERNAL_SERVER_ERROR;
                }
                if (strstr(data, upload->boundary.c_str()) && strstr(data, "Content-Disposition") && strstr(data, "Content-Type")) {
                    std::string text = data;
                    size_t end = text.find("\r\n\r\n") + 4;
                    skip = end;
                    count -= end;
                }
            }
            if (strstr(data + size - upload->boundary.length() - 8, upload->boundary.c_str())) {
                count -= upload->boundary.length() + 8;
                logcImpl(1, "Server/HttpdHandler.cpp:368", "last:%s", data + size - upload->boundary.length() - 8);
            }
            if (!upload->file->isopen() || upload->file->write(data + skip, count) != (size_t)count) {
                ctx->close();
                logcImpl(1, "Server/HttpdHandler.cpp:373", "write error");
                remove(upload->file->filepath);
                system("sync");
                upload->report(ctx->request->content_length, upload->received, UPLOAD_FAILED);
                return HTTP_STATUS_INTERNAL_SERVER_ERROR;
            }
            upload->received += size;
            upload->report(ctx->request->content_length, upload->received, UPLOAD_RUNNING);
        }
    } break;
    case HP_MESSAGE_COMPLETE: {
        upload->file->close();
        logcImpl(1, "Server/HttpdHandler.cpp:387", "renamePath = %s\n", upload->path.c_str());
        status_code = HTTP_STATUS_OK;
        ctx->setContentType(APPLICATION_JSON);
        upload->report(ctx->request->content_length, upload->received, UPLOAD_DONE);
        if (upload->md5.size() != 0) {
            logcImpl(1, "Server/HttpdHandler.cpp:394", "orig md5 = %s\n", upload->md5.c_str());
            char md5[256] = {0};
            if (!SystemCmdGetFileMd5(upload->file->filepath, md5)) {
                logcImpl(2, "Server/HttpdHandler.cpp:397", "get file Md5 fail!\n");
            }
            if (strcasecmp(md5, upload->md5.c_str()) != 0) {
                logcImpl(2, "Server/HttpdHandler.cpp:400", "file Md5 error now:%s", md5);
                status_code = HTTP_STATUS_BAD_REQUEST;
                remove(upload->file->filepath);
            }
        }
        if (access(upload->file->filepath, F_OK) == 0) {
            rename(upload->file->filepath, upload->path.c_str());
            system("sync");
        }
        response_status(ctx, status_code);
        if (upload) {
            ctx->userdata = NULL;
            delete upload;
        }
    } break;
    case HP_ERROR: {
        if (upload) {
            ctx->userdata = NULL;
            delete upload;
        }
    } break;
    default:
        break;
    }
    return status_code;
}

static int sendLargeFile(const HttpContextPtr &ctx, const std::string &path);

int Handler::sendVideoFile(const HttpContextPtr &ctx)
{
    size_t slash = ctx->request->Path().rfind("/");
    std::string path = FileManagerGetDelayImageVideoPath();
    if (slash != std::string::npos) {
        path += std::string(ctx->request->Path(), slash);
    }
    return sendLargeFile(ctx, path);
}

int Handler::sendGcodeFile(const HttpContextPtr &ctx)
{
    size_t slash = ctx->request->Path().rfind("/");
    std::string path = FileManagerGetPrinterDataGcodesPath();
    if (slash != std::string::npos) {
        path += std::string(ctx->request->Path(), slash);
    }
    return sendLargeFile(ctx, path);
}

int Handler::sendThumbnailFile(const HttpContextPtr &ctx)
{
    size_t start = strlen("/downloads/thumbnail/");
    std::string path(ctx->request->Path(), start);
    logcImpl(1, "Server/HttpdHandler.cpp:459", "sendThumbnailFile PATH=%s\n", path.c_str());
    if (path.find(FileManagerGetLocalGcodePath()) != std::string::npos || path.find(FileManagerGetUdiskGcodePath()) != std::string::npos) {
        logcImpl(1, "Server/HttpdHandler.cpp:463", "sendThumbnailFile right file\n");
    } else {
        path = "failfile";
    }
    ctx->writer->WriteHeader("Access-Control-Allow-Origin", "*");
    ctx->writer->WriteHeader("Access-Control-Allow-Headers", "DNT,X-CustomHeader,Keep-Alive,User-Agent,X-Requested-With,If-Modified-Since,Cache-Control,Content-Type,Content-Length");
    return sendLargeFile(ctx, path);
}

int Handler::sendHumbnailFile(const HttpContextPtr &ctx)
{
    size_t start = strlen("/downloads/humbnail/");
    std::string path = std::string(FileManagerGetLocalGcodeHumbnailPath()) + "/" + std::string(ctx->request->Path(), start);
    ctx->writer->WriteHeader("Access-Control-Allow-Origin", "*");
    ctx->writer->WriteHeader("Access-Control-Allow-Headers", "DNT,X-CustomHeader,Keep-Alive,User-Agent,X-Requested-With,If-Modified-Since,Cache-Control,Content-Type,Content-Length");
    return sendLargeFile(ctx, path);
}

static int sendOneFile(const HttpContextPtr &ctx, const std::string &path)
{
    ctx->writer->Begin();
    HFile file;
    if (file.open(path.c_str(), "rb") != 0) {
        ctx->writer->WriteStatus(HTTP_STATUS_NOT_FOUND);
        ctx->writer->WriteHeader("Content-Type", "text/html");
        ctx->writer->WriteBody("<center><h1>404 Not Found</h1></center>");
        ctx->writer->End();
        return HTTP_STATUS_UNFINISHED;
    }
    http_content_type content_type = CONTENT_TYPE_NONE;
    const char *suffix = hv_suffixname(path.c_str());
    if (suffix) {
        content_type = http_content_type_enum_by_suffix(suffix);
    }
    if (content_type == CONTENT_TYPE_NONE || content_type == CONTENT_TYPE_UNDEFINED) {
        content_type = APPLICATION_OCTET_STREAM;
    }
    size_t filesize = file.size();
    ctx->writer->WriteHeader("Content-Type", http_content_type_str(content_type));
    ctx->writer->WriteHeader("Content-Length", filesize);
    ctx->writer->EndHeaders();

    char *buf = NULL;
    int len = 40960; // 40K
    SAFE_ALLOC(buf, len);
    size_t total_readbytes = 0;
    int last_progress = 0;
    int sleep_ms_per_send = 0;
    if (ctx->service->limit_rate <= 0) {
    } else {
        sleep_ms_per_send = len * 1000 / 1024 / ctx->service->limit_rate;
    }
    if (sleep_ms_per_send == 0) sleep_ms_per_send = 1;
    int sleep_ms = sleep_ms_per_send;
    std::chrono::steady_clock::time_point start_time = std::chrono::steady_clock::now();
    std::chrono::steady_clock::time_point end_time = start_time;
    while (total_readbytes < filesize) {
        if (!ctx->writer->isConnected()) {
            break;
        }
        if (!ctx->writer->isWriteComplete()) {
            hv_delay(1);
            continue;
        }
        size_t readbytes = file.read(buf, len);
        if (readbytes <= 0) {
            ctx->writer->close();
            break;
        }
        int nwrite = ctx->writer->WriteBody(buf, readbytes);
        if (nwrite < 0) {
            break;
        }
        total_readbytes += readbytes;
        int cur_progress = total_readbytes * 100 / filesize;
        if (cur_progress > last_progress) {
            last_progress = cur_progress;
        }
        end_time += std::chrono::milliseconds(sleep_ms);
        std::this_thread::sleep_until(end_time);
    }
    ctx->writer->End();
    SAFE_FREE(buf);
}

static int sendLargeFile(const HttpContextPtr &ctx, const std::string &path)
{
    fileSender.add(ctx, path);
    return HTTP_STATUS_UNFINISHED;
}

int sendFile::sendNext()
{
    if (m_tasks.size() == 0) {
        return 0;
    }
    SendFileTask task;
    if (take(task)) {
        sendOneFile(task.ctx, task.path);
    }
    m_isNotified = true;
    return 0;
}

int Handler::sse(const HttpContextPtr &ctx)
{
    hv::setInterval(1000, [ctx](hv::TimerID timerID) {
        if (ctx->writer->isConnected()) {
            char szTime[DATETIME_FMT_BUFLEN] = {0};
            datetime_t now = datetime_now();
            datetime_fmt(&now, szTime);
            ctx->writer->SSEvent(szTime);
        } else {
            hv::killTimer(timerID);
        }
    });
    return HTTP_STATUS_UNFINISHED;
}

int Handler::getInfo(HttpRequest *, HttpResponse *resp)
{
    json_object *config = json_object_from_file(FileManagerGetSystemConfigPath());
    json_object *device = get_object(config, "device_info");
    std::string model = get_string(device, "model_str");
    std::string mac = get_string(device, "device_mac");
    std::string sn = get_string(device, "device_sn");
    if (config) {
        json_object_put(config);
    }
    resp->json["model"] = model.substr(model.find('-') + 1);
    resp->json["mac"] = mac;
    resp->json["sn"] = sn;
    resp->json["version"] = "1.0.0";
    resp->json["wssPort"] = 443;
    resp->json["videoPort"] = 443;
    logcImpl(1, "Server/HttpdHandler.cpp:602", "info sn: %s,model:%s\n", sn.c_str(), model.c_str());
    return 200;
}

int Handler::callWebrtc(const HttpContextPtr &ctx)
{
    int length = Base64_decodeLength(ctx->body().c_str(), ctx->body().size());
    if (length <= 0) {
        logcImpl(3, "Server/HttpdHandler.cpp:611", "webrtcMsg: get len err body:%s\n", ctx->body().c_str());
        return response_status(ctx, 400, "body error");
    }
    char *text = NULL;
    SAFE_ALLOC(text, length + 1);
    int decoded = Base64_decode((unsigned char *)text, length, ctx->body().c_str(), ctx->body().size());
    if (decoded != length) {
        logcImpl(3, "Server/HttpdHandler.cpp:619", "webrtcMsg: decode err body:%s\n", ctx->body().c_str());
        SAFE_FREE(text);
        return response_status(ctx, 400, "body error");
    }
    logcImpl(1, "Server/HttpdHandler.cpp:623", "webrtcMsg: body:%s\n", text);
    JsonText json(text);
    SAFE_FREE(text);
    std::string token = get_string(json.get(), "token");
    if (token.size() != 0 && token == CommondProc::GetInstance()->getToken()) {
        WebrtcRequest request(ctx);
        WebrtcMsg::GetInstance()->add(request);
        request.sendToWebrtc(ctx->body());
        return HTTP_STATUS_UNFINISHED;
    } else {
        return response_status(ctx, 400, "token error");
    }
    SAFE_FREE(text);
}
