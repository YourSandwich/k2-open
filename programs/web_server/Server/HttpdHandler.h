/* What answers the page's addresses. The class with the sample handlers is from libhv 1.3.3's examples/httpd/handler.h,
 * copyright ithewei, BSD-3-Clause; the last six functions are of web-server 1.1.8.0. GPLv3. */
#ifndef HTTPD_HANDLER_H
#define HTTPD_HANDLER_H

#include <atomic>
#include <string>

#include "hfile.h"
#include "HttpService.h"

enum UploadState { UPLOAD_DONE = 0, UPLOAD_RUNNING = 1, UPLOAD_FAILED = 2 };

/* A file that comes in, and where it goes. */
class UploadFile {
public:
    UploadFile()
    {
        file = NULL;
        received = 0;
        lastState = (UploadState)-1;
        lastProgress = 0;
    }

    ~UploadFile()
    {
        if (file) {
            file->remove();
            delete file;
        }
    }

    void report(uint64_t total, uint64_t received, UploadState state);

    HFile *file;
    std::string boundary;
    std::string folder;
    std::string name;
    std::string path;
    std::string partPath;
    std::string md5;
    uint64_t received;
    UploadState lastState;
    unsigned int lastProgress;
};

/* Nothing calls it, so its text is unknown: the order of the library's functions in the program shows what it used. */
inline void resetValue(std::atomic<int> &count, hv::KeyValue &values, const std::string &key)
{
    count = 0;
    values[key] = "";
}

class Handler {
public:
    static int preprocessor(HttpRequest *req, HttpResponse *resp);
    static int postprocessor(HttpRequest *req, HttpResponse *resp);
    static int errorHandler(const HttpContextPtr &ctx);

    static int sleep(const HttpRequestPtr &req, const HttpResponseWriterPtr &writer);
    static int setTimeout(const HttpContextPtr &ctx);
    static int query(const HttpContextPtr &ctx);

    static int kv(HttpRequest *req, HttpResponse *resp);
    static int json(HttpRequest *req, HttpResponse *resp);
    static int form(HttpRequest *req, HttpResponse *resp);
    static int grpc(HttpRequest *req, HttpResponse *resp);

    static int test(const HttpContextPtr &ctx);
    static int restful(const HttpContextPtr &ctx);

    static int login(const HttpContextPtr &ctx);
    static int upload(const HttpContextPtr &ctx);
    static int sse(const HttpContextPtr &ctx);

    static int recvLargeFile(const HttpContextPtr &ctx, http_parser_state state, const char *data, size_t size);

    static int sendVideoFile(const HttpContextPtr &ctx);
    static int sendGcodeFile(const HttpContextPtr &ctx);
    static int sendThumbnailFile(const HttpContextPtr &ctx);
    static int sendHumbnailFile(const HttpContextPtr &ctx);
    static int getInfo(HttpRequest *req, HttpResponse *resp);
    static int callWebrtc(const HttpContextPtr &ctx);

private:
    static int response_status(HttpResponse *resp, int code = 200, const char *message = NULL)
    {
        if (message == NULL)
            message = http_status_str((enum http_status)code);
        resp->Set("code", code);
        resp->Set("message", message);
        return code;
    }

    static int response_status(const HttpResponseWriterPtr &writer, int code = 200, const char *message = NULL)
    {
        response_status(writer->response.get(), code, message);
        writer->End();
        return code;
    }

    static int response_status(const HttpContextPtr &ctx, int code = 200, const char *message = NULL)
    {
        response_status(ctx->response.get(), code, message);
        ctx->send();
        return code;
    }
};

#endif
