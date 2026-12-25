/* Stock never calls this file: only LaserFlowDetector holds an AiServer, and no code makes one. The requests to the AI
 * server over its local socket, as a class; AppFuncModule.c has them in C, and those run. master-server 1.1.8.0's
 * Control/CppModule/ai_server.cpp, 1:1 reference: the 27 requests repeat one text, as stock's do. GPLv3. */
#include "ai_server.hpp"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iostream>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>

extern "C" {
#include "FileManager.h"
#include "SystemCmd.h"
}
#include "jsoncpp_utility.hpp"
#include "logc.h"

#define POINT_CLOUD_FOLDER "/tmp/pointCloud"

AiServer::AiServer() : fd(-1)
{
}

AiServer::~AiServer()
{
    if (fd != -1) {
        close(fd);
    }
}

void AiServer::savePointCloud(const Json::Value &points)
{
    logcImpl(1, "Control/CppModule/ai_server.cpp:34", "saveFlowDetectPointCloudData\n");
    if (access(POINT_CLOUD_FOLDER, F_OK) != 0) {
        char cmd[128] = {0};
        snprintf(cmd, sizeof(cmd), "mkdir -p '%s'", POINT_CLOUD_FOLDER);
        char output[512] = {0};
        if (!SystemCmdGetOutput(cmd, output, sizeof(output))) {
            logcImpl(2, "Control/CppModule/ai_server.cpp:46", "system fail! res = %s\n", output);
        }
    }
    char path[128] = {0};
    struct timeval now;
    gettimeofday(&now, NULL);
    time_t seconds = now.tv_sec;
    struct tm *local = localtime(&seconds);
    char stamp[80] = {0};
    int ms = now.tv_usec / 1000;
    strftime(stamp, 80, "%Y-%m-%d %H-%M-%S", local);
    snprintf(path, sizeof(path), "%s/%s.%03d.json", POINT_CLOUD_FOLDER, stamp, ms);
    if (JsonCppUtility::writeJsonToFile(points, path, true)) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:62", "Point cloud data saved to %s\n", path);
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:66", "Failed to save point cloud data to file: %s\n", path);
    }
}

int AiServer::connectServer()
{
    unlink(FileManagerGetTmpAiClentUdsPath());
    int client = socket(AF_UNIX, SOCK_STREAM, 0);
    if (client == -1) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:86", "create ai server socket fail\n");
        fd = -1;
        return -1;
    }
    struct sockaddr_un own;
    own.sun_family = AF_UNIX;
    strcpy(own.sun_path, FileManagerGetTmpAiClentUdsPath());
    if (bind(client, (struct sockaddr *)&own, sizeof(own)) == -1) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:97", "bind ai server socket fail,error: %s(errno: %d)\n",
                 strerror(errno), errno);
        close(client);
        fd = -1;
        return -1;
    }
    struct sockaddr_un server;
    server.sun_family = AF_UNIX;
    strcpy(server.sun_path, FileManagerGetTmpAiServerUdsPath());
    if (connect(client, (struct sockaddr *)&server, sizeof(server)) == -1) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:109", "connect ai server socket fail, error: %s(errno: %d)\n",
                 strerror(errno), errno);
        close(client);
        fd = -1;
        return -1;
    }
    fd = client;
    return client;
}

int AiServer::sendRequest(const Json::Value &request)
{
    std::string text;
    if (!JsonCppUtility::writeJsonToString(request, text)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:133", "Failed to serialize JSON data\n");
        return -1;
    }
    int ret = send(fd, text.c_str(), text.length(), 0);
    char end[10] = {0};
    end[0] = 3;
    ret = send(fd, end, 1, 0);
    return ret;
}

int AiServer::recvReply(char *buf, int size, int timeoutMs)
{
    int got = 0;
    while (true) {
        fd_set readable;
        FD_ZERO(&readable);
        FD_SET(fd, &readable);
        struct timeval timeout;
        timeout.tv_sec = 0;
        timeout.tv_usec = timeoutMs * 1000;
        int ready = select(fd + 1, &readable, NULL, NULL, &timeout);
        if (ready != 0) {
            got += read(fd, &buf[got], size - got);
            if (buf[got - 1] == 3) {
                return got;
            }
            if (got >= size) {
                return -2;
            }
        } else {
            return -1;
        }
    }
}

int AiServer::openFlow()
{
    Json::Value request;
    request["control"] = "open_flow";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:199", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:207", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:215", "JSON parsing error\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:221", "control cmd = %s", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:225", "get result json fail\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        if (root["result"].isMember("code") && root["result"]["code"].isInt()) {
            logcImpl(1, "Control/CppModule/ai_server.cpp:232", "set open flow res = %d",
                     root["result"]["code"].asInt());
            if (root["result"]["code"].asInt() == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:240", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:245", "get result json fail\n");
    }
    return -1;
}

int AiServer::closeFlow()
{
    Json::Value request;
    request["control"] = "close_flow";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:263", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:271", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:279", "JSON parsing error\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:285", "control cmd = %s", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:289", "get result json fail\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        if (root["result"].isMember("code") && root["result"]["code"].isInt()) {
            logcImpl(1, "Control/CppModule/ai_server.cpp:296", "set close flow res = %d",
                     root["result"]["code"].asInt());
            if (root["result"]["code"].asInt() == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:304", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:309", "get result json fail\n");
    }
    return -1;
}

int AiServer::getPointCloud(char *points, int timeoutMs)
{
    Json::Value request;
    request["control"] = "get_point_cloud";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:331", "send json to ai server fail\n");
        return -1;
    }
    char reply[102400] = {0};
    if (recvReply(reply, 102400, timeoutMs) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:339", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:347", "JSON parsing error\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:353", "control cmd = %s", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:357", "get result json fail\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        if (root["result"].isMember("code") && root["result"]["code"].isInt()) {
            logcImpl(1, "Control/CppModule/ai_server.cpp:365", "get point cloud res = %d",
                     root["result"]["code"].asInt());
            if (root["result"]["code"].asInt() == 0) {
                if (root["result"].isMember("point_cloud") && root["result"]["point_cloud"].isArray()) {
                    std::string text;
                    JsonCppUtility::writeJsonToString(root["result"]["point_cloud"], text);
                    strcat(points, text.c_str());
                    return 0;
                } else {
                    logcImpl(2, "Control/CppModule/ai_server.cpp:377", "get result json fail\n");
                }
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:383", "get result json fail\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:388", "get result json fail\n");
    }
    return 0;
}

int AiServer::getFlowDetection(float *width1, float *width2, float *width3)
{
    Json::Value request;
    request["control"] = "get_flow_detection";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:410", "send json to ai server fail\n");
        return -1;
    }
    char reply[102400] = {0};
    if (recvReply(reply, 102400, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:418", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:426", "Failed to parse JSON response from AI server\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:432", "control cmd = %s", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:436", "get result json fail: missing control command\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value &result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:445", "get flow result code = %d", code);
            if (code == 0) {
                if (result.isMember("point_cloud") && result["point_cloud"].isArray()) {
                    savePointCloud(result["point_cloud"]);
                }
                if (result.isMember("node1_width") && result["node1_width"].isDouble() &&
                    result.isMember("node2_width") && result["node2_width"].isDouble() &&
                    result.isMember("node3_width") && result["node3_width"].isDouble()) {
                    *width1 = (float)result["node1_width"].asDouble();
                    *width2 = (float)result["node2_width"].asDouble();
                    *width3 = (float)result["node3_width"].asDouble();
                    return 0;
                }
                logcImpl(2, "Control/CppModule/ai_server.cpp:466", "get result json fail: missing node width values\n");
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:472", "get result json fail: missing code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:477", "get result json fail: missing result object\n");
    }
    return -1;
}

int AiServer::getFirstFloorDetect(const Json::Value &layer1, const std::string &layer3, const Json::Value &layer2)
{
    Json::Value request;
    request["control"] = "get_first_floor_detect";
    request["layer1"] = layer1;
    request["layer2"] = layer2;
    request["layer3"] = layer3;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:502", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:510", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/CppModule/ai_server.cpp:513", "aiRecv=%s\n", reply);
    int ret = -1;
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:520", "parse ai response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:526", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:530", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:542", "get first layer res = %d\n", code);
            if (code == 0) {
                if (result.isMember("result") && result["result"].isInt()) {
                    ret = result["result"].asInt();
                }
                return ret;
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:553", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:558", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:563", "get result json fail - result\n");
    }
    return ret;
}

int AiServer::getFirstFloorDetectNew(const std::string &scan1Path, const std::string &scan2Path,
                                     const std::string &gcodePath, int *level)
{
    Json::Value request;
    request["control"] = "get_first_floor_detect_new";
    request["scan1_path"] = scan1Path;
    request["scan2_path"] = scan2Path;
    request["gcode_path"] = gcodePath;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:591", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 600000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:599", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:607", "parse ai response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:613", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:617", "get result json fail - control\n");
        return -1;
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:629", "get first layer res = %d\n", code);
            if (code == 0) {
                if (result.isMember("result") && result["result"].isInt()) {
                    *level = result["result"].asInt();
                    return 0;
                }
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:640", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:645", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:650", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getSelectLine(unsigned int count, const float *line1, const float *line2, const float *line3,
                            char *bestLine)
{
    Json::Value request;
    request["control"] = "get_select_line";
    Json::Value values1(Json::arrayValue);
    Json::Value values2(Json::arrayValue);
    Json::Value values3(Json::arrayValue);
    for (unsigned int i = 0; i < count; i++) {
        values1.append(line1[i]);
        values2.append(line2[i]);
        values3.append(line3[i]);
    }
    request["line1"] = values1;
    request["line2"] = values2;
    request["line3"] = values3;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:690", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:698", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:706", "parse ai response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:712", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:716", "get result json fail - control\n");
        return -1;
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:728", "get level value res = %d\n", code);
            if (code == 0) {
                if (result.isMember("best_line") && result["best_line"].isString()) {
                    std::string text = result["best_line"].asString();
                    snprintf(bestLine, 64, "%s", text.c_str());
                }
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:742", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:747", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getFlowDetectionNew(const std::string &flowTablePath, const std::string &flowLinePath, double *bestLine)
{
    Json::Value request;
    request["control"] = "get_flow_detection_new";
    request["flow_table_path"] = flowTablePath;
    request["flow_line_path"] = flowLinePath;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:773", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 40000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:781", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:789", "parse ai response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:795", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:799", "get result json fail - control\n");
        return -1;
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:811", "get flow detect new res = %d\n", code);
            if (code == 0) {
                if (result.isMember("best_line") && result["best_line"].isString()) {
                    std::string text = result["best_line"].asString();
                    char *end;
                    *bestLine = strtod(text.c_str(), &end);
                    if (*end != 0) {
                        logcImpl(2, "Control/CppModule/ai_server.cpp:821", "Conversion error, invalid number: %s\n",
                                 text.c_str());
                        return -1;
                    }
                    return 0;
                }
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:829", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:834", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:839", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserAutoTestResult(const std::string &scan1Path, const std::string &scan2Path, int *testResult)
{
    Json::Value request;
    request["control"] = "get_laser_auto_test_result";
    request["scan1_path"] = scan1Path;
    request["scan2_path"] = scan2Path;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:871", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 40000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:879", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:887", "parse ai response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:893", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:897", "get result json fail - control\n");
        return -1;
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:909", "get laser auto test response code = %d\n", code);
            if (code == 0) {
                if (result.isMember("result") && result["result"].isInt()) {
                    *testResult = result["result"].asInt();
                }
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:922", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:927", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::setLaserExposure(int exposure)
{
    Json::Value request;
    request["control"] = "set_laser_exposure";
    request["exposure"] = exposure;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:950", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:958", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:966", "parse laser response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:972", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:976", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:987", "set exposure res = %d\n", code);
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:995", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1000", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserExposure(int *exposure)
{
    Json::Value request;
    request["control"] = "get_laser_exposure";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1020", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1028", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1036", "parse laser response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1042", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1046", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            if (code == 0) {
                if (result.isMember("exposure") && result["exposure"].isInt()) {
                    *exposure = result["exposure"].asInt();
                    logcImpl(1, "Control/CppModule/ai_server.cpp:1062", "get laser exposure = %d\n", *exposure);
                    return 0;
                } else {
                    logcImpl(2, "Control/CppModule/ai_server.cpp:1067", "get exposure json fail\n");
                }
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1073", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1078", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::setLaserGain(int gain)
{
    Json::Value request;
    request["control"] = "set_laser_gain";
    request["gain"] = gain;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1099", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1107", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1115", "parse laser response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1121", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1125", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1136", "set gain res = %d\n", code);
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1144", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1149", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserGain(int *gain)
{
    Json::Value request;
    request["control"] = "get_laser_gain";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1169", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1177", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1185", "parse laser response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1191", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1195", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt() && result["code"].asInt() == 0) {
            if (result.isMember("gain") && result["gain"].isInt()) {
                *gain = result["gain"].asInt();
                logcImpl(1, "Control/CppModule/ai_server.cpp:1208", "get laser gain = %d\n", *gain);
                return 0;
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:1213", "get gain json fail\n");
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1218", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1223", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserVersion(char *version)
{
    Json::Value request;
    request["control"] = "get_laser_version";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1243", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 3000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1251", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1259", "parse laser response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1265", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1269", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt() && result["code"].asInt() == 0) {
            if (result.isMember("version") && result["version"].isString()) {
                std::string text = result["version"].asString();
                if (text.length() < 256) {
                    memcpy(version, text.c_str(), text.length() + 1);
                    logcImpl(1, "Control/CppModule/ai_server.cpp:1285", "get laser version = %s\n", version);
                } else {
                    logcImpl(2, "Control/CppModule/ai_server.cpp:1289", "version string too long!\n");
                }
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:1294", "get version json fail\n");
            }
            return 0;
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1301", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1306", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::setLaserCoor(int coor)
{
    Json::Value request;
    request["control"] = "set_laser_coor";
    request["coor"] = coor;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1327", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1335", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1343", "parse laser response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1349", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1353", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1364", "set coor res = %d\n", code);
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1372", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1377", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::setTakeOverModel(int model)
{
    Json::Value request;
    request["control"] = "set_take_over_model";
    request["takeOverModel"] = model;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1398", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1406", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1414", "parse take over response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1420", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1424", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1435", "set take over res = %d\n", code);
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1443", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1448", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::switchLaser(bool on)
{
    Json::Value request;
    request["control"] = on ? "set_laser_open" : "set_laser_close";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1468", "send json to ai server fail\n");
        return -1;
    }
    char reply[128] = {0};
    if (recvReply(reply, 128, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1476", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1484", "parse laser response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1490", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1494", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            if (on) {
                logcImpl(1, "Control/CppModule/ai_server.cpp:1507", "set laser open res = %d\n", code);
            } else {
                logcImpl(1, "Control/CppModule/ai_server.cpp:1511", "set laser close res = %d\n", code);
            }
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1521", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1526", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::switchFillLight(bool on)
{
    Json::Value request;
    request["control"] = on ? "set_fill_light_open" : "set_fill_light_close";
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1546", "send json to ai server fail\n");
        return -1;
    }
    char reply[128] = {0};
    if (recvReply(reply, 128, 2000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1554", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1562", "parse light response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1568", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1572", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            if (on) {
                logcImpl(1, "Control/CppModule/ai_server.cpp:1585", "set laser open light res = %d\n", code);
            } else {
                logcImpl(1, "Control/CppModule/ai_server.cpp:1589", "set laser close light res = %d\n", code);
            }
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1599", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1604", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::createIrImage(int type, int resolution, int *fileSize)
{
    Json::Value request;
    request["control"] = "create_ir_image";
    request["type"] = type;
    request["resolution"] = resolution;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1628", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 15000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1636", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1644", "parse IR image response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1650", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1654", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1665", "capture ir image res = %d\n", code);
            if (code == 0) {
                if (result.isMember("file_size") && result["file_size"].isInt()) {
                    int size = result["file_size"].asInt();
                    logcImpl(1, "Control/CppModule/ai_server.cpp:1671", "IR image file_size = %d\n", size);
                    *fileSize = size;
                    return 0;
                } else {
                    logcImpl(2, "Control/CppModule/ai_server.cpp:1677", "get result json fail - file_size\n");
                }
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1683", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1688", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getIrImage(const char *path, int size)
{
    Json::Value request;
    request["control"] = "get_an_ir_image";
    request["file_path"] = path;
    request["file_size"] = size;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1711", "send json to ai server fail\n");
        return -1;
    }
    char reply[256] = {0};
    if (recvReply(reply, 256, 15000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1719", "recv json from ai server fail\n");
        return -1;
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1727", "parse IR image response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1733", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1737", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1748", "get ir image res = %d\n", code);
            if (code == 0) {
                logcImpl(1, "Control/CppModule/ai_server.cpp:1751", "get image success: %s\n", path);
                return 0;
            } else {
                logcImpl(1, "Control/CppModule/ai_server.cpp:1756", "get image fail\n");
                return -1;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1762", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1767", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::setLaserCaliStep(int step)
{
    Json::Value request;
    request["control"] = "set_laser_cali_step";
    request["step"] = step;
    if (sendRequest(request) < 0) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1788", "send json to ai server fail\n");
        return -1;
    }
    int tries = 0;
    char reply[256] = {0};
    while (true) {
        if (recvReply(reply, 256, 3000) >= 0) {
            break;
        }
        if (tries++ > 5) {
            logcImpl(1, "Control/CppModule/ai_server.cpp:1804", "recv json from ai server fail\n");
            return -1;
        }
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1813", "parse laser calibration response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1819", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1823", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1834", "set laser calibration step %d res = %d\n", step, code);
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1842", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1847", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::setPointCloudLevel(int level)
{
    Json::Value request;
    request["control"] = "set_point_cloud_level";
    request["level"] = level;
    if (sendRequest(request) < 0) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1868", "send json to ai server fail\n");
        return -1;
    }
    int tries = 0;
    char reply[256] = {0};
    while (true) {
        if (recvReply(reply, 256, 3000) >= 0) {
            break;
        }
        if (tries++ > 5) {
            logcImpl(1, "Control/CppModule/ai_server.cpp:1884", "recv json from ai server fail\n");
            return -1;
        }
    }
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1893", "parse laser point cloud response json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1899", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1903", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1914", "set laser point cloud level %d res = %d\n", level,
                     code);
            if (code == 0) {
                return 0;
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:1922", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1927", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserOffset(const Json::Value &scanPoint, const char *gcodePoint, ConfigAnlLaserOffset *offset)
{
    Json::Value request;
    request["control"] = "get_laser_offset";
    request["scan_point"] = scanPoint;
    request["gcode_point"] = gcodePoint;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1951", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1959", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/CppModule/ai_server.cpp:1962", "aiRecv=%s\n", reply);
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1968", "parse AI result json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:1974", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:1978", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:1989", "get first layer res = %d\n", code);
            if (code == 0) {
                if (result.isMember("x_offset") && result["x_offset"].isDouble() && result.isMember("y_offset") &&
                    result["y_offset"].isDouble()) {
                    offset->x = (float)result["x_offset"].asDouble();
                    offset->y = (float)result["y_offset"].asDouble();
                }
                return 0;
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:2002", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:2007", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2012", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserOffsetTwoPoint(const Json::Value &cloudExp1000, const Json::Value &cloudExp2000,
                                     ConfigAnlLaserOffset *offset)
{
    Json::Value request;
    request["control"] = "get_laser_offset_two_point";
    request["pcExp1000"] = cloudExp1000;
    request["pcExp2000"] = cloudExp2000;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2036", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 15000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2044", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/CppModule/ai_server.cpp:2047", "aiRecv=%s\n", reply);
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2053", "parse AI result json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:2059", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2063", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:2074", "get first layer res = %d\n", code);
            if (code == 0) {
                if (result.isMember("x_offset") && result["x_offset"].isDouble() && result.isMember("y_offset") &&
                    result["y_offset"].isDouble()) {
                    offset->x = (float)result["x_offset"].asDouble();
                    offset->y = (float)result["y_offset"].asDouble();
                }
                return 0;
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:2087", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:2092", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2097", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserOffsetFine(const Json::Value &tablePoint, const Json::Value &scanPoint, double localCx,
                                 double localCy, LaserConfidence *offset)
{
    Json::Value request;
    request["control"] = "get_laser_offset_0.2mm";
    request["table_point"] = tablePoint;
    request["scan_point"] = scanPoint;
    request["local_cx"] = localCx;
    request["local_cy"] = localCy;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2125", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2133", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/CppModule/ai_server.cpp:2136", "aiRecv=%s\n", reply);
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2142", "parse AI result json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:2148", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2152", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:2163", "get first layer res = %d\n", code);
            if (code == 0) {
                if (result.isMember("confidence") && result["confidence"].isDouble() && result.isMember("x_offset") &&
                    result["x_offset"].isDouble() && result.isMember("y_offset") && result["y_offset"].isDouble()) {
                    offset->confidence = (float)result["confidence"].asDouble();
                    offset->x = (float)result["x_offset"].asDouble();
                    offset->y = (float)result["y_offset"].asDouble();
                }
                return 0;
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:2179", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:2184", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2189", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLaserOffsetByFile(const char *scanPath, const char *tablePath, double *x, double *y)
{
    Json::Value request;
    request["control"] = "get_laser_offset_0.2mm_new";
    request["table_pc_path"] = tablePath;
    request["scan_pc_path"] = scanPath;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2214", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 300000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2222", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/CppModule/ai_server.cpp:2225", "aiRecv=%s\n", reply);
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2231", "parse AI result json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:2238", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2242", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            if (code == 0) {
                if (result.isMember("x_offset") && result["x_offset"].isDouble() && result.isMember("y_offset") &&
                    result["y_offset"].isDouble()) {
                    *x = result["x_offset"].asDouble();
                    *y = result["y_offset"].asDouble();
                    logcImpl(1, "Control/CppModule/ai_server.cpp:2261", "x_offset=%lf  y_offset=%lf\n", *x, *y);
                }
                return 0;
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:2267", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:2272", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2277", "get result json fail - result\n");
    }
    return -1;
}

int AiServer::getLevelValue(const Json::Value &pointCloud, double *value)
{
    Json::Value request;
    request["control"] = "get_level_value";
    request["point_cloud"] = pointCloud;
    if (sendRequest(request) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2299", "send json to ai server fail\n");
        return -1;
    }
    char reply[1024] = {0};
    if (recvReply(reply, 1024, 3000) < 0) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2307", "recv json from ai server fail\n");
        return -1;
    }
    logcImpl(1, "Control/CppModule/ai_server.cpp:2310", "aiRecv=%s\n", reply);
    Json::Value root;
    if (!JsonCppUtility::readJsonFromString(reply, root)) {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2316", "parse AI result json fail\n");
        return -1;
    }
    if (root.isMember("control") && root["control"].isString()) {
        logcImpl(1, "Control/CppModule/ai_server.cpp:2323", "control cmd = %s\n", root["control"].asString().c_str());
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2327", "get result json fail - control\n");
    }
    if (root.isMember("result") && root["result"].isObject()) {
        const Json::Value result = root["result"];
        if (result.isMember("code") && result["code"].isInt()) {
            int code = result["code"].asInt();
            logcImpl(1, "Control/CppModule/ai_server.cpp:2338", "get first layer res = %d\n", code);
            if (code == 0) {
                if (result.isMember("value") && result["value"].isDouble()) {
                    *value = result["value"].asDouble();
                    return 0;
                }
            } else {
                logcImpl(2, "Control/CppModule/ai_server.cpp:2349", "code = %d\n", code);
            }
        } else {
            logcImpl(2, "Control/CppModule/ai_server.cpp:2354", "get result json fail - code\n");
        }
    } else {
        logcImpl(2, "Control/CppModule/ai_server.cpp:2359", "get result json fail - result\n");
    }
    return -1;
}
