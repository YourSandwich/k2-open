/* Hands a request of the page to the video program and its answer back to the page. web-server 1.1.8.0's
 * Server/WebrtcMsg.h, inline from 0xa4020 and 0xb7970. GPLv3. */
#ifndef WEBRTC_MSG_H
#define WEBRTC_MSG_H

#include <string.h>
#include <sys/sysinfo.h>

#include <atomic>
#include <map>
#include <mutex>
#include <string>

#include "Message/ServerMessage.h"
#include "HttpServer.h"
#include "MsgFrame.h"
#include "logc.h"

inline long long uptime()
{
    struct sysinfo info;
    if (sysinfo(&info) != 0) {
        return 0;
    }
    return info.uptime;
}

/* One request that waits for its answer. */
class WebrtcRequest {
public:
    WebrtcRequest()
    {
        m_msgId = 0;
        m_createTime = 0;
        m_ctx = nullptr;
    }

    WebrtcRequest(const HttpContextPtr &ctx)
    {
        m_msgId = 0;
        m_createTime = uptime();
        m_ctx = ctx;
    }

    void sendToWebrtc(const std::string &body)
    {
        logcImpl(1, __FILE__ ":46", "webrtcMsg sendToWebrtc msgId %d", m_msgId);
        MsgFrame frame;
        memset(&frame, 0, sizeof(frame));
        frame.mtype = 1;
        frame.origin = m_msgId;
        frame.cmd = 0;
        frame.len = body.size();
        memcpy(frame.data, body.c_str(), body.size() < MSG_FRAME_DATA ? body.size() : MSG_FRAME_DATA);
        size_t size = body.size() + offsetof(MsgFrame, data);
        sendMsgToWebrtc(&frame, size);
    }

    void responseClient(const char *data, int len)
    {
        logcImpl(1, __FILE__ ":53", "webrtcMsg responseClient createTime %d,len %d", m_createTime, len);
        m_ctx->response->Set("Content-Type", "text/plain");
        m_ctx->response->Set("Access-Control-Allow-Origin", "*");
        m_ctx->response->Set("Access-Control-Allow-Headers", "DNT,X-CustomHeader,Keep-Alive,User-Agent,X-Requested-With,If-Modified-Since,Cache-Control,Content-Type,Sample-Source");
        std::string body(data, len);
        m_ctx->response->SetBody(body);
        m_ctx->send();
    }

    void responseError()
    {
        logcImpl(1, __FILE__ ":64", "webrtcMsg responseError createTime %d", m_createTime);
        m_ctx->setStatus(HTTP_STATUS_NOT_FOUND);
        m_ctx->response->Set("Content-Type", "text/html");
        m_ctx->response->SetBody("<center><h1>time out</h1></center>");
        m_ctx->send();
    }

    unsigned int m_msgId;
    HttpContextPtr m_ctx;
    unsigned int m_createTime;
};

class WebrtcMsg {
public:
    static WebrtcMsg *GetInstance()
    {
        if (m_instance == NULL) {
            m_instance = new WebrtcMsg();
        }
        return m_instance;
    }

private:
    WebrtcMsg()
    {
        m_nextId = 0;
    }

public:
    void add(WebrtcRequest &request)
    {
        m_nextId++;
        request.m_msgId = m_nextId;
        logcImpl(1, __FILE__ ":97", "webrtcMsg add msgId %d,starttime %d", request.m_msgId, request.m_createTime);
        std::lock_guard<std::mutex> lock(m_mutex);
        m_requests[request.m_msgId] = request;
    }

    void process(unsigned int msgId, const char *data, int len)
    {
        logcImpl(1, __FILE__ ":104", "webrtcMsg process msgId %d", msgId);
        std::lock_guard<std::mutex> lock(m_mutex);
        auto it = m_requests.find(msgId);
        if (it == m_requests.end()) {
            return;
        }
        it->second.responseClient(data, len);
        m_requests.erase(msgId);
    }

    void checkTimeout()
    {
        if (m_requests.empty()) {
            return;
        }
        std::lock_guard<std::mutex> lock(m_mutex);
        unsigned int now = uptime();
        for (auto it = m_requests.begin(); it != m_requests.end();) {
            if (now - it->second.m_createTime > 10) {
                it->second.responseError();
                it = m_requests.erase(it);
            } else {
                it++;
            }
        }
    }

private:
    std::atomic<int> m_nextId;
    std::map<int, WebrtcRequest> m_requests;
    std::mutex m_mutex;
    static WebrtcMsg *m_instance;
};

#endif
