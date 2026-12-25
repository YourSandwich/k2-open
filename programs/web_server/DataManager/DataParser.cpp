/* Takes a message of the page apart and hands each key to CommondProc. web-server 1.1.8.0's DataManager/DataParser.cpp
 * (0x2881c-0x29074). GPLv3. */
#include "DataParser.h"

#include <iostream>

#include "CommondProc.h"

std::atomic<int> DataParser::m_nextId;

int DataParser::proc(int type, const std::string &key, json_object *value)
{
    std::string resp;
    if (type == 0) {
        resp = CommondProc::GetInstance()->GetCmdProc(m_channelId, key, value);
    } else {
        resp = CommondProc::GetInstance()->SetCmdProc(m_channelId, key, value);
    }
    return procResp(type, resp);
}

int DataParser::procResp(int, const std::string &resp)
{
    if (resp.size() == 0) {
    } else if (resp == "-1") {
    } else {
        logcImpl(1, "DataManager/DataParser.cpp:34", "procResp send m_channelId = %d,resp %s \n", m_channelId, resp.c_str());
        m_channel->send(resp);
    }
    return 0;
}

int DataParser::parse(const std::string &msg)
{
    json_object *root = json_tokener_parse(msg.c_str());
    if (!root || !json_object_is_type(root, json_type_object)) {
        logcImpl(3, "DataManager/DataParser.cpp:45", "error json msg:%s \n", msg.c_str());
        if (root) {
            json_object_put(root);
        }
        return -1;
    }
    json_object *modeCode = json_object_object_get(root, "ModeCode");
    if (modeCode && json_object_is_type(modeCode, json_type_string)) {
        if (root) {
            json_object_put(root);
        }
        m_channel->send("ok");
        return 0;
    }
    json_object *method = json_object_object_get(root, "method");
    json_object *params = json_object_object_get(root, "params");
    if (method && json_object_is_type(method, json_type_string) && json_object_get_string(method) && params &&
        json_object_is_type(params, json_type_object)) {
        if (strcmp(json_object_get_string(method), "set") == 0) {
            json_object *file = NULL;
            json_object_object_foreach(params, key, value) {
                if (std::string(key) == "opGcodeFile") {
                    file = params;
                } else {
                    proc(1, key, value);
                }
            }
            if (file) {
                proc(1, "opGcodeFile", file);
            }
        } else if (strcmp(json_object_get_string(method), "get") == 0) {
            json_object_object_foreach(params, key, value) {
                proc(0, key, value);
            }
        }
    } else {
        logcImpl(3, "DataManager/DataParser.cpp:82", "ignore:%s \n", msg.c_str());
    }
    json_object_put(root);
    return 0;
}

int DataParser::recv(const std::string &msg, int)
{
    parse(msg);
    return msg.size();
}
