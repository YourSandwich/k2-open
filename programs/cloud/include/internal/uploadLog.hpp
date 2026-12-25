// Sends a packed log to the cloud when somebody asks for it.
#pragma once
#include <functional>
#include <memory>
#include <string>

#include "crealityCloud.h"
#include "internal/cloudParam.hpp"
#include "internal/uploadFileNew.hpp"
#include "internal/userInfo.hpp"

class uploadLog : public uploadFileNew {
public:
    uploadLog()
    {
        isStop = false;
        state = FILE_UPLOAD_IDLE;
    }
    ~uploadLog() { isStop = true; }
    static std::shared_ptr<uploadLog> getInstance() { return m_instance; }
    int upload_start(std::string &path, std::function<int(FileUploadState_t, int, void *)> callback, void *user);

    std::function<int(FileUploadState_t, int, void *)> callback;
    bool isStop;
    std::string logId;
    FileUploadState_t state;
    std::shared_ptr<userInfo> user;
    std::shared_ptr<cloudParam> param;

    static std::shared_ptr<uploadLog> m_instance;

private:
    // The app's own token, valid for one upload, goes before the account's.
    std::string getToken()
    {
        std::string token;
        if (!user->appToken.empty()) {
            token = user->appToken;
            user->setAppToken("");
        } else {
            token = user->token;
        }
        return token;
    }
    void uploadStatus(FileUploadState_t state, int percent, void *user);
};
