// src/cloudTools/cloudCurl.cpp of stock libcrealitycloud.so 1.1.8.0, 0x24358-0x24ec8.
#include "internal/cloudCurl.hpp"

#include <ctype.h>
#include <string.h>

#include <iostream>

#include "logc.h"

size_t cloudCurl::httpHeadProc(char *data, size_t size, size_t count, void *user)
{
    cloudCurl *self = (cloudCurl *)user;
    size_t length = size * count;
    if (data)
        self->headCb(self->headUser, data, length);
    return length;
}

int cloudCurl::progressProc(void *user, double downloadTotal, double downloaded, double uploadTotal, double uploaded)
{
    cloudCurl *self = (cloudCurl *)user;
    int percent;
    if (self->isDownload)
        percent = downloaded * 100 / downloadTotal;
    else
        percent = uploaded * 100 / uploadTotal;
    if (self->progressCb(self->progressUser, percent))
        return 1;
    return self->isStop;
}

size_t cloudCurl::writeData(void *data, size_t size, size_t count, void *user)
{
    cloudCurl *self = (cloudCurl *)user;
    return self->writeCb(self->writeUser, data, size * count);
}

curl_mime *cloudCurl::getMime(void *curl)
{
    if (!curl || mimes.size() == 0)
        return NULL;
    curl_mime *mime = curl_mime_init(curl);
    for (auto &item : mimes) {
        curl_mimepart *part = curl_mime_addpart(mime);
        curl_mime_name(part, item.name.c_str());
        if (item.type == 0)
            curl_mime_data(part, item.data.c_str(), CURL_ZERO_TERMINATED);
        else
            curl_mime_filedata(part, item.data.c_str());
    }
    return mime;
}

bool is_url_encoded(const char *url)
{
    if (!url)
        return false;
    size_t length = strlen(url);
    for (size_t i = 0; i < length; i++) {
        if (url[i] == '%') {
            if (i + 2 < length && isxdigit(url[i + 1]) && isxdigit(url[i + 2]))
                return true;
        } else if (url[i] & 0x80) {
            return false;
        }
    }
    return false;
}

bool contains_chinese(const char *text)
{
    if (!text)
        return false;
    for (size_t i = 0; text[i]; i++) {
        unsigned char c = text[i];
        if (c >= 0xe0 && c <= 0xef && i + 2 < strlen(text) && 
            text[i + 1] >= 0x80 && text[i + 1] <= 0xbf && text[i + 2] >= 0x80 && text[i + 2] <= 0xbf)
            return true;
    }
    return false;
}

std::string encodeFilename(void *curl, std::string &url)
{
    size_t slash = url.find_last_of("/");
    if (slash == std::string::npos)
        return url;
    std::string name = url.substr(slash + 1);
    std::string result = url.substr(0, slash + 1);
    char *encoded = curl_easy_escape(curl, name.c_str(), 0);
    if (encoded) {
        result += std::string(encoded);
        curl_free(encoded);
    } else {
        result = url;
    }
    return result;
}

int cloudCurl::curlRun()
{
    int ret = 0;
    CURL *curl = curl_easy_init();
    curl_mime *mime = getMime(curl);
    if (curl) {
        curl_easy_setopt(curl, CURLOPT_VERBOSE, 0L);
        curl_easy_setopt(curl, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_1_1);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 10L);
        curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "http");
        if (strstr(url.c_str(), "https:")) {
            curl_easy_setopt(curl, CURLOPT_DEFAULT_PROTOCOL, "https");
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
            curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 0L);
        }
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeout);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, connectTimeout);
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method.c_str());
        std::string encodedUrl = url;
        if (!is_url_encoded(url.c_str()))
            encodedUrl = encodeFilename(curl, url);
        logcImpl(1, "src/cloudTools/cloudCurl.cpp:168", "cloudCurl encoded url:%s", encodedUrl.c_str());
        curl_easy_setopt(curl, CURLOPT_URL, encodedUrl.c_str());
        if (headers)
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
        if (!body.empty()) {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, body.size());
        }
        if (headCb) {
            curl_easy_setopt(curl, CURLOPT_HEADER, 0L);
            curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, httpHeadProc);
            curl_easy_setopt(curl, CURLOPT_HEADERDATA, this);
        }
        if (writeCb) {
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeData);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, this);
        }
        if (progressCb) {
            curl_easy_setopt(curl, CURLOPT_PROGRESSFUNCTION, progressProc);
            curl_easy_setopt(curl, CURLOPT_PROGRESSDATA, this);
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        } else {
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 1L);
        }
        if (mime)
            curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);
        long httpCode = 0;
        CURLcode code = curl_easy_perform(curl);
        CURLcode info = curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &httpCode);
        if (code != CURLE_OK || info != CURLE_OK || httpCode != 200) {
            logcImpl(3, "src/cloudTools/cloudCurl.cpp:210", "curl_easy_perform failed code:%d httpcode:%d ret:%s\n", code, httpCode,
                     curl_easy_strerror(code));
            ret = -1;
        }
        curl_easy_cleanup(curl);
    } else {
        logcImpl(3, "src/cloudTools/cloudCurl.cpp:216", "curl_easy_init failed");
        ret = -1;
    }
    if (headers)
        curl_slist_free_all(headers);
    if (mime)
        curl_mime_free(mime);
    return ret;
}

cloudCurl::cloudCurl(const std::string &method, const std::string &url, const std::string &body, curl_slist *headers,
                     const std::vector<cloudMime> &mimes)
{
    this->method = method;
    this->url = url;
    this->headers = headers;
    this->body = body;
    this->mimes = mimes;
    timeout = 10;
    connectTimeout = 10;
    writeUser = NULL;
    progressUser = NULL;
    isStop = false;
}
