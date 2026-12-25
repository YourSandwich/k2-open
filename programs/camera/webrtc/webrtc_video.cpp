/* The live picture of the printer's page: hands the pictures of cam_app to each browser that asks for them. After libpeer's
 * examples/video_on_demand/main.c of 2022-05-07 (MIT, see LICENSE.libpeer); webrtc 1.1.8.0, 0x14ab4-0x17c78. */
#include "index_html.h" /* its text lies first in the read-only data */

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <fcntl.h>
#include <signal.h>
#include <sys/epoll.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

#include <errno.h>

#include <cJSON.h>

extern "C" {
#include "h264_packetizer.h"
#include "h264_parser.h"
#include "peer_connection.h"
#include "signaling.h"
#include "signaling_services.h"
}
#include "client_ring.h"
#include "deliveryStation.h" /* behind the rings: the first exception table is theirs in stock */
#include "log.h"
#include "stock_data.h"

#include <iostream>

#define COMMAND_FIFO "/tmp/uvc_fifo"
#define CAMERA_STATION 100
#define TOPIC_PICTURE 10000

char DEVICE_NAME[128]; /* the first argument */
char ENV_NUM[16];      /* the second: which of the hosts */
GMainLoop *g_gloop;

static const char *states[] = {"disconnected", "gathering", "checking", "connected", "completed", "closed"};
static const char *hosts[] = {SIGNALING_HOST_0, SIGNALING_HOST_1, SIGNALING_HOST_2,
                              SIGNALING_HOST_3, SIGNALING_HOST_3, SIGNALING_HOST_4};
static const uint16_t ports[] = {80, 443, 443, 443, 443, 4020};
static uint16_t station_id = 500;
static PcManager manager;
static unsigned long timestamp;

PcManager *get_pc_manager(void)
{
    return &manager;
}

static long long get_time_us(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return now.tv_sec * 1000000 + now.tv_usec;
}

/* Nothing calls it. */
int h264_is_start_code(const uint8_t *data, unsigned int size)
{
    unsigned int i = 0;
    int zeros = 0;
    for (; i < size; i++) {
        if (data[i] == 0) {
            zeros++;
        } else if (data[i] == 1) {
            if (zeros > 2) {
                return 1;
            }
            return 0;
        } else {
            return 0;
        }
    }
    return 0;
}

void *send_h264_thread(void *data)
{
    PeerConnection *pc = (PeerConnection *)data;
    H264Packetizer *h264_packetizer = h264_packetizer_create(pc);
    long long now = 0;
    long long last = 0;
    __attribute__((unused)) int unused = 0;
    H264Frame *h264_frame = NULL;
    LOG(INFO, 114, "Start %s\n", __func__);
    if (station_id == 1000) {
        station_id = 501;
    } else {
        station_id++;
    }
    auto station = std::make_shared<deliveryStation>(
        station_id, [&](unsigned int topic, const char *picture, int length, const std::shared_ptr<replyChannel> &) {
            if (topic == TOPIC_PICTURE && pc->sending) {
                h264_frame = h264_frame_new((uint8_t *)picture, length);
                if (h264_frame == NULL) {
                    return;
                }
                now = get_time_us();
                timestamp += now - last;
                h264_packetizer_send(h264_packetizer, h264_frame->buf, h264_frame->size, timestamp);
                h264_frame_free(h264_frame);
                last = get_time_us();
            }
        });
    station->subscribe(CAMERA_STATION, TOPIC_PICTURE, 0);
    while (pc->sending) {
        usleep(10000);
    }
    station->destroy();
    station.reset();
    if (h264_packetizer) {
        h264_packetizer_destroy(h264_packetizer);
    }
    LOG(INFO, 142, "[pc:%p for %s]End of send video thread\n", pc, pc->client_id ? pc->client_id : "NULL");
    pc->unknown3c = 0;
    pc->state = states[5];
    LOG(INFO, 146, "End of send video thread\n");
    pthread_exit(NULL);
}

static void on_iceconnectionstatechange(IceConnectionState state, void *data)
{
    PeerConnection *pc = (PeerConnection *)data;
    if (state <= FAILED) {
        pc->state = states[state];
        pc->connected_time = time(NULL);
    }
    if (state == FAILED) {
        LOG(INFO, 160, "Disconnect with browser... Stop streaming");
    }
    if (state == CONNECTING) {
        LOG(INFO, 165, "CONNECTING!!!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == CONNECTED) {
        LOG(INFO, 169, "CONNECTED!!!!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == READY) {
        LOG(INFO, 173, "READY!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == DISCONNECTED) {
        LOG(INFO, 177, "DISCONNECTED!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == GATHERING) {
        LOG(INFO, 181, "GATHERING!!!!!!!!!!!!!!!!!!!!!\n");
    }
}

static void on_icecandidate(char *sdp, void *data)
{
    PeerConnection *pc = (PeerConnection *)data;
    if (pc == NULL) {
        return;
    }
    if (pc->protocol == SIGNALING_PROTOCOL_WEBSOCKETS) {
        signaling_send_answer_to_call(manager.websockets, pc, sdp);
    } else {
        signaling_send_answer_to_call(manager.mqtt, pc, sdp);
    }
}

static void on_connected(void *data)
{
    PeerConnection *pc = (PeerConnection *)data;
    LOG(INFO, 207, "[pc:%p for %s]\r\n", pc, pc->client_id ? pc->client_id : "NULL");
    if (pc->state && strcmp(pc->state, "closed") == 0) {
        return;
    }
    g_mutex_lock(&pc->mutex);
    if (pc->sending == 0) {
        pc->sending = 1;
        pthread_create(&pc->thread, NULL, send_h264_thread, pc);
    }
    g_mutex_unlock(&pc->mutex);
}

static bool close_connections(const char *client_id);

static void on_call_event(SignalingEvent signaling_event, char *msg, char *client_id, SignalingProtocol protocol)
{
    PeerConnection *pc = NULL;
    MediaStream *media_stream;
    if (peer_connection_get(&pc, client_id)) {
        LOG(ERROR, 222, "######no pc for %s\r\n", client_id ? client_id : "null");
        return;
    }
    if (signaling_event == SIGNALING_EVENT_GET_OFFER) {
        if (pc->state && strcmp(pc->state, "new") != 0) {
            close_connections(client_id);
            if (peer_connection_get(&pc, client_id)) {
                LOG(ERROR, 231, "####22##no pc for %s\r\n", client_id ? client_id : "null");
                return;
            }
        }
        pc->protocol = protocol;
        g_mutex_lock(&pc->mutex);
        pc->unknown30 = 4;
        pc->sending = 0;
        peer_connection_set_remote_description(pc, msg);
        media_stream = media_stream_new();
        media_stream_add_track(media_stream, CODEC_H264);
        if (strstr(msg, "a=group:BUNDLE 0 1")) {
            media_stream_add_track(media_stream, CODEC_PCMA);
        }
        peer_connection_add_stream(pc, media_stream);
        peer_connection_onicecandidate(pc, (void *)on_icecandidate, pc);
        peer_connection_oniceconnectionstatechange(pc, (void *)on_iceconnectionstatechange, pc);
        peer_connection_on_connected(pc, (void *)on_connected, pc);
        peer_connection_create_answer(pc);
        g_mutex_unlock(&pc->mutex);
    } else if (signaling_event == SIGNALING_EVENT_GET_CANDIDATE) {
        g_mutex_lock(&pc->mutex);
        peer_connection_add_ice_candidate(pc, msg);
        g_mutex_unlock(&pc->mutex);
    }
}

void on_call_event_mqtt(SignalingEvent signaling_event, char *msg, void *client_id)
{
    on_call_event(signaling_event, msg, (char *)client_id, SIGNALING_PROTOCOL_MQTT);
}

void on_call_event_websocket(SignalingEvent signaling_event, char *msg, void *client_id)
{
    on_call_event(signaling_event, msg, (char *)client_id, SIGNALING_PROTOCOL_WEBSOCKETS);
}

void *signaling_mqtt(void *loop)
{
    SignalingOption signaling_option = {SIGNALING_PROTOCOL_MQTT, "", "", 443, index_html};
    pthread_detach(pthread_self());
    memcpy(signaling_option.call, DEVICE_NAME, strlen(DEVICE_NAME));
    memcpy(signaling_option.host, hosts[atoi(ENV_NUM)], strlen(hosts[atoi(ENV_NUM)]));
    signaling_option.port = ports[atoi(ENV_NUM)];
    manager.mqtt = signaling_create(signaling_option);
    g_gloop = (GMainLoop *)loop;
    if (manager.mqtt == NULL) {
        LOG(ERROR, 289, "Create signaling service failed\n");
        return NULL;
    }
    signaling_on_call_event(manager.mqtt, (void *)on_call_event_mqtt, NULL);
    signaling_dispatch(manager.mqtt);
    return NULL;
}

void *signaling_websockets(void *loop)
{
    SignalingOption signaling_option = {SIGNALING_PROTOCOL_WEBSOCKETS, "", "", 443, index_html};
    pthread_detach(pthread_self());
    memcpy(signaling_option.call, DEVICE_NAME, strlen(DEVICE_NAME));
    memcpy(signaling_option.host, hosts[atoi(ENV_NUM)], strlen(hosts[atoi(ENV_NUM)]));
    signaling_option.port = ports[atoi(ENV_NUM)];
    manager.websockets = signaling_create(signaling_option);
    g_gloop = (GMainLoop *)loop;
    if (manager.websockets == NULL) {
        LOG(ERROR, 311, "Create signaling service failed\n");
        return NULL;
    }
    signaling_on_call_event(manager.websockets, (void *)on_call_event_websocket, NULL);
    signaling_dispatch(manager.websockets);
    return NULL;
}

static int start_services(GMainLoop *loop)
{
    pthread_t thread;
    ring_clear(&manager.connections);
    manager.gloop = loop;
    pthread_create(&thread, NULL, signaling_mqtt, loop);
    pthread_create(&thread, NULL, signaling_websockets, loop);
    pthread_create(&thread, NULL, pc_management, &manager);
    return 0;
}

static void signal_handler(int number)
{
    LOG(INFO, 334, "Get signal: %s\n", strsignal(number));
    CrLogClose();
    exit(1);
}

static void start_command_thread(void);

int main(int argc, char *argv[])
{
    CrLogOpen("/mnt/UDISK/creality/userdata/log/", "webrtc");
    if (argc == 3) {
        memcpy(DEVICE_NAME, argv[1], strlen(argv[1]));
        memcpy(ENV_NUM, argv[2], strlen(argv[2]));
    } else {
        LOG(ERROR, 347, "input params error!\n");
        return -1;
    }
    signal(SIGTERM, signal_handler);
    signal(SIGSEGV, signal_handler);
    signal(SIGABRT, signal_handler);
    start_command_thread();
    GMainLoop *loop = g_main_loop_new(NULL, FALSE);
    start_services(loop);
    g_main_loop_run(loop);
    CrLogClose();
    return 0;
}

static void stop_connection(PeerConnection *pc)
{
    SignalingMessage *message = NULL;
    SignalingMessage *next = NULL;
    if (pc == NULL) {
        return;
    }
    pc->sending = 0;
    g_mutex_lock(&pc->mutex);
    pc->unknown3d = 0;
    if (pc->connected_time == 0) {
        pc->connected_time = time(NULL);
    }
    RING_EACH_OF_TAKING(message, next, &pc->messages, node)
    {
        signaling_message_free(message);
    }
    if (pc->state) {
        pc->state = g_ice_close_state_;
    }
    g_mutex_unlock(&pc->mutex);
}

/* Nothing calls it. */
void destroy_connection(PeerConnection *pc)
{
    LOG(DEBUG, 392, "destory pc[%p] from:%s\r\n", pc, pc->client_id);
    g_mutex_lock(&pc->mutex);
    ring_take_marked(&pc->node);
    g_mutex_unlock(&pc->mutex);
    LOG(DEBUG, 396, "destory pc [%p] thread:%d\r\n", pc, (int)pc->thread);
    if (pc->thread) {
        pc->sending = 0;
        pthread_join(pc->thread, NULL);
        pc->thread = 0;
    }
    LOG(DEBUG, 403, "pc[%p] from:%s\r\n", pc, pc->client_id);
    stop_connection(pc);
    LOG(DEBUG, 405, "peer_connection_destroy :%d\r\n", pc->sending);
    g_mutex_lock(&get_pc_manager()->mutex);
    peer_connection_destroy(pc);
    g_mutex_unlock(&get_pc_manager()->mutex);
    LOG(DEBUG, 409, "peer_connection_destroy end:%d\r\n", pc->sending);
    return;
}

/* true when no other client is left */
static bool close_connections(const char *client_id)
{
    bool is_last = true;
    PeerConnection *pc = NULL;
    PeerConnection *next = NULL;
    if (!ring_is_empty(&get_pc_manager()->connections)) {
        g_mutex_lock(&get_pc_manager()->mutex);
        RING_EACH_OF_TAKING(pc, next, &get_pc_manager()->connections, node)
        {
            if (pc->client_id) {
                if (strcmp(pc->client_id, client_id) == 0) {
                    stop_connection(pc);
                } else {
                    is_last = false;
                }
            }
        }
        g_mutex_unlock(&get_pc_manager()->mutex);
    }
    return is_last;
}

/* {"params": {"livestream": 1, "token": ...}} or {"params": {"livestream": 0, "pullclient": ...}} */
static void handle_livestream(const char *text)
{
    cJSON *root = NULL;
    cJSON *livestream = NULL;
    cJSON *token = NULL;
    cJSON *client = NULL;
    LOG(DEBUG, 443, "[%s]\r\n", text);
    if (manager.websockets == NULL) {
        return;
    }
    root = cJSON_Parse(text);
    if (root != NULL) {
        cJSON *params = NULL;
        if ((params = cJSON_GetObjectItem(root, "params")) && cJSON_IsObject(params) &&
            (livestream = cJSON_GetObjectItem(params, "livestream")) && cJSON_IsNumber(livestream)) {
            if (livestream->valueint == 1 && (token = cJSON_GetObjectItem(params, "token")) && cJSON_IsString(token)) {
                if (*token->valuestring != 0) {
                    if (strcmp(get_pc_manager()->websockets->token, token->valuestring) != 0) {
                        get_pc_manager()->websockets->token_changed = 1;
                        LOG(INFO, 464, "got jwtToken:%s\r\n", get_pc_manager()->websockets->token);
                        pthread_mutex_lock(&get_pc_manager()->websockets->token_lock);
                        strncpy(get_pc_manager()->websockets->token, token->valuestring,
                                sizeof(get_pc_manager()->websockets->token));
                        pthread_cond_signal(&get_pc_manager()->websockets->token_ready);
                        pthread_mutex_unlock(&get_pc_manager()->websockets->token_lock);
                        LOG(INFO, 471, "set jwtToken:%s\r\n", get_pc_manager()->websockets->token);
                    }
                }
            } else if (livestream->valueint == 0 && (client = cJSON_GetObjectItem(params, "pullclient")) &&
                       cJSON_IsString(client)) {
                LOG(INFO, 477, "close session:%s\r\n", client->valuestring);
                if (close_connections(client->valuestring)) {
                    LOG(INFO, 480, "set jwtToken null\r\n");
                    pthread_mutex_lock(&get_pc_manager()->websockets->token_lock);
                    memset(get_pc_manager()->websockets->token, 0, sizeof(get_pc_manager()->websockets->token));
                    pthread_mutex_unlock(&get_pc_manager()->websockets->token_lock);
                    signaling_shutdown(get_pc_manager()->websockets);
                    LOG(INFO, 485, "set jwtToken null end\r\n");
                }
            }
        }
        cJSON_Delete(root);
    }
}

static int parse_command(char *line)
{
    char value;
    struct {
        const char *name;
        char *value;
        int type;
    } commands[] = {{"webRtc=", &value, 255}};
    for (unsigned int i = 0; i < sizeof(commands) / sizeof(commands[0]); i++) {
        char *found;
        if ((found = strstr(line, commands[i].name)) != NULL) {
            if (commands[i].type == 255) {
                handle_livestream(found + strlen(commands[i].name));
            }
            return 0;
        }
    }
    return -1;
}

static void handle_command(char *line)
{
    if (parse_command(line) == -1) {
    }
}

void *_com_process(void *)
{
    pthread_detach(pthread_self());
    if (access(COMMAND_FIFO, F_OK) != 0) {
        int result = mkfifo(COMMAND_FIFO, 0644);
        if (result < 0) {
            LOG(ERROR, 554, "mkfifo %s failed!\n", COMMAND_FIFO);
        }
    }
    int fifo = open(COMMAND_FIFO, O_RDWR);
    if (fifo < 0) {
        LOG(ERROR, 560, "error:can't open a fifo.\n");
        return NULL;
    }
    int epoll = epoll_create(2);
    struct epoll_event event;
    struct epoll_event events[1000];
    event.data.fd = fifo;
    event.events = EPOLLIN;
    epoll_ctl(epoll, EPOLL_CTL_ADD, fifo, &event);
    while (1) {
        int count = epoll_wait(epoll, events, 20, 500);
        if (count > 0) {
            for (int i = 0; i < count; i++) {
                if (events[i].events & EPOLLIN) {
                    char text[1024];
                    memset(text, 0, sizeof(text));
                    int length = read(fifo, text, sizeof(text));
                    if (length > 0) {
                        text[length] = 0;
                        LOG(DEBUG, 587, "read:%s\n", text);
                        for (char *line = strtok(text, "\n"); line; line = strtok(NULL, "\n")) {
                            handle_command(line);
                        }
                    }
                }
            }
        } else {
            continue;
        }
    }
}

static void start_command_thread(void)
{
    pthread_t thread;
    if (pthread_create(&thread, NULL, _com_process, NULL) != 0) {
        LOG(ERROR, 609, "pthread_create %s", strerror(errno));
    }
}
