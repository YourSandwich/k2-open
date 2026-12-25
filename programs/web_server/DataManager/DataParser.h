/* One connected page: its number, its channel, and the commands it sends. web-server 1.1.8.0's DataManager/DataParser.h,
 * inline parts from 0xd17ac. GPLv3. */
#ifndef DATA_PARSER_H
#define DATA_PARSER_H

#include <json-c/json.h>

#include <atomic>
#include <string>

#include "WebSocketServer.h"

class DataParser {
public:
    DataParser()
    {
        m_channelId = 0;
        m_channel = nullptr;
    }

    int setId()
    {
        m_channelId = m_nextId++;
        return m_channelId;
    }

    void setChannel(WebSocketChannelPtr channel)
    {
        m_channel = channel;
    }

    int getId()
    {
        return m_channelId;
    }

    int proc(int type, const std::string &key, json_object *value);
    int procResp(int type, const std::string &resp);
    int parse(const std::string &msg);
    int recv(const std::string &msg, int opcode);

private:
    int m_channelId;
    WebSocketChannelPtr m_channel;
    static std::atomic<int> m_nextId;
};

#endif
