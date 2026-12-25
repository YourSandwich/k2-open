// Downloads a file under the name the server gives and checks its CRC-64.
#pragma once
#include <stdio.h>

#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "crealityCloud.h"

class cloudDownload {
public:
    ~cloudDownload();
    void Start(cloudDownloadOptions_t &options);
    void Stop();

    cloudDownloadOptions_t options;
    std::thread thread;
    FILE *file;
    int isRunning;
    int lastPercent;
    std::string fileName;
    std::string crc64;

private:
    unsigned char FromHex(unsigned char c);
    std::string UrlDecode(std::string text);
    void DownloadFileThread(void *);
    static size_t DownloadHttpHeade(char *data, size_t size, size_t count, void *user);
    static size_t DownloadWriteFile(void *data, size_t size, size_t count, void *user);
    static int DownloadFileProgress(void *user, int percent);
};

class singleDowload {
public:
    singleDowload() { isRunning = false; }
    ~singleDowload()
    {
        download.Stop();
        isRunning = false;
    }
    static std::shared_ptr<singleDowload> getInstance() { return m_instance; }
    int Start(cloudDownloadOptions_t &options);

    bool isRunning;
    cloudDownload download;
    std::function<int(int, std::string)> onState;

    static std::shared_ptr<singleDowload> m_instance;
};
