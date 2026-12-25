/* The materials in each box's waste bin: master-server 1.1.8.0's object between rfidMaterial.cpp and colorMatch.cpp,
 * 1:1 reference. GPLv3. */
#include "binMaterial.hpp"

#include <json-c/json.h>
#include <vector>

#include "JsonGet.hpp"
#include "JsonSet.hpp"
#include "stringUtil.hpp"

binMaterialMap *binMaterialMap::instance;

void binMaterialMap::set(const std::string &box, const binMaterial &material)
{
    boxes[box][material.num] = material;
}

void binMaterialMap::erase(const std::string &box, int num)
{
    std::map<std::string, std::map<int, binMaterial> >::iterator it = boxes.find(box);
    if (it != boxes.end()) {
        it->second.erase(num);
        if (it->second.empty())
            boxes.erase(it);
    }
}

json_object *binMaterialMap::apply(const std::string &box, json_object *bins)
{
    std::map<std::string, std::map<int, binMaterial> >::iterator it = boxes.find(box);
    if (it != boxes.end()) {
        int count = json_object_array_length(bins);
        for (size_t i = 0; i < (size_t)count; i++) {
            json_object *bin = json_object_array_get_idx(bins, i);
            int num = get_int(bin, "num", 0);
            int mode = get_int(bin, "mode", 0);
            std::map<int, binMaterial>::iterator m = it->second.find(num);
            if (m != it->second.end()) {
                if (mode == 1) {
                    std::vector<std::string> types = split(m->second.materials, ",", false);
                    json_object *array = json_object_new_array();
                    for (int j = 0; (size_t)j < types.size(); j++)
                        json_object_array_add(array, json_object_new_string(types[j].c_str()));
                    set_object(bin, "materialType", array);
                } else if (mode == 0) {
                    if (time(NULL) - m->second.time > 10)
                        it->second.erase(m);
                }
            }
        }
        if (it->second.empty())
            boxes.erase(it);
    }
    return bins;
}
