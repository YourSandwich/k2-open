/* The page's live connection on port 9999. web-server 1.1.8.0's Server/WebSocket.h, inline parts from 0xd16dc. GPLv3. */
#ifndef WEB_SOCKET_H
#define WEB_SOCKET_H

#include <map>
#include <memory>
#include <string>

#include "WebSocketServer.h"
#include "EventLoop.h"
#include "FileManager.h"
#include "hlog.h"
#include "hssl.h"

class WebSocket : public hv::HttpServer {
public:
    enum { PORT = 9999, SSL_PORT = 9998 };

    WebSocket();

    ~WebSocket()
    {
        m_isStopped = true;
        stop();
    }

    int getClientNum()
    {
        return m_channels.size();
    }

    static std::shared_ptr<WebSocket> GetInstance()
    {
        return m_instance;
    }

    hv::WebSocketService *getService()
    {
        return &m_service;
    }

    void onclose(const WebSocketChannelPtr &channel);
    void onopen(const WebSocketChannelPtr &channel, const HttpRequestPtr &req);
    void onmessage(const WebSocketChannelPtr &channel, const std::string &msg);
    void sendAll(const std::string &msg);
    void sendTo(int id, const std::string &msg);
    void AddPropTimer();
    void DelPropTimer();
    void onTimer();

private:
    hv::HttpService m_http;
    hv::WebSocketService m_service;
    std::map<int, WebSocketChannelPtr> m_channels;
    std::mutex m_mutex;
    hv::TimerID m_timer;
    bool m_isStopped;
    static std::shared_ptr<WebSocket> m_instance;
};

#endif
