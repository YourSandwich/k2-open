/* The list of the phone app's settings as a tree, from Function/aiSetting.cpp of stock 1.1.8.0's app-server. GPLv3. */
#ifndef AINODE_H
#define AINODE_H

#include <json-c/json.h>

#include <functional>
#include <string>
#include <vector>

#include "JsonInter.h"

enum aiNodeType { AI_SWITCH = 1, AI_CHOICE, AI_OPTION = 4, AI_SUB_SWITCH }; /* the phone app's numbers */

/* One line of the list. */
class aiNode
{
public:
    aiNode() {}
    aiNode(const std::string &nodeKey, const std::function<std::string()> &getTitle, const std::function<std::string()> &getDesc,
           aiNodeType nodeType, std::function<std::string()> getValue)
    {
        key = nodeKey;
        title = getTitle;
        desc = getDesc;
        type = nodeType;
        value = getValue;
    }
    void addOption(aiNode &node) { options.push_back(std::move(node)); }
    void addChild(aiNode &node) { children.push_back(std::move(node)); }
    std::string getAnswer()
    {
        json_object *answer = json_object_new_object();
        JsonInter::add(answer, "code", 0);
        JsonInter::add(answer, "msg", "success");
        json_object *list = json_object_new_array();
        JsonInter::add(answer, "list", list);
        for (int i = 0; (size_t)i < children.size(); i++) {
            json_object_array_add(list, children[i].toJson());
        }
        std::string text = json_object_to_json_string(answer);
        json_object_put(answer);
        return text;
    }

private:
    json_object *toJson()
    {
        json_object *node = json_object_new_object();
        JsonInter::add(node, "key", key);
        if (title) {
            JsonInter::add(node, "title", title());
        }
        if (desc) {
            JsonInter::add(node, "desc", desc());
        }
        JsonInter::add(node, "type", type);
        if (value) {
            JsonInter::add(node, "value", value());
        }
        if (options.size()) {
            json_object *list = json_object_new_array();
            JsonInter::add(node, "options", list);
            for (int i = 0; (size_t)i < options.size(); i++) {
                json_object_array_add(list, options[i].toJson());
            }
        }
        if (children.size()) {
            json_object *list = json_object_new_array();
            JsonInter::add(node, "children", list);
            for (int i = 0; (size_t)i < children.size(); i++) {
                json_object_array_add(list, children[i].toJson());
            }
        }
        return node;
    }

    std::string key;
    std::function<std::string()> title;
    std::function<std::string()> desc;
    aiNodeType type;
    std::function<std::string()> value;
    std::vector<aiNode> options;
    std::vector<aiNode> children;
};

#endif
