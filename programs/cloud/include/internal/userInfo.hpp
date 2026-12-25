// The user's account as the cloud tells it: name, id, picture and token, kept in user_info.json.
#pragma once
#include "internal/JsonInter.hpp"

#include <memory>
#include <mutex>
#include <string>

class userInfo {
public:
    userInfo();
    static std::shared_ptr<userInfo> getInstance() { return m_instance; }
    bool checkTokenIsValid();
    void setPrintId(std::string &id);
    void reset();
    void getUserFromFile();
    void saveUserToFile();
    void setUserInfo(json_object *user, std::string &avatarFile);
    int getUserInfoFromServer();
    void setToken(std::string &token);
    void setAvatarFile(std::string &path);
    void setAppToken(std::string token) { appToken = token; }

    std::string fileName = "/user_info.json";
    std::string avatarName = "/user_avatar";
    std::string printIdName = "/printid";
    std::string token;
    std::string appToken;
    std::string printId;
    std::string nickName;
    uint64_t userId;
    std::string avatar;
    std::string avatarFile;
    std::string filePath;
    std::mutex mutex;

    static std::shared_ptr<userInfo> m_instance;
};
