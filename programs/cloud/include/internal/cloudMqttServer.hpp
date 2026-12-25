// The MQTT connection to Creality's cloud, a ThingsBoard server: the printer's values go up, orders come down.
#pragma once
#include <MQTTAsync.h>
#include <stdint.h>

#include <atomic>
#include <functional>
#include <memory>
#include <string>

#include "internal/condTask.hpp"

enum CLOUD_MQTT_STATE { CLOUD_MQTT_IDLE, CLOUD_MQTT_START, CLOUD_MQTT_CONNECTED, CLOUD_MQTT_SUBSCRIBED };

class cloudMqttServer : public condTask {
public:
    cloudMqttServer();
    ~cloudMqttServer();
    static std::shared_ptr<cloudMqttServer> getInstance() { return m_instance; }
    int taskRun() override;
    int preHook() override;
    int afterHook() override;

    void Start(std::string &token, std::string &uri);
    void Stop();
    int SendTelemetry(std::string &text);
    int SendAttributes(std::string &text);
    int ResponseRpc(std::string &text, int id);
    void RegisterRecvJsonCb(std::function<int(int, std::string)> callback);
    void RegisterConStateCb(std::function<int(int)> callback);

    static void onConnect(void *context, MQTTAsync_successData *response);
    static void onConnectFailure(void *context, MQTTAsync_failureData *response);
    static void onSubscribe(void *context, MQTTAsync_successData *response);
    static void onSubscribeFailure(void *context, MQTTAsync_failureData *response);
    static void onSubscribe_1(void *context, MQTTAsync_successData *response);
    static void onSubscribeFailure_1(void *context, MQTTAsync_failureData *response);
    static void onDisconnect(void *context, MQTTAsync_successData *response);
    static void onDisconnectFailure(void *context, MQTTAsync_failureData *response);
    static void conn_lost(void *context, char *cause);
    static int msg_rcv_process(void *context, char *topic, int topicLength, MQTTAsync_message *message);
    static void logProperties(MQTTProperties *props);

    static std::shared_ptr<cloudMqttServer> m_instance;

private:
    void setState(CLOUD_MQTT_STATE state);
    int CreateMqtt();
    int ConnectMqtt();
    int ExitMqtt();
    int SubscribeTopics(MQTTAsync &client);
    int UserMqttSend(const char *topic, int length, char *data, int qos);
    static unsigned int getId()
    {
        static unsigned int id = 0;
        if (id == 0x0fffffff)
            id = 0;
        return ++id;
    }

    uint64_t sendTimeout = 30;
    std::string telemetryTopic = "v1/devices/me/telemetry";
    std::string attributesTopic = "v1/devices/me/attributes";
    int64_t sendTime;
    std::string sending;  // the topic of the message on its way
    std::function<int(int)> stateCallback;
    std::function<int(int, std::string)> recvCallback;
    MQTTAsync client;
    int mqttStatus;  // 2 and 4: subscribed to attributes and orders, 8: connected
    std::atomic<int> state;  // CLOUD_MQTT_STATE
    std::string token;
    std::string uri;
};
