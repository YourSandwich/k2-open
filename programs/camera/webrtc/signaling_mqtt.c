/* The signalling of the live picture through the printer's MQTT link: app-server hands the messages over in two queues. After libpeer's
 * signaling_http.c; webrtc 1.1.8.0, 0x1f5ac-0x20c00. GPLv3. */
#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <cJSON.h>

#include "client_ring.h"
#include "log.h"
#include "peer_connection.h"
#include "queue_message.h"
#include "signaling_services.h"

struct SignalingMqtt {
    SignalingObserver *observer;
    int out;
    int in;
    int running;
    char device[128];
};

static int put_message(int queue, const char *text);

static void send_candidate(SignalingMqtt *mqtt, const char *client_id, const char *candidate)
{
    LOG(INFO, 55, "send_candidate : %s", candidate);
    cJSON *message = cJSON_CreateObject();
    cJSON_AddStringToObject(message, "msgType", "p2p");
    cJSON_AddStringToObject(message, "toType", "app");
    cJSON_AddStringToObject(message, "action", "ice_msg");
    cJSON_AddStringToObject(message, "to", client_id);
    cJSON_AddStringToObject(message, "from", mqtt->device);
    cJSON *data = cJSON_CreateObject();
    cJSON *sdp_message = cJSON_CreateObject();
    cJSON_AddStringToObject(sdp_message, "type", "candidate");
    cJSON_AddStringToObject(data, "candidate", candidate);
    cJSON_AddNumberToObject(data, "sdpMLineIndex", 0);
    cJSON_AddStringToObject(data, "sdpMid", "0");
    cJSON_AddItemToObject(sdp_message, "data", data);
    cJSON_AddItemToObject(message, "sdpMessage", sdp_message);
    cJSON_AddNumberToObject(message, "code", 0);
    cJSON *params = cJSON_CreateObject();
    cJSON *request = cJSON_CreateObject();
    cJSON_AddItemToObject(params, "webrtc", message);
    cJSON_AddStringToObject(request, "method", "set");
    cJSON_AddItemToObject(request, "params", params);
    char *text = cJSON_PrintUnformatted(request);
    cJSON_Delete(request);
    put_message(mqtt->out, text);
    free(text);
}

static void send_answer(SignalingMqtt *mqtt, const char *client_id, const char *sdp)
{
    cJSON *message = cJSON_CreateObject();
    cJSON_AddStringToObject(message, "msgType", "p2p");
    cJSON_AddStringToObject(message, "toType", "app");
    cJSON_AddStringToObject(message, "action", "ice_msg");
    cJSON_AddStringToObject(message, "to", client_id);
    cJSON_AddStringToObject(message, "from", mqtt->device);
    cJSON *data = cJSON_CreateObject();
    cJSON *sdp_message = cJSON_CreateObject();
    cJSON_AddStringToObject(sdp_message, "type", "answer");
    cJSON_AddStringToObject(data, "type", "answer");
    cJSON_AddStringToObject(data, "sdp", sdp);
    cJSON_AddItemToObject(sdp_message, "data", data);
    cJSON_AddItemToObject(message, "sdpMessage", sdp_message);
    cJSON_AddNumberToObject(message, "code", 0);
    LOG(INFO, 99, "send_answer sdp: %s", sdp);
    cJSON *params = cJSON_CreateObject();
    cJSON *request = cJSON_CreateObject();
    cJSON_AddItemToObject(params, "webrtc", message);
    cJSON_AddStringToObject(request, "method", "set");
    cJSON_AddItemToObject(request, "params", params);
    char *text = cJSON_PrintUnformatted(request);
    LOG(DEBUG, 108, "generate answer,and candidate:\n");
    cJSON_Delete(request);
    put_message(mqtt->out, text);
    free(text);
}

const char *get_string(const cJSON *object, const char *name)
{
    cJSON *item = cJSON_GetObjectItem(object, name);
    if (item && (item->type & 0xff) == cJSON_String) {
        return item->valuestring;
    }
    return "";
}

static void take_offer(SignalingObserver *observer, const char *client_id, const cJSON *data)
{
    const char *sdp = get_string(data, "sdp");
    if (*sdp) {
        LOG(INFO, 141, "from:%s \noffer: %s", client_id, sdp);
        signaling_observer_notify_event(observer, SIGNALING_EVENT_GET_OFFER, client_id, (char *)sdp);
    }
}

static void take_candidate(SignalingObserver *observer, const char *client_id, const cJSON *data)
{
    const char *candidate = get_string(data, "candidate");
    if (*candidate) {
        LOG(INFO, 148, "from:%s \ncandidate: %s", client_id, candidate);
        signaling_observer_notify_event(observer, SIGNALING_EVENT_GET_CANDIDATE, client_id, (char *)candidate);
    }
}

static void take_ice_servers(const cJSON *servers)
{
    int port = 0;
    NiceRelayType type = NICE_RELAY_TYPE_TURN_TCP;
    if (servers == NULL || !cJSON_IsArray(servers)) {
        return;
    }
    int count = cJSON_GetArraySize(servers);
    LOG(DEBUG, 162, "parse_server Len: %d\n", count);
    for (int i = 0; i < 1; i++) {
        cJSON *server = cJSON_GetArrayItem(servers, i);
        if (server == NULL) {
            break;
        }
        const char *urls = get_string(server, "urls");
        const char *username = get_string(server, "username");
        const char *credential = get_string(server, "credential");
        LOG(DEBUG, 171, "urls:%s username:%s credential:%s\n", urls, username, credential);
        if (strstr(urls, "turn:")) {
            char *host = (char *)urls + 5;
            char *rest = strchr(host, ':');
            if (rest) {
                *rest++ = '\0';
                port = atoi(rest);
                rest = strstr(rest, "transport=");
                if (rest) {
                    rest += 10;
                    if (strcmp(rest, "udp") == 0) {
                        type = NICE_RELAY_TYPE_TURN_UDP;
                    } else if (strcmp(rest, "tls") == 0) {
                        type = NICE_RELAY_TYPE_TURN_TLS;
                    }
                }
            }
            peer_connection_set_ice_server(host, port, username, credential, type);
            LOG(DEBUG, 190, "###iceServer %s portNum:%d relayType:%d\n", host, port, type);
        }
    }
}

void take_message(SignalingObserver *observer, const char *text)
{
    cJSON *message = cJSON_Parse(text);
    if (message == NULL) {
        LOG(ERROR, 199, "parse request fail");
        return;
    }
    const char *action = get_string(message, "action");
    const char *from = get_string(message, "from");
    take_ice_servers(cJSON_GetObjectItem(message, "iceServers"));
    if (strcmp(action, "join") == 0) {
        LOG(DEBUG, 219, "join ack\r\n");
    } else if (strcmp(action, "push_online") == 0) {
        LOG(DEBUG, 222, "push_online ack\r\n");
    } else if (strcmp(action, "ice_msg") == 0) {
        cJSON *sdp_message = cJSON_GetObjectItem(message, "sdpMessage");
        if (sdp_message && (sdp_message->type & 0xff) == cJSON_Object) {
            const char *type = get_string(sdp_message, "type");
            cJSON *data = cJSON_GetObjectItem(sdp_message, "data");
            if (data && (data->type & 0xff) == cJSON_Object) {
                if (strcmp(type, "offer") == 0) {
                    take_offer(observer, from, data);
                } else if (strcmp(type, "candidate") == 0) {
                    take_candidate(observer, from, data);
                }
            }
        }
    }
    cJSON_Delete(message);
}

static void empty_queue(int queue)
{
    QueueMessage message;
    while (msgrcv(queue, &message, sizeof(message), 0, IPC_NOWAIT) != -1) {
    }
    LOG(INFO, 239, "The message queue has been emptied");
}

/* Makes the message "push_state" of all clients every 30 s, and sends it nowhere; closes the connections that failed. */
static void *watch_connections(void *unused)
{
    (void)unused;
    pthread_detach(pthread_self());
    while (1) {
        if (!ring_is_empty(&get_pc_manager()->connections)) {
            int count = 0;
            cJSON *message = cJSON_CreateObject();
            cJSON *state = cJSON_CreateObject();
            cJSON_AddStringToObject(message, "action", "push_state");
            cJSON_AddStringToObject(message, "to", "server");
            cJSON *pool = cJSON_AddArrayToObject(state, "pcPool");
            g_mutex_lock(&get_pc_manager()->mutex);
            PeerConnection *pc, *next;
            RING_EACH_OF_TAKING(pc, next, &get_pc_manager()->connections, node) {
                if (pc->client_id && pc->connected_time > 0) {
                    if (((strcmp(pc->state, "failed") == 0 || strcmp(pc->state, "closed") == 0) &&
                         time(NULL) - pc->connected_time >= 120) || pc->send_errors > 600) {
                        LOG(DEBUG, 273, "bad pc recycle[pc:%p]:from:[%s] nice_agent_err:%d\n", pc, pc->client_id, pc->send_errors);
                        g_mutex_unlock(&get_pc_manager()->mutex);
                        destroy_connection(pc);
                        g_mutex_lock(&get_pc_manager()->mutex);
                    } else {
                        cJSON *one = cJSON_CreateObject();
                        LOG(DEBUG, 280, "pc state: %s,from:%s\n", pc->state, pc->client_id);
                        cJSON_AddStringToObject(one, "iceState", pc->state);
                        cJSON_AddStringToObject(one, "clientId", pc->client_id);
                        cJSON_AddNumberToObject(one, "connectedTime", pc->connected_time);
                        cJSON_AddItemToArray(pool, one);
                        count++;
                    }
                }
            }
            g_mutex_unlock(&get_pc_manager()->mutex);
            cJSON_AddItemToObject(message, "pushState", state);
            if (count) {
                char *text = cJSON_PrintUnformatted(message);
                if (text) {
                    free(text);
                }
            }
            cJSON_Delete(message);
        }
        sleep(30);
    }
    return NULL;
}

SignalingMqtt *signaling_mqtt_create(const char *host, int port, const char *call, const char *room, SignalingObserver *observer)
{
    pthread_t thread;
    LOG(DEBUG, 329, "signaling_mqtt_create %s:%d\r\n", host, port);
    printf("signaling_mqtt_create call:%s roomNo:%s\n", call, room);
    SignalingMqtt *mqtt = malloc(sizeof(SignalingMqtt));
    if (mqtt == NULL) {
        return NULL;
    }
    mqtt->running = 0;
    memset(mqtt->device, 0, sizeof(mqtt->device));
    if (call) {
        strncpy(mqtt->device, call, sizeof(mqtt->device));
    }
    mqtt->out = msgget(QUEUE_MQTT_OUT, IPC_CREAT | 0666);
    if (mqtt->out == -1) {
        LOG(ERROR, 342, "errno = %s\n", strerror(errno));
        LOG(ERROR, 343, "create send msg queue fail\n");
    }
    mqtt->in = msgget(QUEUE_MQTT_IN, IPC_CREAT | 0666);
    if (mqtt->in == -1) {
        LOG(ERROR, 349, "errno = %s\n", strerror(errno));
        LOG(ERROR, 350, "create recv msg queue fail\n");
    }
    empty_queue(mqtt->in);
    mqtt->observer = observer;
    pthread_create(&thread, NULL, watch_connections, NULL);
    return mqtt;
}

void signaling_mqtt_destroy(SignalingMqtt *mqtt)
{
    if (mqtt) {
        free(mqtt);
    }
}

static int say_ping(SignalingMqtt *mqtt)
{
    QueueMessage message;
    put_message(mqtt->out, "ping");
    usleep(10000);
    if (msgrcv(mqtt->in, &message, sizeof(message), 0, IPC_NOWAIT) > 0 && message.length != 0) {
        if (strcmp(message.text, "pong") != 0 && strcmp(message.text, "ping") != 0) {
            take_message(mqtt->observer, message.text);
        }
        return 1;
    }
    return 0;
}

void signaling_mqtt_dispatch(SignalingMqtt *mqtt)
{
    bool connected = false;
    if (mqtt == NULL) {
        return;
    }
    mqtt->running = 1;
    while (mqtt->running) {
        if (!connected) {
            if (!say_ping(mqtt)) {
                LOG(INFO, 376, "mqtt connecting!!!!");
                sleep(1);
                connected = false;
            } else {
                LOG(INFO, 379, "mqtt connected!!!");
                connected = true;
            }
        } else {
            QueueMessage message;
            if (msgrcv(mqtt->in, &message, sizeof(message), 0, 0) > 0 && message.length != 0) {
                if (strcmp(message.text, "ping") == 0) {
                    connected = false;
                    continue;
                }
                if (strcmp(message.text, "pong") == 0) {
                    continue;
                }
                take_message(mqtt->observer, message.text);
            }
            usleep(10000);
        }
    }
}

void signaling_mqtt_shutdown(SignalingMqtt *mqtt)
{
    if (mqtt) {
        mqtt->running = 0;
    }
}

static int put_message(int queue, const char *text)
{
    QueueMessage message;
    if (queue == -1) {
        LOG(ERROR, 421, "message queue not created\n");
        return queue;
    }
    int length = strlen(text);
    memset(&message, 0, sizeof(message));
    message.length = length;
    message.type = 1;
    message.kind = QUEUE_KIND_WEBRTC;
    memcpy(message.text, text, length < QUEUE_TEXT ? length : QUEUE_TEXT);
    msgsnd(queue, &message, length + offsetof(QueueMessage, text), IPC_NOWAIT);
    return 0;
}

void signaling_mqtt_send_answer(SignalingMqtt *mqtt, PeerConnection *pc, const char *sdp)
{
    if (mqtt == NULL || sdp == NULL) {
        return;
    }
    const char *client_id = pc->client_id;
    send_answer(mqtt, client_id, sdp);
    gchar **lines = g_strsplit(sdp, "\r\n", 256);
    if (lines == NULL) {
        return;
    }
    for (gchar **line = lines; *line; line++) {
        if (strstr(*line, "candidate")) {
            gchar **parts = g_strsplit(*line, "a=", 2);
            if (parts) {
                if (parts[1]) {
                    send_candidate(mqtt, client_id, parts[1]);
                }
                g_strfreev(parts);
            }
        }
    }
    g_strfreev(lines);
}
