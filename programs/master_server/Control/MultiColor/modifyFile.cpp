/* The materials that were entered by hand: master-server 1.1.8.0's object between flow_detector.cpp and materialManager.cpp
 * (0x180ca8-0x1814f0), 1:1 reference. GPLv3. */
#include "modifyFile.hpp"

#include <json-c/json.h>

#include "FileManager.h"
#include "JsonGet.hpp"
#include "JsonSet.hpp"

void saveModifyFile(const std::string &boxID, const std::string &materialID, filament &material)
{
    json_object *root = json_object_from_file(FileManagerGetMaterialModifyInfoPath());
    if (root == nullptr) {
        root = json_object_new_object();
    }
    json_object *slot = nullptr;
    if (boxID.empty()) {
        slot = get_object(root, "rackMaterial");
        if (slot == nullptr) {
            slot = json_object_new_object();
            set_object(root, "rackMaterial", slot);
        }
    } else {
        json_object *boxes = get_array(root, "Material");
        if (boxes == nullptr) {
            boxes = json_object_new_array();
            set_object(root, "Material", boxes);
        }
        json_object *box = nullptr;
        for (int i = 0; (size_t)i < json_object_array_length(boxes); i++) {
            json_object *item = json_object_array_get_idx(boxes, i);
            if (get_string(item, "boxID") == boxID) {
                box = item;
                break;
            }
        }
        if (box == nullptr) {
            box = json_object_new_object();
            json_object_array_add(boxes, box);
            set_string(box, "boxID", boxID);
        }
        json_object *list = get_array(box, "list");
        if (list == nullptr) {
            list = json_object_new_array();
            set_object(box, "list", list);
        }
        for (int i = 0; (size_t)i < json_object_array_length(list); i++) {
            json_object *item = json_object_array_get_idx(list, i);
            std::string id = get_string(item, "materialID");
            if (id.empty()) {
                id = std::string(1, (char)i + 'A');
                set_string(item, "materialID", id);
            }
            if (id == materialID) {
                slot = item;
            }
        }
        if (slot == nullptr) {
            slot = json_object_new_object();
            json_object_array_add(list, slot);
            set_string(slot, "materialID", materialID);
        }
    }
    if (slot != nullptr) {
        set_int(slot, "rfid", material.rfid);
        set_string(slot, "remainLen", material.remainLen);
        set_int(slot, "editStatus", material.editStatus);
        set_string(slot, "filamentId", material.filamentId);
        set_string(slot, "color", material.color);
        set_string(slot, "brand", material.brand);
        set_string(slot, "name", material.name);
        set_string(slot, "materialType", material.materialType);
        jsonAddInt(slot, "minTemp", material.minTemp);
        jsonAddInt(slot, "maxTemp", material.maxTemp);
        set_string(slot, "pressure", material.pressure);
        set_string(slot, "maxVSpeed", material.maxVSpeed);
    }
    json_object_to_file_ext(FileManagerGetMaterialModifyInfoPath(), root, JSON_C_TO_STRING_PRETTY);
    json_object_put(root);
}

json_object *readModifyFile(void)
{
    json_object *root = json_object_from_file(FileManagerGetMaterialModifyInfoPath());
    return root;
}
