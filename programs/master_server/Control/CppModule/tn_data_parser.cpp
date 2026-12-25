/* The slot data of the AI flow tuning: master-server 1.1.8.0's Control/CppModule/tn_data_parser.cpp, 1:1 reference.
 * GPLv3. */
#include "tn_data_parser.hpp"

#include <iostream>

#include <json/json.h>

#include "logc.h"
#include "open_contracts.hpp"

TnDataParser::TnDataParser(const std::string &path, const std::string &databasePath) : database(databasePath)
{
    parse(path);
}

TnDataParser::~TnDataParser() {}

void TnDataParser::parse(const std::string &path)
{
    Json::Value root;

    if (!JsonCppUtility::readJsonFromFile(path, root)) {
        std::cerr << "Error parsing JSON file: " << path << std::endl;
        return;
    }
    const Json::Value base = root["base_data"];

    for (const auto &name : base.getMemberNames()) {
        const Json::Value container = base[name];
        std::vector<SlotData> slots;

        for (int i = 0; (Json::ArrayIndex)i < container["vender"].size(); i++) {
            SlotData slot;

            slot.vender = container["vender"][i].asString();
            slot.remainLength = container["remain_len"][i].asString();
            std::string color = container["color_value"][i].asString();
            slot.colorValue = color.empty() || color == "-1" ? "-1" : color.substr(1);
            std::string type = container["material_type"][i].asString();
            slot.materialType = type.empty() || type == "-1" ? "-1" : type.substr(1);
            if (slot.materialType != "-1") {
                slot.materialName = database.getMaterialType(slot.materialType);
                slot.pressureAdvance = database.getPressureAdvance(slot.materialType);
                if (slot.pressureAdvance == -1.0)
                    logcImpl(1, "Control/CppModule/tn_data_parser.cpp:50",
                             "[Warning] Pressure advance is not defined for material type: %s, Material Name: %s "
                             "(ID: %s)\n",
                             slot.materialType.c_str(), slot.materialName.c_str(), type.c_str());
            }
            slots.push_back(slot);
        }
        containers[name] = slots;
    }
    const Json::Value tnn = root["tnn_map"];
    for (const auto &key : tnn.getMemberNames())
        tnnMap.emplace_back(key, tnn[key].asString());
}

SlotData TnDataParser::getSlotData(const std::string &tCommand)
{
    std::string mapped = getMappedKey(tCommand);

    if (mapped.empty()) {
        logcImpl(1, "Control/CppModule/tn_data_parser.cpp:70", "[Error] Mapped key is empty for t_command: %s\n",
                 tCommand.c_str());
        return {"-1", "-1", "-1", "-1", "-1", -1.0};
    }
    std::string baseKey = mapped.substr(0, 2);
    char slot = mapped[2];
    int index = slot - 'A';

    if (containers.find(baseKey) != containers.end() && index >= 0 && index < (int)containers[baseKey].size())
        return containers[baseKey][index];
    logcImpl(1, "Control/CppModule/tn_data_parser.cpp:86",
             "[Error] Base data not found for base_key: %s or invalid index: %d (slot: %c)\n", baseKey.c_str(), index,
             slot);
    return {"-1", "-1", "-1", "-1", "-1", -1.0};
}

std::string TnDataParser::getMappedKey(const std::string &tCommand) const
{
    int number = std::stoi(tCommand.substr(1));

    if (number >= 0 && number < 16) {
        int box = number / 4 + 1;
        char slot = number % 4 + 'A';
        std::string key = "T" + std::to_string(box) + slot;

        for (auto &entry : tnnMap) {
            if (entry.first == key) {
                logcImpl(1, "Control/CppModule/tn_data_parser.cpp:103", "T-Command map: %s(%s)=>%s\n",
                         tCommand.c_str(), key.c_str(), entry.second.c_str());
                return entry.second;
            }
        }
    }
    return "";
}

std::string TnDataParser::keyToTCommand(const std::string &key)
{
    if (key.size() != 3 || key[0] != 'T' || key[1] < '1' || key[1] > '4' || key[2] < 'A' || key[2] > 'D')
        return "";
    int box = key[1] - '1';
    int slot = key[2] - 'A';
    int index = slot + box * 4;

    return "T" + std::to_string(index);
}

void TnDataParser::dump() const
{
    for (auto &container : containers) {
        logcImpl(1, "Control/CppModule/tn_data_parser.cpp:129", "Container: %s\n", container.first.c_str());
        for (auto &slot : container.second)
            logcImpl(1, "Control/CppModule/tn_data_parser.cpp:138",
                     "  Vender: %s, Remain Length: %s, Color Value: %s, Material Type: %s, Material Name: %s, "
                     "Pressure Advance: %.3f\n",
                     slot.vender.c_str(), slot.remainLength.c_str(), slot.colorValue.c_str(),
                     slot.materialType.c_str(), slot.materialName.c_str(), slot.pressureAdvance);
    }
}
