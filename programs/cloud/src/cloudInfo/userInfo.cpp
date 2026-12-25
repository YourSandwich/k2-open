// src/cloudInfo/userInfo.cpp of stock libcrealitycloud.so 1.1.8.0, 0x1c5c4-0x1d428.
#include "internal/userInfo.hpp"

#include <sys/stat.h>
#include <unistd.h>

#include <iostream>

#include "internal/cloudParam.hpp"
#include "internal/fileCoding.hpp"
#include "internal/httpServer.hpp"
#include "logc.h"

std::shared_ptr<userInfo> userInfo::m_instance __attribute__((init_priority(101))) (new userInfo);

bool userInfo::checkTokenIsValid()
{
    return !token.empty();
}

void userInfo::setPrintId(std::string &id)
{
    if (id != printId)
        printId = id;
}

void userInfo::reset()
{
    std::lock_guard<std::mutex> lock(mutex);
    std::string path = filePath + fileName;
    logcImpl(1, "src/cloudInfo/userInfo.cpp:156", "reset userInfo: %s\n", path.c_str());
    if (access(path.c_str(), R_OK) == 0)
        remove(path.c_str());
    path = filePath + avatarName;
    if (access(path.c_str(), R_OK) == 0)
        remove(path.c_str());
    token = "";
    printId = "";
    nickName = "";
    userId = 0;
    avatar = "";
    avatarFile = "";
}

userInfo::userInfo()
{
    userId = 0;
}

void userInfo::getUserFromFile()
{
    filePath = cloudParam::getInstance()->filePath;
    std::string path = filePath + fileName;
    json_object *root = fileCoding::decryptJsonFromFile(path);
    if (root) {
        token = JsonInter::getstring(root, "jwtToken");
        json_object *user = json_object_object_get(root, "cxy_user_info");
        nickName = JsonInter::getstring(user, "nickName");
        userId = JsonInter::getuint64(user, "userId", 0);
        avatar = JsonInter::getstring(user, "avatar");
        avatarFile = JsonInter::getstring(user, "avatar_png");
        logcImpl(1, "src/cloudInfo/userInfo.cpp:49", "getUserFromFile OK");
    } else {
        logcImpl(2, "src/cloudInfo/userInfo.cpp:51", "no user info file\n");
    }
    json_object_put(root);
}

void userInfo::saveUserToFile()
{
    std::lock_guard<std::mutex> lock(mutex);
    std::string path = filePath + fileName;
    if (access(filePath.c_str(), R_OK) != 0)
        mkdir(filePath.c_str(), 0700);
    if (access(path.c_str(), R_OK) == 0)
        remove(path.c_str());
    json_object *root = json_object_new_object();
    JsonInter::add(root, "jwtToken", token);
    json_object *user = json_object_new_object();
    json_object_object_add(root, "cxy_user_info", user);
    JsonInter::add(user, "nickName", nickName);
    JsonInter::add(user, "userId", userId);
    JsonInter::add(user, "avatar", avatar);
    JsonInter::add(user, "avatar_png", avatarFile);
    fileCoding::encryptJsonToFile(path, root);
    json_object_put(root);
}

void userInfo::setUserInfo(json_object *user, std::string &avatarFile)
{
    if (!user)
        return;
    nickName = JsonInter::getstring(user, "nickName");
    userId = JsonInter::getuint64(user, "userId", 0);
    avatar = JsonInter::getstring(user, "avatar");
    this->avatarFile = avatarFile;
    saveUserToFile();
}

int userInfo::getUserInfoFromServer()
{
    httpServer http;
    std::string answer = http.HttpGetOwnerInfo(token);
    JsonInter root(json_tokener_parse(answer.c_str()));
    json_object *result = JsonInter::getobject(root.object, "result");
    if (result) {
        std::string url = JsonInter::getstring(result, "avatar");
        if (!url.empty()) {
            std::string path = filePath + avatarName;
            url.rfind("/");
            url.rfind(".");
            url = url + "?x-oss-process=image/format,png/resize,m_fill,h_76,w_76";
            path += std::string(".png");
            if (http.HttpDownloadFile(url, path, NULL) != 0)
                path = "";
            setUserInfo(result, path);
            logcImpl(1, "src/cloudInfo/userInfo.cpp:83", "getUserInfoFromServer OK");
            return 0;
        }
    }
    logcImpl(2, "src/cloudInfo/userInfo.cpp:87", "no userinfo info in file");
    return -1;
}

void userInfo::setToken(std::string &token)
{
    if (token == this->token)
        return;
    this->token = token;
    saveUserToFile();
}

void userInfo::setAvatarFile(std::string &path)
{
    if (path == avatarFile)
        return;
    avatarFile = path;
    saveUserToFile();
}
