/* Colour match of the CFS slots against the gcode files' colours: master-server 1.1.8.0's
 * Control/MultiColor/colorMatch.cpp, 1:1 reference. GPLv3. */
#include "colorMatch.hpp"

#include <string.h>
#include <unistd.h>
#include <algorithm>
#include <json-c/json.h>

#include "FileManager.h"
#include "JsonSet.hpp"
#include "ShareState.h"
#include "colourDistance.h"
#include "open_contracts.hpp"
#include "stringUtil.hpp"

colorMatch *colorMatch::instance = NULL;

void colorMatch::add(std::string key, const std::string &color, const std::string &type, bool fromFile)
{
    std::lock_guard<std::mutex> lock(mutex);

    materials[key] = matchMaterial(key, color, type, fromFile);
}

void colorMatch::snapshot()
{
    std::lock_guard<std::mutex> lock(mutex);

    matchable.clear();
    for (auto &material : materials) {
        for (auto &kept : matchable) {
            if (material.second.color == kept.second.color && material.second.type == kept.second.type) {
                matchable.erase(kept.first);
                break;
            }
        }
        matchable[material.first] = material.second;
    }
}

void colorMatch::update(std::string key, const std::string &color, const std::string &type)
{
    std::lock_guard<std::mutex> lock(mutex);

    materials[key].color = color;
    materials[key].type = type;
}

bool colorMatch::remove(std::string key)
{
    std::lock_guard<std::mutex> lock(mutex);
    std::map<std::string, matchMaterial>::iterator it = materials.find(key);

    if (it != materials.end()) {
        materials.erase(it);
        return true;
    }
    return false;
}

bool colorMatch::removeBox(const std::string &boxName)
{
    std::lock_guard<std::mutex> lock(mutex);
    bool removed = false;

    for (std::map<std::string, matchMaterial>::iterator it = materials.begin(); it != materials.end();) {
        if (it->first.size() >= boxName.size() && it->first.substr(0, boxName.size()) == boxName) {
            it = materials.erase(it);
            removed = true;
        } else
            it++;
    }
    return removed;
}

std::string colorMatch::match(std::vector<matchRequest> &requests, std::map<std::string, matchMaterial> &available)
{
    struct matchPair {
        matchPair(matchRequest *request, matchMaterial *material, double distance)
            : distance(distance), request(request), material(material)
        {
        }

        double distance;
        matchRequest *request;
        matchMaterial *material;
    };
    std::vector<matchPair> pairs;

    for (auto &request : requests) {
        for (auto &material : available) {
            if (material.second.isMatch)
                continue;
            if (material.second.type != request.type)
                continue;
            double distance = colourDistance(request.color.c_str(), material.second.color.c_str());

            if (distance > -0.001 && distance < 0.001) {
                request.match = material.second.matId;
                material.second.isMatch = true;
                pairs.push_back(matchPair(&request, &material.second, distance));
                break;
            }
            pairs.push_back(matchPair(&request, &material.second, distance));
        }
    }
    std::sort(pairs.begin(), pairs.end(),
              [](const matchPair &a, const matchPair &b) { return a.distance < b.distance; });
    for (auto &pair : pairs) {
        matchRequest *request = pair.request;
        matchMaterial *material = pair.material;

        if (request->match.size() == 0 && material->isMatch != true) {
            request->match = material->matId;
            material->isMatch = true;
        }
    }
    std::string result;

    for (auto &request : requests) {
        if (request.match.size() == 0)
            request.match = " ";
        result += request.key + "=" + request.match + " ";
    }
    logcImpl(1, "Control/MultiColor/colorMatch.cpp:102", "<<<<<<<match result: %s", result.c_str());
    return result;
}

std::string colorMatch::getMatchResult(const std::string &colors, const std::string &types)
{
    mutex.lock();
    std::map<std::string, matchMaterial> available(matchable);
    mutex.unlock();
    std::vector<std::string> colorVec = split(colors, ";", false);
    std::vector<std::string> typeVec = split(types, ";", false);

    if (colorVec.size() != typeVec.size() || colorVec.size() == 0) {
        logcImpl(3, "Control/MultiColor/colorMatch.cpp:116",
                 "colorMatchManager::getMatchResult; colorVec size != typeVec size");
        return "T1A=  ";
    }
    std::string result;
    std::vector<matchRequest> requests;

    for (int i = 0; (size_t)i < colorVec.size(); i++) {
        if (colorVec[i].size() == 0 || typeVec[i].size() == 0)
            continue;
        std::string key = slotName(i);

        requests.push_back(matchRequest(key, colorVec[i], typeVec[i]));
        result += key + "=" + "  ";
    }
    if (result.size() == 0)
        result = "T1A=  ";
    if (requests.size() == 0)
        return result;
    if (available.size() == 0)
        return result;
    std::string matched = match(requests, available);

    if (matched.size() == 0)
        return result;
    return matched;
}

void colorMatch::setDirty()
{
    dirty = true;
}

void colorMatch::matchFiles(json_object *files, int *count)
{
    int length = json_object_array_length(files);

    for (int i = 0; i < length; i++) {
        if (dirty)
            break;
        json_object *file = json_object_array_get_idx(files, i);
        int type = get_int(file, "type", 0);

        if (type == 4) {
            json_object *folder = get_array(file, "file");

            if (folder != NULL)
                matchFiles(folder, NULL);
            continue;
        }
        std::string path = get_string(file, "path");

        if (strstr(path.c_str(), FileManagerGetMntSDCARDPath()) == NULL &&
            ShareStateGetDeviceState().udiskMounted[0] == 0) {
            logcImpl(2, "Control/MultiColor/colorMatch.cpp:160", "U disk connection interrupted\n");
            break;
        }
        std::string name = get_string(file, "name");

        logcImpl(1, "Control/MultiColor/colorMatch.cpp:165", "<<<<<<<match file path:%s", name.c_str());
        std::string colors = get_string(file, "materialColors");
        std::string types = get_string(file, "material");
        std::string result = getMatchResult(colors, types);

        set_string(file, "match", result.c_str());
        if (count != NULL)
            *count = *count + 1;
    }
}

void colorMatch::matchGcodeFile(const char *path, int *count)
{
    if (access(path, F_OK) == -1)
        return;
    logcImpl(1, "Control/MultiColor/colorMatch.cpp:176", "matchGcodeFile %s", path);
    json_object *root = json_object_from_file(path);

    if (root != NULL) {
        matchFiles(root, count);
        json_object_to_file_ext(path, root, 0x16);
        json_object_put(root);
    }
}

void colorMatch::request(const char *path, int *count)
{
    if (!dirty && path == NULL)
        return;
    dirty = false;
    snapshot();
    if (path == NULL) {
        matchGcodeFile(FileManagerGetLocalGcodeFileInfoPath(), count);
        if (!dirty)
            matchGcodeFile(FileManagerGetUdiskGcodeFileInfoPath(), count);
    } else
        matchGcodeFile(path, count);
}

void colorMatch::dump()
{
    std::lock_guard<std::mutex> lock(mutex);

    logcImpl(1, "Control/MultiColor/colorMatch.cpp:202", "matchMaterial print start >>>>>");
    for (auto &material : materials)
        material.second.dump();
    logcImpl(1, "Control/MultiColor/colorMatch.cpp:206", "matchMaterial print end >>>>>");
}
