// src/cloudTools/cloudDownload.cpp of stock libcrealitycloud.so 1.1.8.0, 0x2d2ec-0x2e424.
#include "internal/cloudDownload.hpp"

#include <string.h>
#include <unistd.h>

#include <iostream>

#include "internal/Crc64.h"
#include "internal/cloudCurl.hpp"
#include "logc.h"

std::shared_ptr<singleDowload> singleDowload::m_instance(new singleDowload);

void cloudDownload::Start(cloudDownloadOptions_t &options)
{
    file = NULL;
    lastPercent = 0;
    fileName.clear();
    crc64.clear();
    this->options.url.clear();
    this->options.path.clear();
    this->options.url = options.url;
    this->options.path = options.path;
    this->options.onState = options.onState;
    this->options.onProgress = options.onProgress;
    isRunning = 1;
    thread = std::thread(&cloudDownload::DownloadFileThread, this, (void *)NULL);
    thread.detach();
}

void cloudDownload::Stop()
{
    isRunning = 0;
}

cloudDownload::~cloudDownload()
{
    Stop();
    if (thread.joinable())
        thread.join();
}

unsigned char cloudDownload::FromHex(unsigned char c)
{
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 10;
    if (c >= '0' && c <= '9')
        return c - '0';
    return 0;
}

std::string cloudDownload::UrlDecode(std::string text)
{
    std::string result = "";
    size_t length = text.length();
    for (size_t i = 0; i < length; i++) {
        if (text[i] == '+') {
            result += ' ';
        } else if (i + 2 < length && text[i] == '%') {
            unsigned char high = FromHex(text[i + 1]);
            unsigned char low = FromHex(text[i + 2]);
            result += high * 16 + low;
            i += 2;
        } else {
            result += text[i];
        }
    }
    return result;
}

size_t cloudDownload::DownloadHttpHeade(char *data, size_t size, size_t count, void *user)
{
    cloudDownload *self = (cloudDownload *)user;
    if (data) {
        logcImpl(1, "src/cloudTools/cloudDownload.cpp:108", "http head:%s\n", data);
        if (strcasestr(data, "Content-Disposition:")) {
            char *name = strstr(data, "attachment;filename=\"");
            if (name) {
                name += strlen("attachment;filename=\"");
                int length = strchr(name, '"') - name;
                char part[length + 1];
                memset(part, 0, length + 1);
                memcpy(part, name, length);
                std::string text = part;
                self->fileName = self->UrlDecode(text);
                logcImpl(1, "src/cloudTools/cloudDownload.cpp:125", "http response file name :%s\n", self->fileName.c_str());
            } else {
                logcImpl(2, "src/cloudTools/cloudDownload.cpp:127", "http response file name fail\n");
            }
        } else {
            char *crc = strstr(data, "x-oss-hash-crc64ecma: ");
            if (crc) {
                crc += strlen("x-oss-hash-crc64ecma: ");
                int length = 0;
                char *end = strstr(crc, "\r\n");
                char *newline = strchr(crc, '\n');
                char *carriage = strchr(crc, '\r');
                if (end)
                    length = end - crc;
                else if (newline)
                    length = newline - crc;
                else if (carriage)
                    length = carriage - crc;
                char part[length + 1];
                memset(part, 0, length + 1);
                memcpy(part, crc, length);
                self->crc64 = std::string(part);
                logcImpl(1, "src/cloudTools/cloudDownload.cpp:146", "http response crc64 :%s\n", self->crc64.c_str());
            }
        }
    }
    return count * size;
}

size_t cloudDownload::DownloadWriteFile(void *data, size_t size, size_t count, void *user)
{
    return fwrite(data, size, count, ((cloudDownload *)user)->file);
}

int cloudDownload::DownloadFileProgress(void *user, int percent)
{
    cloudDownload *self = (cloudDownload *)user;
    if (percent >= 0 && self->lastPercent != percent) {
        int ret = self->options.onProgress(self->lastPercent);
        self->lastPercent = percent;
        if (ret != 0)
            self->isRunning = 0;
    }
    return self->isRunning == 0;
}

void cloudDownload::DownloadFileThread(void *)
{
    std::string temporary = options.path + "/download_temp.gz";
    file = fopen(temporary.c_str(), "wb");
    if (!file) {
        logcImpl(2, "src/cloudTools/cloudDownload.cpp:181", "open file fail, name = %s\n", temporary.c_str());
        options.onState(CLOUD_DOWNLOAD_FAILED, "");
        return;
    }
    curl_slist *headers = NULL;
    headers = curl_slist_append(headers, "Content-Type: application/json; charset=UTF-8");
    cloudCurl curl("GET", options.url, "", headers, {});
    curl.setHeadCb(this, [](void *user, void *data, int length) { return DownloadHttpHeade((char *)data, length, 1, user); });
    curl.setWriteCb(this, [](void *user, void *data, int length) { return DownloadWriteFile(data, 1, length, user); });
    curl.setProgressCb(this, [](void *user, int percent) { return DownloadFileProgress(user, percent); }, true);
    curl.setTimeout(3600, 60);
    options.onProgress(0);
    options.onState(CLOUD_DOWNLOAD_RUNNING, "");
    int ret = curl.curlRun();
    fclose(file);
    if (ret == 0) {
        options.onProgress(100);
        std::string path = options.path + "/" + fileName;
        if (access(path.c_str(), R_OK) == 0)
            remove(path.c_str());
        rename(temporary.c_str(), path.c_str());
        std::string sum = std::to_string(AlibabaCloud::OSS::CRC64::GetFileCRC64(path));
        if (strcmp(crc64.c_str(), sum.c_str()) == 0) {
            options.onState(CLOUD_DOWNLOAD_DONE, path);
        } else {
            logcImpl(2, "src/cloudTools/cloudDownload.cpp:220", "crc64 check fail\n");
            options.onState(CLOUD_DOWNLOAD_FAILED, path);
        }
    } else {
        logcImpl(2, "src/cloudTools/cloudDownload.cpp:226", "download file fail!!!, code = %d", ret);
        if (isRunning)
            options.onState(CLOUD_DOWNLOAD_FAILED, "");
        else
            options.onState(CLOUD_DOWNLOAD_STOPPED, "");
    }
    if (access(temporary.c_str(), F_OK) == 0)
        remove(temporary.c_str());
}

int singleDowload::Start(cloudDownloadOptions_t &options)
{
    if (isRunning) {
        logcImpl(2, "src/cloudTools/cloudDownload.cpp:240", "singleDowload running !");
        return 1;
    }
    onState = options.onState;
    options.onState = [this](int state, std::string path) {
        if (state == CLOUD_DOWNLOAD_DONE || state == CLOUD_DOWNLOAD_FAILED || state == CLOUD_DOWNLOAD_STOPPED)
            isRunning = false;
        return onState(state, path);
    };
    isRunning = true;
    download.Start(options);
    return 0;
}
