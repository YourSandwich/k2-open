// include/internal/uploadFileNew.hpp of stock libcrealitycloud.so 1.1.8.0, its functions within 0x193d0-0x19f8c.
// Sends one file to the object storage with a form that the cloud has signed.
#pragma once
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "internal/JsonInter.hpp"
#include "internal/cloudCurl.hpp"
#include "logc.h"

class uploadFileNew {
public:
    int upload(const std::string &path, json_object *policy, std::function<int(void *, int)> onProgress, void *user)
    {
        if (!policy)
            return -1;
        std::vector<cloudMime> mimes;
        mimes.push_back(cloudMime(0, "OSSAccessKeyId", JsonInter::getstring(policy, "OSSAccessKeyId")));
        mimes.push_back(cloudMime(0, "Signature", JsonInter::getstring(policy, "Signature")));
        mimes.push_back(cloudMime(0, "Policy", JsonInter::getstring(policy, "Policy")));
        mimes.push_back(cloudMime(0, "Key", JsonInter::getstring(policy, "Key")));
        mimes.push_back(cloudMime(0, "Callback", JsonInter::getstring(policy, "Callback")));
        mimes.push_back(cloudMime(1, "File", path));
        std::string host = JsonInter::getstring(policy, "Host");
        if (host.empty())
            return -1;
        std::thread thread([host, mimes, onProgress, user]() {
            cloudCurl curl("POST", host, "", NULL, mimes);
            curl.setProgressCb(NULL, onProgress, false);
            curl.setTimeout(3600, 60);
            if (curl.curlRun() == 0) {
                logcImpl(1, "include/internal/uploadFileNew.hpp:29", "upload %s success", host.c_str());
                if (onProgress)
                    onProgress(user, 101);
            } else if (onProgress) {
                onProgress(user, -1);
            }
        });
        thread.detach();
        return 0;
    }
};
