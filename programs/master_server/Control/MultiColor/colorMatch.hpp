/* Colour match of the CFS slots against the gcode files' colours: master-server 1.1.8.0's
 * Control/MultiColor/colorMatch.hpp (stock's class is colorMatchManager, by its own log text; ours keeps the name
 * colorMatch that the others call). Header-inline: getInstance and the constructor (box.cpp's object), the rest in
 * colorMatch.cpp's. Field names from the dump's format text; other names are ours. GPLv3. */
#ifndef COLORMATCH_HPP
#define COLORMATCH_HPP

#include <map>
#include <mutex>
#include <string>
#include <vector>

#include "JsonGet.hpp"
#include "logc.h"

struct json_object;

struct matchMaterial {
    matchMaterial() : isMatch(false) {}
    matchMaterial(std::string matId, std::string color, std::string type, bool isMatch)
        : matId(matId), color(color), type(type), isMatch(isMatch)
    {
    }
    ~matchMaterial() {}
    void dump()
    {
        logcImpl(1, "Control/MultiColor/colorMatch.hpp:61",
                 "matchMaterial; matId = %s color = %s type = %s isMatch = %d", matId.c_str(), color.c_str(),
                 type.c_str(), isMatch);
    }

    std::string matId;
    std::string color;
    std::string type;
    bool isMatch;
};

struct matchRequest {
    matchRequest(const std::string &key, const std::string &color, const std::string &type)
        : key(key), color(color), type(type)
    {
    }

    std::string key;
    std::string color;
    std::string type;
    std::string match;
};

class colorMatch {
public:
    static colorMatch *getInstance()
    {
        if (instance == NULL)
            instance = new colorMatch;
        return instance;
    }
    colorMatch()
    {
        dirty = false;
    }
    void add(std::string key, const std::string &color, const std::string &type, bool fromFile);
    void snapshot();
    void update(std::string key, const std::string &color, const std::string &type);
    bool remove(std::string key);
    bool removeBox(const std::string &boxName);
    std::string match(std::vector<matchRequest> &requests, std::map<std::string, matchMaterial> &available);
    std::string getMatchResult(const std::string &colors, const std::string &types);
    void setDirty();
    void matchFiles(json_object *files, int *count);
    void matchGcodeFile(const char *path, int *count);
    void request(const char *path, int *count); /* 0x18e60c, materialManager.cpp's 0x1a022c calls it */
    void dump();

private:
    static colorMatch *instance;
    std::map<std::string, matchMaterial> materials;
    std::map<std::string, matchMaterial> matchable;
    std::mutex mutex;
    bool dirty;
};

inline std::string slotName(int index)
{
    return "T" + std::to_string(index / 4 + 1) + std::string(1, 'A' + index % 4);
}

#endif
