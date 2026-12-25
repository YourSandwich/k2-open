/* RFID material data and the per-box material bin map: master-server 1.1.8.0's Control/MultiColor/rfidMaterial.cpp,
 * 1:1 reference. GPLv3. */
#include "rfidMaterial.hpp"

#include <json-c/json.h>
#include <time.h>
#include <vector>

#include "FileManager.h"
#include "JsonSet.hpp"
#include "logc.h"
#include "open_contracts.hpp"
#include "stringUtil.hpp"

bool rfidMaterial::parse(const std::string &text)
{
    if (text.empty())
        return false;
    if (text.size() != TAG_LENGTH)
        return false;
    rfid = text;
    filamentId = std::string(rfid, FILAMENT_PLACE, FILAMENT_LENGTH);
    venderId = std::string(rfid, VENDER_PLACE, VENDER_LENGTH);
    color = std::string(rfid, COLOR_PLACE, COLOR_LENGTH);
    filamentlen = std::string(rfid, METRES_PLACE, METRES_LENGTH);
    serialNum = std::string(rfid, SERIAL_PLACE, SERIAL_LENGTH);
    reserve = std::string(rfid, RESERVE_PLACE, RESERVE_LENGTH);
    return true;
}

bool rfidMaterial::lookup(const std::string &id, filament &f)
{
    bool found = false;
    json_object *root = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (root == NULL)
        return found;
    json_object *list = get_array(get_object(root, "result"), "list");
    if (list == NULL) {
        logcImpl(3, "Control/MultiColor/rfidMaterial.cpp:25", "get json array fail, no list\n");
        json_object_put(root);
        return found;
    }
    int count = json_object_array_length(list);
    for (int i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        json_object *base = get_object(item, "base");
        json_object *kvParam = get_object(item, "kvParam");
        std::string baseId = get_string(base, "id");
        if (baseId.empty())
            continue;
        if (id.compare(1, baseId.size(), baseId) != 0)
            continue;
        f.brand = get_string(base, "brand");
        f.name = get_string(base, "name");
        f.materialType = get_string(base, "meterialType");
        f.density = get_double(base, "density", 0);
        f.diameter = get_string(base, "diameter");
        f.minTemp = get_int(base, "minTemp", 0);
        f.maxTemp = get_int(base, "maxTemp", 0);
        f.pressure = get_string(kvParam, "pressure_advance");
        f.maxVSpeed = get_string(kvParam, "filament_max_volumetric_speed");
        found = true;
        break;
    }
    json_object_put(root);
    return found;
}

bool rfidMaterial::fill(filament &f)
{
    f.filamentId = filamentId;
    f.venderId = venderId;
    f.color = "#" + color;
    f.filamentLen = filamentlen;
    f.serialNum = serialNum;
    f.reserve = reserve;
    return lookup(filamentId, f);
}

void rfidMaterial::dump()
{
    logcImpl(1, "Control/MultiColor/rfidMaterial.cpp:68",
             "rfid:%s, filamentId:%s, venderId:%s, color:%s, filamentlen:%s, serialNum:%s, reserve:%s\n",
             rfid.c_str(), filamentId.c_str(), venderId.c_str(), color.c_str(), filamentlen.c_str(),
             serialNum.c_str(), reserve.c_str());
}
