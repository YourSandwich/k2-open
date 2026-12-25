/* The live picture for the local network: as webrtc_video.cpp, but it is a web server itself, on port 8000, and asks no other service.
 * After libpeer's examples/video_on_demand/main.c of 2022-05-07 (MIT, see LICENSE.libpeer); webrtc_local 1.1.8.0, 0x14830-0x16b7c. */
#include "index_html.h" /* its text lies first in the read-only data */

#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <signal.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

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

#include <iostream>

#define CAMERA_STATION 100
#define TOPIC_PICTURE 10000
#define SEND_ERRORS_MAX 600

static const char *states[] = {"disconnected", "gathering", "checking", "connected", "completed", "closed"};
static uint16_t station_id = 100;
static SignalingOption signaling_option = {SIGNALING_PROTOCOL_HTTP, "0.0.0.0", "webrtc_local", 8000, NULL};
static GMainLoop *gloop;
static PcManager manager;

PcManager *get_pc_manager(void)
{
    return &manager;
}

static void new_client_id(char *text, int size)
{
    static int count;
    snprintf(text, size, "%d", count++);
}

static unsigned long timestamp;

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
    LOG(INFO, 84, "Start %s\n", __func__);
    if (station_id == 500) {
        station_id = 101;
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
    LOG(INFO, 112, "[pc:%p for %s]End of send video thread\n", pc, pc->client_id ? pc->client_id : "NULL");
    pc->unknown3c = 0;
    pc->state = states[5];
    LOG(INFO, 116, "End of send video thread\n");
    pthread_exit(NULL);
}

static void on_iceconnectionstatechange(IceConnectionState state, void *data)
{
    PeerConnection *pc = (PeerConnection *)data;
    if (state <= FAILED) {
        pc->state = states[state];
        pc->connected_time = time(NULL);
    }
    LOG(INFO, 127, "ice state from:%s", pc->client_id);
    if (state == FAILED) {
        LOG(INFO, 129, "Disconnect with browser... Stop streaming");
        pc->sending = 0;
        pthread_mutex_lock(&get_pc_manager()->websockets->token_lock);
        pthread_cond_signal(&get_pc_manager()->websockets->token_ready);
        pthread_mutex_unlock(&get_pc_manager()->websockets->token_lock);
    }
    if (state == CONNECTING) {
        LOG(INFO, 138, "CONNECTING!!!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == CONNECTED) {
        LOG(INFO, 142, "CONNECTED!!!!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == READY) {
        LOG(INFO, 146, "READY!!!!!!!!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == DISCONNECTED) {
        LOG(INFO, 150, "DISCONNECTED!!!!!!!!!!!!!!!!!!\n");
    }
    if (state == GATHERING) {
        LOG(INFO, 154, "GATHERING!!!!!!!!!!!!!!!!!!!!!\n");
    }
}

static void on_icecandidate(char *sdp, void *data)
{
    PeerConnection *pc = (PeerConnection *)data;
    signaling_send_answer_to_call(manager.websockets, pc, sdp);
    LOG(INFO, 162, "answer: %s\n", sdp);
}

static void on_connected(void *data)
{
    PeerConnection *pc = (PeerConnection *)data;
    LOG(INFO, 176, "[pc:%p for %s]\r\n", pc, pc->client_id ? pc->client_id : "NULL");
    g_mutex_lock(&pc->mutex);
    if (pc->sending == 0) {
        pc->sending = 1;
        pthread_create(&pc->thread, NULL, send_h264_thread, pc);
    }
    g_mutex_unlock(&pc->mutex);
}

static void on_call_event(SignalingEvent signaling_event, char *msg, void *)
{
    LOG(INFO, 187, "event: %d, data: %s\n", signaling_event, msg);
    if (signaling_event == SIGNALING_EVENT_GET_OFFER) {
        char client_id[16] = {0};
        new_client_id(client_id, sizeof(client_id));
        PeerConnection *pc = peer_connection_create(get_pc_manager()->gloop);
        if (pc == NULL) {
            LOG(ERROR, 194, "no pc for %s\r\n", client_id);
            return;
        }
        pc->client_id = strdup(client_id);
        LOG(INFO, 198, "new pc from: %s\n", client_id);
        g_mutex_lock(&pc->mutex);
        pc->sending = 0;
        if (manager.websockets->option.protocol == SIGNALING_PROTOCOL_HTTP) {
            session_description_set_newline(pc->sdp, "\\r\\n");
        }
        peer_connection_set_remote_description(pc, msg);
        MediaStream *media_stream = media_stream_new();
        media_stream_add_track(media_stream, CODEC_H264);
        peer_connection_add_stream(pc, media_stream);
        peer_connection_onicecandidate(pc, (void *)on_icecandidate, pc);
        peer_connection_oniceconnectionstatechange(pc, (void *)on_iceconnectionstatechange, pc);
        peer_connection_on_connected(pc, (void *)on_connected, pc);
        peer_connection_create_answer(pc);
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-extra-args" /* stock names the client, but its text has no place for it */
        LOG(INFO, 216, "now wait \n", client_id);
#pragma GCC diagnostic pop
        g_mutex_unlock(&pc->mutex);
    }
    LOG(INFO, 220, "event: %d end\n", signaling_event);
}

/* Every 3 s, and when a client is gone: removes the connections that are closed or cannot send. */
static void *recycle_connections(void *)
{
    pthread_detach(pthread_self());
    while (1) {
        struct timespec until;
        clock_gettime(CLOCK_REALTIME, &until);
        until.tv_sec += 3;
        pthread_mutex_lock(&manager.websockets->token_lock);
        __attribute__((unused)) int result = pthread_cond_timedwait(&manager.websockets->token_ready, &manager.websockets->token_lock, &until);
        pthread_mutex_unlock(&manager.websockets->token_lock);
        if (ring_is_empty(&get_pc_manager()->connections)) {
            continue;
        }
        PeerConnection *pc = NULL;
        PeerConnection *next = NULL;
        g_mutex_lock(&get_pc_manager()->mutex);
        RING_EACH_OF_TAKING(pc, next, &get_pc_manager()->connections, node)
        {
            if (strcmp(pc->state, "closed") == 0 || pc->send_errors > SEND_ERRORS_MAX) {
                LOG(INFO, 243, "bad pc recycle[pc:%p]:from:[%s] nice_agent_err:%d\n", pc, pc->client_id, pc->send_errors);
                g_mutex_unlock(&get_pc_manager()->mutex);
                destroy_connection(pc);
                g_mutex_lock(&get_pc_manager()->mutex);
            }
        }
        g_mutex_unlock(&get_pc_manager()->mutex);
    }
}

static void *signaling_http(void *)
{
    pthread_t thread;
    pthread_detach(pthread_self());
    manager.websockets = signaling_create(signaling_option);
    if (manager.websockets == NULL) {
        LOG(ERROR, 264, "Create signaling service failed\n");
        return NULL;
    }
    pthread_create(&thread, NULL, recycle_connections, NULL);
    signaling_on_call_event(manager.websockets, (void *)on_call_event, NULL);
    signaling_dispatch(manager.websockets);
    return NULL;
}

static int start_service(GMainLoop *loop)
{
    pthread_t thread;
    ring_clear(&manager.connections);
    manager.gloop = loop;
    pthread_create(&thread, NULL, signaling_http, loop);
    LOG(INFO, 281, "http thread pid:0x%x\n", (unsigned int)thread);
    return 0;
}

static void signal_handler(int number)
{
    LOG(INFO, 287, "Get signal: %s\n", strsignal(number));
    CrLogClose();
    exit(1);
}

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;
    CrLogOpen("/mnt/UDISK/creality/userdata/log/", "webrtc_local");
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    signal(SIGSEGV, signal_handler);
    signal(SIGABRT, signal_handler);
    gloop = g_main_loop_new(NULL, FALSE);
    start_service(gloop);
    g_main_loop_run(gloop);
    CrLogClose();
    return 0;
}

static void stop_connection(PeerConnection *pc)
{
    if (pc == NULL) {
        return;
    }
    pc->sending = 0;
    g_mutex_lock(&pc->mutex);
    pc->unknown3d = 0;
    if (pc->connected_time == 0) {
        pc->connected_time = time(NULL);
    }
    if (pc->state) {
        pc->state = g_ice_close_state_;
    }
    g_mutex_unlock(&pc->mutex);
}

void destroy_connection(PeerConnection *pc)
{
    LOG(INFO, 334, "destory pc[%p] from:%s\r\n", pc, pc->client_id);
    g_mutex_lock(&pc->mutex);
    ring_take_marked(&pc->node);
    g_mutex_unlock(&pc->mutex);
    LOG(INFO, 340, "destory pc [%p] thread:%d\r\n", pc, (int)pc->thread);
    if (pc->thread) {
        pc->sending = 0;
        pthread_join(pc->thread, NULL);
        pc->thread = 0;
    }
    stop_connection(pc);
    g_mutex_lock(&get_pc_manager()->mutex);
    peer_connection_destroy(pc);
    g_mutex_unlock(&get_pc_manager()->mutex);
    LOG(INFO, 355, "peer_connection_destroy end\r\n");
    return;
}

/* true when no other client is left; nothing calls it */
bool close_connections(const char *client_id)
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
