/* The material database of the AI flow tuning: master-server's untagged C++ object (stock file name unknown;
 * 1.1.8.0 0x14f868-0x150108, 1.1.7.0 0x148e88-0x149728). Class name from its dump's text; other names ours. GPLv3. */
#ifndef MATERIALDATABASE_HPP
#define MATERIALDATABASE_HPP

#include <map>
#include <string>

struct MaterialInfo {
    std::string name;
    std::string type;
    double pressureAdvance = -1;
};

class MaterialDatabaseParser {
public:
    MaterialDatabaseParser(const std::string &path);
    ~MaterialDatabaseParser();
    void load(const std::string &path);
    std::string getMaterialType(const std::string &id);
    std::string getMaterialName(const std::string &id);
    double getPressureAdvance(const std::string &id);
    double getPressureAdvanceByType(const std::string &type);
    void dump() const;

private:
    std::map<std::string, MaterialInfo> materials;
};

#endif
