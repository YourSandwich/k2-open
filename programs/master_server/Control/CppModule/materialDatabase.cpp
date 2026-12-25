/* The material database of the AI flow tuning: master-server's untagged C++ object, 1:1 reference (stock file name
 * unknown; 1.1.8.0 0x14f868-0x150108, 1.1.7.0 0x148e88-0x149728). GPLv3. */
#include "materialDatabase.hpp"

#include <stdio.h>
#include <iostream>

#include <json/json.h>

#include "open_contracts.hpp"

MaterialDatabaseParser::MaterialDatabaseParser(const std::string &path)
{
    load(path);
}

MaterialDatabaseParser::~MaterialDatabaseParser() {}

void MaterialDatabaseParser::load(const std::string &path)
{
    Json::Value root;
    JsonCppUtility util;

    if (util.readJsonFromFile(path, root)) {
        const Json::Value list = root["result"]["list"];

        for (auto &item : list) {
            std::string id = item["base"]["id"].asString();
            MaterialInfo info;

            info.name = item["base"]["name"].asString();
            info.type = item["base"]["meterialType"].asString();
            if (item["kvParam"].isMember("pressure_advance"))
                info.pressureAdvance = std::stod(item["kvParam"]["pressure_advance"].asString());
            if (materials.find(id) == materials.end())
                materials[id] = info;
        }
    } else {
        std::cerr << "Failed to read JSON from file." << std::endl;
    }
}

std::string MaterialDatabaseParser::getMaterialType(const std::string &id)
{
    std::map<std::string, MaterialInfo>::iterator it = materials.find(id);

    if (it != materials.end())
        return it->second.type;
    return "-1";
}

std::string MaterialDatabaseParser::getMaterialName(const std::string &id)
{
    std::map<std::string, MaterialInfo>::iterator it = materials.find(id);

    if (it != materials.end())
        return it->second.name;
    return "-1";
}

double MaterialDatabaseParser::getPressureAdvance(const std::string &id)
{
    std::map<std::string, MaterialInfo>::iterator it = materials.find(id);

    if (it != materials.end())
        return it->second.pressureAdvance;
    return -1;
}

double MaterialDatabaseParser::getPressureAdvanceByType(const std::string &type)
{
    for (auto &material : materials)
        if (material.second.type == type)
            return material.second.pressureAdvance;
    return -1;
}

void MaterialDatabaseParser::dump() const
{
    for (auto &material : materials)
        printf("MaterialDatabaseParser ID: %s, Name: %s, Material Type: %s, Pressure Advance: %.3f\n",
               material.first.c_str(), material.second.name.c_str(), material.second.type.c_str(),
               material.second.pressureAdvance);
}
