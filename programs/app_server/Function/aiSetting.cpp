/* Function/aiSetting.cpp of stock 1.1.8.0's app-server, 0x18a08-0x1b9ec: the list of AI settings the phone app shows, with its texts
 * in 11 languages, and the orders that change them. GPLv3. */
#include "aiNode.h"
#include "aiSetting.h"

#include <json-c/json.h>
#include <stdio.h>
#include <string.h>

#include <functional>
#include <iostream>
#include <string>
#include <vector>

#include "JsonInter.h"
#include "MsgFrame.h"
#include "MsgSend.h"
#include "ServerMessage.h"
#include "SystemServer.pb-c.h"
#include "crealityCloud.h"
#include "logc.h"
#include "stock_data.h"
#include "systemconfig.h"

static aiNode settings;
static int language;

/* The texts, in the order of ToLanguage(); they come out of the user's own image (stock_data.tsv). */
const char *textAiDetection[LANGUAGES] = TEXT_AI_DETECTION;
const char *textSensitivity[LANGUAGES] = TEXT_SENSITIVITY;
const char *textConventional[LANGUAGES] = TEXT_CONVENTIONAL;
const char *textDetectEverySeconds[LANGUAGES] = TEXT_DETECT_EVERY_SECONDS;
const char *textProfessional[LANGUAGES] = TEXT_PROFESSIONAL;
const char *textIncreasingTheFrequency[LANGUAGES] = TEXT_INCREASING_THE_FREQUENCY;
const char *textFirstLayerDetection[LANGUAGES] = TEXT_FIRST_LAYER_DETECTION;
const char *textMotionAdvance[LANGUAGES] = TEXT_MOTION_ADVANCE;
const char *textSupportsCrealityPrintOnly[LANGUAGES] = TEXT_SUPPORTS_CREALITY_PRINT_ONLY;
const char *textAbnormalitiesInPrinting[LANGUAGES] = TEXT_ABNORMALITIES_IN_PRINTING;
const char *textPrintingPausedDueToFaults[LANGUAGES] = TEXT_PRINTING_PAUSED_DUE_TO_FAULTS;
const char *textFlowRatioCalibration[LANGUAGES] = TEXT_FLOW_RATIO_CALIBRATION;

std::string aiState::aiTest = "0";
std::string aiState::sensitivity = "normal";
std::string aiState::faultStop = "0";
std::string aiState::flow = "0";
std::string aiState::flowRate = "0";
std::string aiState::firstLayer = "0";

static int ToLanguage(const std::string &lang)
{
    int number = GetLanguage();
    if (lang == "zh") {
        number = 0;
    } else if (lang == "en") {
        number = 1;
    } else if (lang == "de") {
        number = 2;
    } else if (lang == "es") {
        number = 3;
    } else if (lang == "fr") {
        number = 4;
    } else if (lang == "it") {
        number = 5;
    } else if (lang == "pt") {
        number = 6;
    } else if (lang == "ru") {
        number = 7;
    } else if (lang == "tu") {
        number = 8;
    } else if (lang == "ja") {
        number = 9;
    } else if (lang == "ko") {
        number = 10;
    }
    return number;
}

static int get_aiSetting(int id, json_object *json, void *)
{
    int list = JsonInter::getint(json, "AISettingList", 0);
    std::string lang = JsonInter::getstring(json, "lang");
    language = ToLanguage(lang);
    logcImpl(0, "Function/aiSetting.cpp:46", "get_aiSetting, language: %d:%s\n", language, lang.c_str());
    if (list == 1) {
        std::string answer = settings.getAnswer();
        logcImpl(0, "Function/aiSetting.cpp:50", "get_aiSetting, value: %s\n", answer.c_str());
        crealitycloud_responsecmd(id, answer);
        return 0;
    }
    return -1;
}

static int set_aiTest(int, json_object *json, void *)
{
    int value = JsonInter::getint(json, "enableAITest", -1);
    if (value != -1) {
        logcImpl(0, "Function/aiSetting.cpp:62", "set_aiTest, value: %d\n", value);
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_sw = 1;
        prefer.sw = value;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int set_firstLayer(int, json_object *json, void *)
{
    int value = JsonInter::getint(json, "firstLayer", -1);
    logcImpl(0, "Function/aiSetting.cpp:82", "set_firstLayer, value: %d\n", value);
    if (value != -1) {
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_firstfloor = 1;
        prefer.firstfloor = value;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int set_flowCalibration(int, json_object *json, void *)
{
    int value = JsonInter::getint(json, "flowCalibration", -1);
    logcImpl(0, "Function/aiSetting.cpp:103", "set_flowCalibration, value: %d\n", value);
    if (value != -1) {
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_flowdetect = 1;
        prefer.flowdetect = value;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int set_flowRateCalibration(int, json_object *json, void *)
{
    int value = JsonInter::getint(json, "flowRateCalibration", -1);
    logcImpl(0, "Function/aiSetting.cpp:124", "set_flowRateCalibration, value: %d\n", value);
    if (value != -1) {
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_flow_em_detect = 1;
        prefer.flow_em_detect = value;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int set_sensitivity(int, json_object *json, void *)
{
    std::string value = JsonInter::getstring(json, "sensitivity");
    logcImpl(0, "Function/aiSetting.cpp:145", "set_sensitivity, value: %s\n", value.c_str());
    int mode = -1;
    if (value == "normal") {
        mode = 1;
    } else if (value == "vocational") {
        mode = 2;
    }
    if (mode != -1) {
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_aimode = 1;
        prefer.aimode = mode;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int set_enableFaultStop(int, json_object *json, void *)
{
    int value = JsonInter::getint(json, "enableFaultStop", 0);
    logcImpl(0, "Function/aiSetting.cpp:176", "set_enableFaultStop, value: %d\n", value);
    if (value != -1) {
        AiControlPrefer prefer = AI_CONTROL_PREFER__INIT;
        AppControlPrint control = APP_CONTROL_PRINT__INIT;
        prefer.has_pauseprint = 1;
        prefer.pauseprint = value;
        control.aipre = &prefer;
        MSG_FRAME_PACK(MSG_ORIGIN_APP_SERVER, 1102, app_control_print, &control);
        SendToManager(&frame, size);
        return 1;
    }
    return -1;
}

static int set_normal(int, json_object *, void *)
{
    logcImpl(0, "Function/aiSetting.cpp:196", "set_normal\n");
    return 0;
}

static int set_vocational(int, json_object *, void *)
{
    logcImpl(0, "Function/aiSetting.cpp:203", "set_vocational\n");
    return 0;
}

static std::string GetText(const char **texts)
{
    int index = language;
    if (index < LANGUAGES) {
        return texts[index];
    }
    return "";
}

static std::string GetText(const char **texts, int number)
{
    int index = language;
    if (index < LANGUAGES) {
        char text[1024] = {0};
        snprintf(text, sizeof(text) - 1, texts[index], number);
        return text;
    }
    return "";
}

void aiSetting_Init()
{
    int model = GetModel();
    logcImpl(1, "Function/aiSetting.cpp:238", "aiSetting, model: %d\n", model);
    aiNode aiTest("enableAITest", [] { return GetText(textAiDetection); }, [] { return GetText(textAbnormalitiesInPrinting); }, AI_SWITCH,
                  aiState::getAiTest);
    crealitycloud_registorcmd(CMD_SET, "enableAITest", set_aiTest, NULL);
    aiNode sensitivity("sensitivity", [] { return GetText(textSensitivity); }, nullptr, AI_CHOICE, aiState::getSensitivity);
    crealitycloud_registorcmd(CMD_SET, "sensitivity", set_sensitivity, NULL);
    aiNode normal("normal", [] { return GetText(textConventional); }, [] { return GetText(textDetectEverySeconds, 30); }, AI_OPTION, nullptr);
    crealitycloud_registorcmd(CMD_SET, "normal", set_normal, NULL);
    aiNode vocational("vocational", [] { return GetText(textProfessional); }, [] { return GetText(textIncreasingTheFrequency); }, AI_OPTION,
                      nullptr);
    crealitycloud_registorcmd(CMD_SET, "vocational", set_vocational, NULL);
    sensitivity.addOption(normal);
    sensitivity.addOption(vocational);
    aiTest.addChild(sensitivity);
    aiNode faultStop("enableFaultStop", [] { return GetText(textPrintingPausedDueToFaults); }, nullptr, AI_SUB_SWITCH, aiState::getFaultStop);
    crealitycloud_registorcmd(CMD_SET, "enableFaultStop", set_enableFaultStop, NULL);
    if (model == 1013 || model == 1014 || model == 1015 || model == 1016 || model == 1018) {
        aiTest.addChild(faultStop);
    } else if (model == 1004 || model == 1008 || model == 1009) {
        aiNode firstLayer("firstLayer", [] { return GetText(textFirstLayerDetection); }, nullptr, AI_SWITCH, aiState::getFirstLayer);
        crealitycloud_registorcmd(CMD_SET, "firstLayer", set_firstLayer, NULL);
        aiTest.addChild(firstLayer);
        aiTest.addChild(faultStop);
    }
    aiNode flow("flowCalibration", [] { return GetText(textMotionAdvance); }, nullptr, AI_SWITCH, aiState::getFlow);
    crealitycloud_registorcmd(CMD_SET, "flowCalibration", set_flowCalibration, NULL);
    aiNode flowRate("flowRateCalibration", [] { return GetText(textFlowRatioCalibration); }, nullptr, AI_SWITCH, aiState::getFlowRate);
    crealitycloud_registorcmd(CMD_SET, "flowRateCalibration", set_flowRateCalibration, NULL);
    aiNode all;
    all.addChild(aiTest);
    if (model == 1013 || model == 1014 || model == 1016 || model == 1018) {
        all.addChild(flow);
        all.addChild(flowRate);
    } else if (model == 1004 || model == 1008 || model == 1009) {
        all.addChild(flow);
    }
    crealitycloud_registorcmd(CMD_GET, "lang", get_aiSetting, NULL);
    crealitycloud_registorcmd(CMD_GET, "AISettingList", get_aiSetting, NULL);
    settings = all;
}

/* Nothing calls it. */
void aiSetting_Test()
{
    language = ToLanguage("zh");
    std::string answer = settings.getAnswer();
    logcImpl(0, "Function/aiSetting.cpp:295", "get_aiSetting, zh value: %s\n", answer.c_str());
    language = ToLanguage("en");
    answer = settings.getAnswer();
    logcImpl(0, "Function/aiSetting.cpp:299", "get_aiSetting, en value: %s\n", answer.c_str());
    language = ToLanguage("ko");
    answer = settings.getAnswer();
    logcImpl(0, "Function/aiSetting.cpp:303", "get_aiSetting, ko value: %s\n", answer.c_str());
    language = ToLanguage("");
    answer = settings.getAnswer();
    logcImpl(0, "Function/aiSetting.cpp:307", "get_aiSetting, null value: %s\n", answer.c_str());
}
