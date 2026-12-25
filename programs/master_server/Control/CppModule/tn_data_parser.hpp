/* The slot data of the AI flow tuning: master-server 1.1.8.0's Control/CppModule/tn_data_parser.cpp (0x149dac-
 * 0x14b1ec; 1.1.7.0 0x1433cc-0x14480c). Field names from its dump's format text; other names ours. GPLv3. */
#ifndef TN_DATA_PARSER_HPP
#define TN_DATA_PARSER_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "materialDatabase.hpp"

struct SlotData {
    std::string vender;
    std::string remainLength;
    std::string colorValue;
    std::string materialType;
    std::string materialName;
    double pressureAdvance = -1;
};

class TnDataParser {
public:
    TnDataParser(const std::string &path, const std::string &databasePath);
    ~TnDataParser();
    void parse(const std::string &path);
    SlotData getSlotData(const std::string &tCommand);
    std::string getMappedKey(const std::string &tCommand) const;
    std::string keyToTCommand(const std::string &key);
    void dump() const;

private:
    std::map<std::string, std::vector<SlotData>> containers;
    std::vector<std::pair<std::string, std::string>> tnnMap;
    MaterialDatabaseParser database;
};

#endif
