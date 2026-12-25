// src/cloudTools/cloudMqttServer.cpp of stock libcrealitycloud.so 1.1.8.0, 0x24ec8-0x26610. The options, logProperties and
// msg_rcv_process follow the sample paho_c_sub.c of Eclipse Paho's MQTT C client 1.3.1 (EPL-1.0 or EDL-1.0; IBM Corp., Ian Craggs).
#include "internal/cloudMqttServer.hpp"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <iostream>

#include "logc.h"

struct pubsub_opts {
    int publisher;
    int quiet;
    int verbose;
    int tracelevel;
    const char *delimiter;
    int maxdatalen;
    const char *message;
    const char *filename;
    int stdin_lines;
    int stdlin_complete;
    int null_message;
    int MQTTVersion;
    const char *topic;
    const char *clientid;
    int qos;
    int retained;
    const char *username;
    const char *password;
    const char *host;
    const char *port;
    const char *connection;
    int keepalive;
    int unused[18];
};

struct pubsub_opts opts = {0, 0, 0, 0, "\n", 100, NULL, NULL, 1, 0, 0, MQTTVERSION_DEFAULT, "v1/devices/me/attributes", "paho-c-sub",
                           0, 0, NULL, NULL, NULL, "NULL", NULL, 30, {0}};

std::shared_ptr<cloudMqttServer> cloudMqttServer::m_instance(new cloudMqttServer);

cloudMqttServer::cloudMqttServer()
{
    state = CLOUD_MQTT_IDLE;
}

cloudMqttServer::~cloudMqttServer()
{
}

void cloudMqttServer::setState(CLOUD_MQTT_STATE state)
{
    if (this->state.load() == state)
        return;
    this->state = state;
    if (stateCallback)
        stateCallback(this->state.load());
}

void cloudMqttServer::Start(std::string &token, std::string &uri)
{
    if (state.load() != CLOUD_MQTT_IDLE)
        return;
    this->token = token;
    this->uri = uri;
    mqttStatus = 0;
    setState(CLOUD_MQTT_START);
    StartTask();
}

void cloudMqttServer::Stop()
{
    if (state.load() == CLOUD_MQTT_IDLE)
        return;
    state = CLOUD_MQTT_IDLE;
    if (ExitMqtt() != 0) {
        StopTask();
    } else {
        running = false;
        if (thread.joinable())
            thread.join();
    }
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:64", "cloudMqttServer stop end");
}

int cloudMqttServer::preHook()
{
    return CreateMqtt();
}

int cloudMqttServer::taskRun()
{
    switch (state.load()) {
    case CLOUD_MQTT_START:
        interval = 30;
        ConnectMqtt();
        break;
    case CLOUD_MQTT_CONNECTED:
        interval = 5;
        SubscribeTopics(client);
        break;
    case CLOUD_MQTT_SUBSCRIBED:
        interval = 30;
        break;
    default:
        logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:99", "cloudMqttServer idle");
        break;
    }
    return 0;
}

int cloudMqttServer::afterHook()
{
    MQTTAsync_setCallbacks(client, this, NULL, NULL, NULL);
    mqttStatus = 0;
    setState(CLOUD_MQTT_IDLE);
    recvCallback = nullptr;
    stateCallback = nullptr;
    MQTTAsync_destroy(&client);
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:113", "cloudMqttServer task end");
    return 0;
}

int cloudMqttServer::msg_rcv_process(void *context, char *topic, int, MQTTAsync_message *message)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    size_t delimlen = 0;
    if (opts.verbose)
        logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:133", "len = %d, topic = %s\t", message->payloadlen, topic);
    if (opts.delimiter)
        delimlen = strlen(opts.delimiter);
    if (opts.delimiter == NULL ||
        ((size_t)message->payloadlen > delimlen && strncmp(opts.delimiter, &((char *)message->payload)[message->payloadlen - delimlen], delimlen) == 0))
        logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:138", "%.*s", message->payloadlen, (char *)message->payload);
    if (message->struct_version == 1 && opts.verbose)
        logProperties(&message->properties);
    fflush(stdout);
    char text[message->payloadlen + 10];
    memset(text, 0, message->payloadlen + 10);
    memcpy(text, message->payload, message->payloadlen);
    if (topic) {
        char *request = strstr(topic, "request/");
        if (request) {
            if (self->recvCallback)
                self->recvCallback(atoi(request + strlen("request/")), text);
        } else if (strstr(topic, self->telemetryTopic.c_str())) {
            self->sending = "";
        }
        MQTTAsync_free(topic);
    }
    MQTTAsync_freeMessage(&message);
    return 1;
}

int cloudMqttServer::CreateMqtt()
{
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:169", "start mqtt for iot tb ...\n");
    int rc = MQTTAsync_create(&client, uri.c_str(), opts.clientid, MQTTCLIENT_PERSISTENCE_NONE, NULL);
    if (rc != MQTTASYNC_SUCCESS) {
        logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:172", "Failed to create client, return code %d\n", rc);
        return 1;
    }
    rc = MQTTAsync_setCallbacks(client, this, conn_lost, msg_rcv_process, NULL);
    if (rc != MQTTASYNC_SUCCESS) {
        logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:179", "Failed to set callbacks, return code %d\n", rc);
        return 1;
    }
    return 0;
}

int cloudMqttServer::ConnectMqtt()
{
    MQTTAsync_connectOptions options = MQTTAsync_connectOptions_initializer;
    options.keepAliveInterval = 10;
    options.cleansession = 0;
    options.onSuccess = onConnect;
    options.onFailure = onConnectFailure;
    options.context = this;
    options.username = token.c_str();
    options.connectTimeout = 15;
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:200", "MQTTAsync_connect start!\n");
    int rc = MQTTAsync_connect(client, &options);
    if (rc != MQTTASYNC_SUCCESS)
        logcImpl(3, "src/cloudTools/cloudMqttServer.cpp:202", "Failed to start connect, return code %d, will try again!\n", rc);
    return rc;
}

int cloudMqttServer::ExitMqtt()
{
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:210", "mqtt client while exit!");
    MQTTAsync_disconnectOptions options = MQTTAsync_disconnectOptions_initializer;
    options.onSuccess = onDisconnect;
    options.onFailure = onDisconnectFailure;
    options.context = this;
    int rc = MQTTAsync_disconnect(client, &options);
    if (rc != MQTTASYNC_SUCCESS) {
        logcImpl(3, "src/cloudTools/cloudMqttServer.cpp:217", "Failed to start disconnect, return code %d\n", rc);
        return 1;
    }
    return 0;
}

int cloudMqttServer::SubscribeTopics(MQTTAsync &client)
{
    MQTTAsync_responseOptions options = MQTTAsync_responseOptions_initializer;
    logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:229", "Subscribing to topic %s with client %s at QoS %d\n", opts.topic, opts.clientid,
             opts.qos);
    options.onSuccess = onSubscribe;
    options.onFailure = onSubscribeFailure;
    options.context = this;
    int ret = 0;
    int rc = MQTTAsync_subscribe(client, "v1/devices/me/attributes/response/+", opts.qos, &options);
    if (rc != MQTTASYNC_SUCCESS) {
        logcImpl(3, "src/cloudTools/cloudMqttServer.cpp:235", "Failed to start subscribe, return code %s\n", MQTTAsync_strerror(rc));
        ret = -1;
    }
    options.onSuccess = onSubscribe_1;
    options.onFailure = onSubscribeFailure_1;
    rc = MQTTAsync_subscribe(client, "v1/devices/me/rpc/request/+", opts.qos, &options);
    if (rc != MQTTASYNC_SUCCESS) {
        logcImpl(3, "src/cloudTools/cloudMqttServer.cpp:242", "Failed to start subscribe rpc, return code %s\n", MQTTAsync_strerror(rc));
        ret = -1;
    }
    return ret;
}

void cloudMqttServer::logProperties(MQTTProperties *props)
{
    for (int i = 0; i < props->count; ++i) {
        MQTTPropertyCodes id = props->array[i].identifier;
        const char *name = MQTTPropertyName(id);
        switch (MQTTProperty_getType(id)) {
        case MQTTPROPERTY_TYPE_BYTE:
            logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:263", "Property name %s value %d", name, props->array[i].value.byte);
            break;
        case MQTTPROPERTY_TYPE_TWO_BYTE_INTEGER:
            logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:266", "Property name %s value %d\n", name, props->array[i].value.integer2);
            break;
        case MQTTPROPERTY_TYPE_FOUR_BYTE_INTEGER:
            logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:269", "Property name %s value %d\n", name, props->array[i].value.integer4);
            break;
        case MQTTPROPERTY_TYPE_VARIABLE_BYTE_INTEGER:
            logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:272", "Property name %s value %d\n", name, props->array[i].value.integer4);
            break;
        case MQTTPROPERTY_TYPE_BINARY_DATA:
        case MQTTPROPERTY_TYPE_UTF_8_ENCODED_STRING:
            logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:277", "Property name %s value len %.*s\n", name, props->array[i].value.data.len,
                     props->array[i].value.data.data);
            break;
        case MQTTPROPERTY_TYPE_UTF_8_STRING_PAIR:
            logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:282", "Property name %s key %.*s value %.*s\n", name,
                     props->array[i].value.data.len, props->array[i].value.data.data, props->array[i].value.value.len,
                     props->array[i].value.value.data);
            break;
        }
    }
}

void cloudMqttServer::onSubscribe(void *context, MQTTAsync_successData *)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:296", "subscribe SUB_ATTRIBUTES_TOPIC success!");
    self->mqttStatus |= 2;
    if ((self->mqttStatus & 6) == 6) {
        self->setState(CLOUD_MQTT_SUBSCRIBED);
        self->NotifyOne();
    }
}

void cloudMqttServer::onSubscribeFailure(void *context, MQTTAsync_failureData *)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:314", "subscribe SUB_ATTRIBUTES_TOPIC failed!");
    self->mqttStatus &= ~2;
    self->setState(CLOUD_MQTT_CONNECTED);
}

void cloudMqttServer::onSubscribe_1(void *context, MQTTAsync_successData *)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:328", "subscribe SUB_RPC_TOPIC success!");
    self->mqttStatus |= 4;
    if ((self->mqttStatus & 6) == 6) {
        self->setState(CLOUD_MQTT_SUBSCRIBED);
        self->NotifyOne();
    }
}

void cloudMqttServer::onSubscribeFailure_1(void *context, MQTTAsync_failureData *)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:346", "subscribe SUB_RPC_TOPIC failed!");
    self->mqttStatus &= ~4;
    self->setState(CLOUD_MQTT_CONNECTED);
}

void cloudMqttServer::conn_lost(void *context, char *)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:360", "conn_lost");
    self->mqttStatus &= ~6;
    self->setState(CLOUD_MQTT_START);
    self->NotifyOne();
}

void cloudMqttServer::onConnect(void *context, MQTTAsync_successData *)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:377", "onConnect suc");
    self->setState(CLOUD_MQTT_CONNECTED);
    self->sending = "";
    self->NotifyOne();
}

void cloudMqttServer::onConnectFailure(void *context, MQTTAsync_failureData *response)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    logcImpl(3, "src/cloudTools/cloudMqttServer.cpp:393", "Connect failed, rc %s\n", response ? MQTTAsync_strerror(response->code) : "none");
    self->setState(CLOUD_MQTT_START);
}

void cloudMqttServer::onDisconnect(void *context, MQTTAsync_successData *)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    self->running = false;
    self->NotifyOne();
    logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:410", "onDisconnect m_mqttStatus %d ", self->mqttStatus & 8);
}

void cloudMqttServer::onDisconnectFailure(void *context, MQTTAsync_failureData *response)
{
    cloudMqttServer *self = (cloudMqttServer *)context;
    self->running = false;
    self->NotifyOne();
    logcImpl(3, "src/cloudTools/cloudMqttServer.cpp:424", "Disconnect failed, rc %d  m_mqttStatus %d\n", response->code, self->mqttStatus & 8);
}

int cloudMqttServer::UserMqttSend(const char *topic, int length, char *data, int qos)
{
    if (state.load() < CLOUD_MQTT_CONNECTED) {
        logcImpl(2, "src/cloudTools/cloudMqttServer.cpp:431", "send fail, mqtt no connection\n");
        return -1;
    }
    if (length == 0) {
        logcImpl(2, "src/cloudTools/cloudMqttServer.cpp:437", "send fail, no data\n");
        return 0;
    }
    int rc = MQTTAsync_send(client, topic, length, data, qos, opts.retained, NULL);
    if (rc != MQTTASYNC_SUCCESS)
        logcImpl(3, "src/cloudTools/cloudMqttServer.cpp:443", "Error from MQTTAsync_send: %s\n", MQTTAsync_strerror(rc));
    return rc;
}

int cloudMqttServer::SendTelemetry(std::string &text)
{
    logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:456", "Telemetry send status %d data: %s ", state.load(), text.c_str());
    if (state.load() < CLOUD_MQTT_CONNECTED || text.empty()) {
        logcImpl(2, "src/cloudTools/cloudMqttServer.cpp:459", "telemetry send fail\n");
        return -1;
    }
    if ((uint64_t)(time(NULL) - sendTime) > sendTimeout)
        sending = "";
    if (!sending.empty()) {
        logcImpl(1, "src/cloudTools/cloudMqttServer.cpp:468", "network busy,will send last time");
        return -1;
    }
    sending = telemetryTopic + "/" + std::to_string(getId());
    sendTime = time(NULL);
    if (UserMqttSend(sending.c_str(), text.length(), (char *)text.c_str(), 0) != 0)
        return -1;
    return 0;
}

int cloudMqttServer::SendAttributes(std::string &text)
{
    logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:491", "Attributes send data: %s", text.c_str());
    if (UserMqttSend(attributesTopic.c_str(), text.length(), (char *)text.c_str(), 0) != 0)
        return -1;
    return 0;
}

int cloudMqttServer::ResponseRpc(std::string &text, int id)
{
    logcImpl(0, "src/cloudTools/cloudMqttServer.cpp:509", "Response Rpc id: %d len: %d; data: %s", id, text.length(), text.c_str());
    std::string topic = "v1/devices/me/rpc/response/" + std::to_string(id);
    if (UserMqttSend(topic.c_str(), text.length(), (char *)text.c_str(), 0) != 0)
        return -1;
    return 0;
}

void cloudMqttServer::RegisterRecvJsonCb(std::function<int(int, std::string)> callback)
{
    recvCallback = callback;
}

void cloudMqttServer::RegisterConStateCb(std::function<int(int)> callback)
{
    stateCallback = callback;
}
