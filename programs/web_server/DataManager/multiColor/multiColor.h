/* The page's commands for the CFS. web-server 1.1.8.0's DataManager/multiColor/multiColor.cpp has them. GPLv3. */
#ifndef MULTI_COLOR_H
#define MULTI_COLOR_H

#include <json-c/json.h>

#include <string>

#include "MsgFrame.h"

std::string colorMatchProc(json_object *obj, int sockId);
std::string reqColorMatchProc(json_object *obj, int sockId);
std::string modifyMaterialProc(json_object *obj, int sockId);
std::string dryBoxProc(json_object *obj, int sockId);
std::string autoDryProc(json_object *obj, int sockId);
std::string dryPauseProc(json_object *obj, int sockId);
std::string autoHumProc(json_object *obj, int sockId);
std::string feedProc(json_object *obj, int sockId);
std::string reqMaterialBoxsInfoProc(json_object *obj, int sockId);
std::string reqBoxConfigProc(json_object *obj, int sockId);
std::string boxConfigProc(json_object *obj, int sockId);
std::string errorHandlingProc(json_object *obj, int sockId);
std::string getMaterialBinStatus(json_object *obj, int sockId);
std::string refreshBoxProc(json_object *obj, int sockId);
std::string multiColorPrintProc(json_object *obj, int sockId);
void UserGetMaterialBoxsResult(MsgFrame *msg);
void procModifyMaterial(MsgFrame *msg);
void procBoxConfig(MsgFrame *msg);
void askBoxConfig();
void setPrintFrom(int from);
int getFeedState(int load, int quit);
int multiColorIsConnected();
void multiColorInit();
int multiColorRelease();

#endif
