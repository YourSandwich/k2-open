/* web-server 1.1.8.0's Client/factoryData.cpp (0x1fb58-0x22474). Its servers and the credentials of its login stay in
 * the user's image (stock_data.tsv). It runs only while the system configuration names a factory test. GPLv3. */
#include "factoryData.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <iostream>

#include "DataManager/AttributeProc.h"
#include "Message/ServerMessage.h"
#include "HttpClient.h"
#include "JsonUtil.hpp"
#include "MsgSend.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "stock_data.h"

json_object *FactoryReport::toJson()
{
    json_object *json = json_object_new_object();
    add_string(json, "dnNumber", dnNumber.c_str());
    add_string(json, "printDoc", printDoc.c_str());
    add_string(json, "timeType", timeType.c_str());
    add_string(json, "textType", textType.c_str());
    add_string(json, "printTime", printTime.c_str());
    add_string(json, "errorCode", errorCode.c_str());
    add_string(json, "errorName", errorName.c_str());
    return json;
}

FactoryReport::FactoryReport(const std::string &sn, const std::string &file, const std::string &time, const std::string &text,
              const std::string &printTime, const std::string &code)
{
    dnNumber = sn;
    printDoc = file;
    timeType = time;
    textType = text;
    this->printTime = printTime;
    errorCode = code;
}

std::string FactoryReport::toText()
{
    json_object *list = json_object_new_array();
    json_object_array_add(list, toJson());
    std::string text = json_object_to_json_string(list);
    json_object_put(list);
    logcImpl(1, "Client/factoryData.cpp:37", "data=%s\n", text.c_str());
    return text;
}

std::string FactoryData::serverAddrByType()
{
    std::string url = FACTORY_SERVER;
    switch (m_addrType) {
    case 0:
        url = FACTORY_SERVER_TEST_1;
        break;
    case 1:
        url = FACTORY_SERVER_TEST_2;
        break;
    case 2:
        url = FACTORY_SERVER;
        break;
    default:
        break;
    }
    logcImpl(1, "Client/factoryData.cpp:58", "serverAddrByType type=%d url=%s\n", m_addrType, url.c_str());
    return url;
}

int FactoryData::getToken()
{
    HttpRequest req;
    HttpResponse resp;
    req.method = HTTP_POST;
    req.url = serverAddrByType() + FACTORY_TOKEN_REQUEST;
    req.timeout = m_connectTimeout;
    req.connect_timeout = m_timeout;
    logcImpl(1, "Client/factoryData.cpp:70", "url %s\n", req.url.c_str());
    hv::HttpClient client;
    int ret = client.send(&req, &resp);
    logcImpl(1, "Client/factoryData.cpp:75", "http %s %s status=%d bodyLen=%zu\n", http_method_str(req.method), req.url.c_str(),
             resp.status_code, resp.body.size());
    if (ret == 0 && resp.status_code == HTTP_STATUS_OK) {
        JsonText json(resp.body);
        m_token = get_string(json.get(), "access_token");
        logcImpl(1, "Client/factoryData.cpp:80", "accessToken=%s\n", m_token.c_str());
        return 0;
    }
    return -1;
}

int FactoryData::report(FactoryReport *report)
{
    HttpRequest req;
    HttpResponse resp;
    req.method = HTTP_POST;
    req.url = serverAddrByType() + "/hitf/v2p/rest/invoke/receivePrintData";
    req.timeout = m_connectTimeout;
    req.connect_timeout = m_timeout;
    req.body = report->toText();
    req.headers["Content-Type"] = "application/json";
    req.headers["Authorization"] = "Bearer " + m_token;
    hv::HttpClient client;
    int ret = client.send(&req, &resp);
    if (ret == 0) {
        logcImpl(1, "Client/factoryData.cpp:103", "http %s %s status=%d bodyLen=%s\n", http_method_str(req.method), req.url.c_str(),
                 resp.status_code, resp.body.c_str());
        if (resp.status_code == HTTP_STATUS_OK) {
            JsonText json(resp.body);
            bool success = get_bool(json.get(), std::string("success"), false);
            int statusCode = get_int(json.get(), "statusCode", 0);
            std::string message = get_string(json.get(), "message");
            logcImpl(1, "Client/factoryData.cpp:110", "success=%d statusCode=%d message=%s \n", success, statusCode, message.c_str());
            json_object *rows = get_array(json.get(), "rows");
            if (rows && json_object_array_length(rows) != 0) {
                json_object *row = json_object_array_get_idx(rows, 0);
                std::string status = get_string(row, "status");
                std::string text = get_string(row, "message");
                if (status == "E") {
                    logcImpl(3, "Client/factoryData.cpp:119", "mes receivePrintData error, message=%s\n", text.c_str());
                    PrinterState &state = AttributeProc::GetInstance()->getState();
                    if (state.deviceStatus == 1) {
                        if (state.prepareStage < 100) {
                            stopPrint(text);
                        } else if (state.prepareStage == 100) {
                            pausePrint(text);
                        }
                    } else {
                        logcImpl(2, "Client/factoryData.cpp:131", "mes report error while not printing, deviceState = %d", state.deviceStatus);
                    }
                }
                printf("rows status :%s message:%s\n", status.c_str(), text.c_str());
            }
            return 0;
        }
        ret = resp.status_code;
    }
    return ret;
}

FactoryReport *FactoryData::takeReport()
{
    std::lock_guard<std::mutex> lock(m_reportsMutex);
    if (m_reports.empty()) {
        return NULL;
    }
    FactoryReport *report = m_reports.front();
    m_reports.erase(m_reports.begin());
    return report;
}

int FactoryData::taskRun()
{
    while (true) {
        FactoryReport *next = takeReport();
        if (next == NULL) {
            break;
        }
        for (int seconds = 1; seconds <= 4; seconds *= 2) {
            int ret = report(next);
            if (ret == 0) {
                break;
            }
            if (ret == 401) {
                ret = getToken();
                if (ret != 0) {
                    logcImpl(3, "Client/factoryData.cpp:177", "getToken failed\n");
                }
            } else if (ret >= 400 && ret < 500) {
                break;
            }
            sleep(seconds);
        }
        delete next;
    }
    return 0;
}

int FactoryData::taskInit()
{
    for (int i = 0; i < 3; i++) {
        int ret = getToken();
        if (ret == 0) {
            break;
        }
    }
    return 0;
}

std::string FactoryData::getSn()
{
    return AttributeProc::GetInstance()->getState().deviceName;
}

void FactoryData::clearReports()
{
    std::lock_guard<std::mutex> lock(m_reportsMutex);
    for (auto &report : m_reports) {
        delete report;
    }
    m_reports.clear();
}

std::string FactoryData::timeText()
{
    time_t now = time(NULL);
    struct tm local = {};
    char text[32];
    localtime_r(&now, &local);
    strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local);
    return text;
}

void FactoryData::printStart(const std::string &file)
{
    if (!isOn()) {
        return;
    }
    m_fileName = file.substr(file.find_last_of('/') + 1);
    m_isEnded = false;
    m_lastFault = 0;
    {
        std::lock_guard<std::mutex> lock(m_reasonMutex);
        m_reason.clear();
    }
    clearReports();
    FactoryReport *report = new FactoryReport(getSn(), m_fileName, "1", std::to_string(m_type), timeText(), "");
    std::lock_guard<std::mutex> lock(m_reportsMutex);
    m_reports.push_back(report);
}

void FactoryData::printEnd(bool isDone)
{
    if (!isOn()) {
        return;
    }
    if (m_isEnded) {
        return;
    }
    m_isEnded = true;
    std::string reason;
    {
        std::lock_guard<std::mutex> lock(m_reasonMutex);
        reason.swap(m_reason);
    }
    FactoryReport *report = NULL;
    if (isDone && reason.empty()) {
        report = new FactoryReport(getSn(), m_fileName, "3", std::to_string(m_type), timeText(), "");
    } else {
        PrinterState &state = AttributeProc::GetInstance()->getState();
        report = new FactoryReport(getSn(), m_fileName, "2", std::to_string(m_type), timeText(), std::to_string(state.faultCode));
        if (!state.faultText.empty()) {
            report->setErrorName(state.faultText);
        } else {
            report->setErrorName(reason.empty() ? "异常" : reason);
        }
    }
    std::lock_guard<std::mutex> lock(m_reportsMutex);
    m_reports.emplace_back(report);
}

void FactoryData::fault()
{
    if (!isOn()) {
        return;
    }
    PrinterState &state = AttributeProc::GetInstance()->getState();
    if (state.faultCode == 0 || state.faultCode == m_lastFault) {
        return;
    }
    m_lastFault = state.faultCode;
    FactoryReport *report = new FactoryReport(getSn(), m_fileName, "4", std::to_string(m_type), timeText(), std::to_string(state.faultCode));
    report->setErrorName(state.faultText.empty() ? "异常" : state.faultText);
    std::lock_guard<std::mutex> lock(m_reportsMutex);
    m_reports.emplace_back(report);
}

void FactoryData::pausePrint(const std::string &reason)
{
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_pause = 1;
    print.pause = 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, WEB_CONTROL_PRINT, web_control_print, &print);
    sendToMaster(&frame, size);
    showText(reason);
}

void FactoryData::stopPrint(const std::string &reason)
{
    {
        std::lock_guard<std::mutex> lock(m_reasonMutex);
        m_reason = reason;
    }
    WebControlPrint print = WEB_CONTROL_PRINT__INIT;
    print.has_stop = 1;
    print.stop = 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, WEB_CONTROL_PRINT, web_control_print, &print);
    sendToMaster(&frame, size);
    showText(reason);
}

void FactoryData::showText(const std::string &text)
{
    SendString string = SEND_STRING__INIT;
    string.str.data = (uint8_t *)text.c_str();
    string.str.len = text.size() + 1;
    MSG_FRAME_PACK(MSG_ORIGIN_WEB_SERVER, WEB_SHOW_TEXT, send_string, &string);
    sendToMaster(&frame, size);
}

void FactoryData::setType(int type)
{
    if (type == m_type) {
        return;
    }
    m_isEnded = true;
    clearReports();
    m_type = type;
    if (isOn()) {
        start();
    } else {
        stop();
    }
}

bool FactoryData::isOn()
{
    return m_type > 0 && m_type <= 4;
}
