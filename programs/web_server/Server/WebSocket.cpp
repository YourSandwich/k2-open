/* web-server 1.1.8.0's Server/WebSocket.cpp (0xcee0c-0xd129c). GPLv3. */
#include "WebSocket.h"

#include <iostream>

#include "DataManager/DataParser.h"
#include "DataManager/AttributeProc.h"
#include "DataManager/CommondProc.h"
#include "Server/WebrtcMsg.h"
#include "logc.h"

std::shared_ptr<WebSocket> WebSocket::m_instance(new WebSocket());

WebSocket::WebSocket()
{
    hlog_set_level(LOG_LEVEL_SILENT);
    m_http.GET("/ping", [](const HttpContextPtr &ctx) { return ctx->send("pong"); });
    registerHttpService(&m_http);
    m_service.onclose = [this](const WebSocketChannelPtr &channel) { onclose(channel); };
    m_service.onopen = [this](const WebSocketChannelPtr &channel, const HttpRequestPtr &req) { onopen(channel, req); };
    m_service.onmessage = [this](const WebSocketChannelPtr &channel, const std::string &msg) { onmessage(channel, msg); };
    setPort(PORT);
    ws = &m_service;
    m_timer = INVALID_TIMER_ID;
    m_isStopped = false;
    if (strcmp(hssl_backend(), "nossl") != 0) {
        https_port = SSL_PORT;
        printf("start wss websocket port");
        hssl_ctx_opt_t option;
        memset(&option, 0, sizeof(option));
        option.crt_file = FileManagerGetCertServerCrtPath();
        option.key_file = FileManagerGetCertServerKeyPath();
        option.endpoint = HSSL_SERVER;
        if (newSslCtx(&option) != 0) {
            printf("newSslCtx failed!\n");
        }
    }
    start();
}

void WebSocket::onclose(const WebSocketChannelPtr &channel)
{
    logcImpl(1, "Server/WebSocket.cpp:60", "onclose = %s socknum %d", channel->peeraddr().c_str(), m_channels.size());
    std::shared_ptr<DataParser> parser = channel->getContextPtr<DataParser>();
    int id = parser->getId();
    m_mutex.lock();
    m_channels.erase(id);
    m_mutex.unlock();
    if (m_channels.size() == 0) {
        DelPropTimer();
    }
    channel->deleteContextPtr();
    if (!m_isStopped) {
        AttributeProc::GetInstance()->setClientNum(m_channels.size());
    }
}

void WebSocket::onopen(const WebSocketChannelPtr &channel, const HttpRequestPtr &)
{
    logcImpl(1, "Server/WebSocket.cpp:76", "onopen: %s socknum %d\n", channel->peeraddr().c_str(), m_channels.size());
    std::shared_ptr<DataParser> parser = channel->newContextPtr<DataParser>();
    int id = parser->setId();
    parser->setChannel(channel);
    std::string all = AttributeProc::GetInstance()->getAll();
    if (all.size() > 0) {
        channel->send(all);
    }
    m_mutex.lock();
    m_channels[id] = channel;
    m_mutex.unlock();
    AttributeProc::GetInstance()->setClientNum(m_channels.size());
    AddPropTimer();
}

void WebSocket::onmessage(const WebSocketChannelPtr &channel, const std::string &msg)
{
    logcImpl(1, "Server/WebSocket.cpp:93", "onmessage addr = %s msg:%s", channel->peeraddr().c_str(), msg.c_str());
    std::shared_ptr<DataParser> parser = channel->getContextPtr<DataParser>();
    parser->recv(msg, channel->opcode);
}

void WebSocket::sendAll(const std::string &msg)
{
    if (m_channels.size() == 0) {
        return;
    }
    logcImpl(1, "Server/WebSocket.cpp:101", "send socketnum = %d msg:%s", m_channels.size(), msg.c_str());
    std::map<int, WebSocketChannelPtr>::iterator it;
    m_mutex.lock();
    for (it = m_channels.begin(); it != m_channels.end(); ++it) {
        it->second->send(msg);
    }
    m_mutex.unlock();
}

void WebSocket::sendTo(int id, const std::string &msg)
{
    logcImpl(1, "Server/WebSocket.cpp:112", "send socketid = %d msg:%s", id, msg.c_str());
    m_mutex.lock();
    auto it = m_channels.find(id);
    if (it != m_channels.end()) {
        it->second->send(msg);
    }
    m_mutex.unlock();
}

void WebSocket::AddPropTimer()
{
    if (m_timer == INVALID_TIMER_ID) {
        m_timer = hv::setInterval(1000, [this](hv::TimerID) {
            onTimer();
            CommondProc::GetInstance()->checkTimeout();
        });
    }
}

void WebSocket::DelPropTimer()
{
    if (m_timer != INVALID_TIMER_ID) {
        hv::killTimer(m_timer);
        m_timer = INVALID_TIMER_ID;
    }
}

void WebSocket::onTimer()
{
    WebrtcMsg::GetInstance()->checkTimeout();
    std::string changed = AttributeProc::GetInstance()->getChanged();
    if (changed.size() > 0) {
        sendAll(changed);
    }
}
