// src/cloudInfo/serverInfo.cpp of stock libcrealitycloud.so 1.1.8.0, 0x1a020-0x1b130. The file's name is a guess.
#include "internal/serverInfo.hpp"

#include <iostream>

#include "stock_data.h"

std::shared_ptr<serverInfo> serverInfo::m_instance __attribute__((init_priority(101))) (new serverInfo);

serverInfo::serverInfo()
{
    productUrl = PRODUCT_URL;
    servers[0] = new serverAddr(SERVER0_URL, "cn-shanghai", STORAGE_CHINA, FILES_CHINA, PICTURES_CHINA, MQTT0);
    servers[1] = new serverAddr(SERVER1_URL, "ap-southeast-1", STORAGE_WORLD, FILES_WORLD, PICTURES_WORLD, MQTT1);
    servers[2] = new serverAddr(SERVER2_URL, "cn-shanghai", STORAGE_CHINA, FILES_CHINA, PICTURES_CHINA, MQTT2);
    servers[3] = new serverAddr(SERVER3_URL, "ap-southeast-1", STORAGE_WORLD, FILES_WORLD, PICTURES_WORLD, MQTT3);
    servers[4] = new serverAddr(SERVER4_URL, "cn-shanghai", STORAGE_CHINA, FILES_TEST, PICTURES_TEST, MQTT2);
    servers[5] = new serverAddr(SERVER5_URL, "cn-shanghai", STORAGE_CHINA, FILES_TEST, PICTURES_TEST, MQTT5);
    curServer = 0;
}

serverInfo::~serverInfo()
{
    for (int i = 0; i < 6; i++)
        delete servers[i];
}
