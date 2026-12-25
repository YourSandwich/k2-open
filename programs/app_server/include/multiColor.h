/* Function/multiColor/multiColor.cpp of stock 1.1.8.0's app-server: the CFS boxes and their filaments. GPLv3. */
#ifndef MULTICOLOR_H
#define MULTICOLOR_H

#include <json-c/json.h>

#include <string>

#include "MsgFrame.h"

const int SLOTS_PER_BOX = 4;

void RegisterMaterialBoxes();
int ReleaseMaterialBoxes();
json_object *GetInsufficientConsumables(json_object *used);

/* master-server's messages */
void HandleMaterialBoxes(MsgFrame *msg);
void HandleModifyMaterial(MsgFrame *msg);
void HandleMaterialBoxConfig(MsgFrame *msg);
void UserGetMaterialList(MsgFrame *msg);
void AskMaterialBoxConfig();
int AskMaterialBoxes();

/* the cloud's commands: 1 or 0 done, -1 not theirs */
int get_cfsList(int id, json_object *value, void *userData);
int get_cfsInfo(int id, json_object *value, void *userData);
int get_cfsDetail(int id, json_object *value, void *userData);
int get_queryParseGCode(int id, json_object *value, void *userData);
int set_autoRefill(int id, json_object *value, void *userData);
int set_cAutoFeed(int id, json_object *value, void *userData);
int set_cSelfTest(int id, json_object *value, void *userData);
int set_cAutoUpdateFilament(int id, json_object *value, void *userData);
int set_sendFile(int id, json_object *value, void *userData);
int set_parseGCode(int id, json_object *value, void *userData);
int set_parseLocalGCodeFile(int id, json_object *value, void *userData);
int set_cancelParseGCode(int id, json_object *value, void *userData);
int set_cId(int id, json_object *value, void *userData);
int set_cRFIDRefresh(int id, json_object *value, void *userData);
int set_feed(int id, json_object *value, void *userData);

int set_print_colorList(const std::string &gcodePath, json_object *list);
std::string GetParsedFile(const std::string &url);
void SetEnableCfs(int enable);
std::string GetBoxVersion(unsigned int box);
int AreBoxesThere();

#endif
