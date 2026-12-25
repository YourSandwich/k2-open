// One HTTP request over libcurl, with the parts of a form and the callbacks for its answer.
#pragma once
#include <curl/curl.h>

#include <functional>
#include <string>
#include <vector>

struct cloudMime {
    cloudMime(unsigned int type, const std::string &name, const std::string &data) : type(type), name(name), data(data) {}

    unsigned int type;  // 0: data is the content, else the path of a file
    std::string name;
    std::string data;
};

class cloudCurl {
public:
    cloudCurl(const std::string &method, const std::string &url, const std::string &body, curl_slist *headers,
              const std::vector<cloudMime> &mimes);
    int curlRun();

    void setTimeout(int timeout, int connectTimeout)
    {
        this->timeout = timeout;
        this->connectTimeout = connectTimeout;
    }
    void setWriteCb(void *user, std::function<int(void *, void *, int)> cb)
    {
        writeUser = user;
        writeCb = cb;
    }
    void setProgressCb(void *user, std::function<int(void *, int)> cb, bool isDownload)
    {
        this->isDownload = isDownload;
        progressUser = user;
        progressCb = cb;
    }
    void setHeadCb(void *user, std::function<int(void *, void *, int)> cb)
    {
        headUser = user;
        headCb = cb;
    }

    static size_t httpHeadProc(char *data, size_t size, size_t count, void *user);
    static int progressProc(void *user, double downloadTotal, double downloaded, double uploadTotal, double uploaded);
    static size_t writeData(void *data, size_t size, size_t count, void *user);

    std::string url;
    std::string method;
    curl_slist *headers;
    std::string body;
    std::vector<cloudMime> mimes;
    int timeout;
    int connectTimeout;
    void *writeUser;
    std::function<int(void *, void *, int)> writeCb;
    void *progressUser;
    bool isDownload;
    std::function<int(void *, int)> progressCb;
    void *headUser;
    std::function<int(void *, void *, int)> headCb;
    bool isStop;

private:
    curl_mime *getMime(void *curl);
};
