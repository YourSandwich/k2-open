/* Function/aiSetting.cpp of stock 1.1.8.0's app-server: the AI settings the phone app shows as a list. GPLv3. */
#ifndef AISETTING_H
#define AISETTING_H

#include <string>

/* The settings as master-server told them last. */
class aiState
{
public:
    static std::string getAiTest() { return aiTest; }
    static void setAiTest(std::string value) { aiTest = value; }
    static std::string getSensitivity() { return sensitivity; }
    static void setSensitivity(std::string value) { sensitivity = value; }
    static std::string getFaultStop() { return faultStop; }
    static void setFaultStop(std::string value) { faultStop = value; }
    static std::string getFlow() { return flow; }
    static void setFlow(std::string value) { flow = value; }
    static std::string getFlowRate() { return flowRate; }
    static void setFlowRate(std::string value) { flowRate = value; }
    static std::string getFirstLayer() { return firstLayer; }
    static void setFirstLayer(std::string value) { firstLayer = value; }

private:
    static std::string aiTest;
    static std::string sensitivity;
    static std::string faultStop;
    static std::string flow;
    static std::string flowRate;
    static std::string firstLayer;
};

void aiSetting_Init();

#endif
