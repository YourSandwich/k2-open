/* The page's HTTP server on port 80. web-server 1.1.8.0's Server/Httpd.h. GPLv3. */
#ifndef HTTPD_H
#define HTTPD_H

#include <memory>

#include "HttpServer.h"
#include "WebSocket.h"

class Httpd : public hv::HttpServer {
public:
    Httpd();
    ~Httpd();
    int ParseConfile(const char *confile);
    int setDefaults();
    void start();

private:
    hv::HttpService m_service;
    std::shared_ptr<WebSocket> m_webSocket;
};

#endif
