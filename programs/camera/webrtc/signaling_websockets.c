/* The signalling of the live picture through Creality's cloud: a thread keeps one websocket open and starts it anew when it closes. After
 * libpeer's signaling_http.c and libwebsockets' minimal client; webrtc 1.1.8.0, 0x20c34-0x23da8. GPLv3. */
#include <pthread.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <cJSON.h>
#include <libwebsockets.h>

#include "client_ring.h"
#include "log.h"
#include "peer_connection.h"
#include "signaling.h"
#include "signaling_services.h"

#define CONFIG_FILE "/mnt/UDISK/creality/userdata/config/system_config.json"
#define VERSION_FILE "/mnt/UDISK/creality/userdata/config/system_version.json"
#define RECEIVED_SIZE 15360

typedef struct Service {
    long long unknown0;
    int unknown8;
    const char *host;
    int port;
    struct lws_context *context;
    SignalingWebsockets *owner;
    char unknown1c[44];
} Service;

struct SignalingWebsockets {
    SignalingObserver *observer;
    char path[128];
    Service *service;
    char *answer;
    const char *index_html;
};

void get_version(void);
void take_text(SignalingObserver *observer, const char *text, int length);
SignalingMessage *make_message(const char *text);
void queue_message(PeerConnection *pc, SignalingMessage *message);
int callback(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len);

static int clients = 1;
const char *join_format = "                {\"action\":\"join\",\"to\":\"server\",\"clientCtx\":{\"device_brand\":\"creality\",\"os_version\":\"linux\","
                                 "\"platform_type\":10,\"app_version\":\"%s\",\"sn\":\"%s\",\"model\":\"%s\"},\"token\":{\"jwtToken\":\"%s\"}}";

static const struct lws_protocols protocols[] = {
    {"spam-rx-tx", callback, 4096, 4096, 0, NULL, 0},
    {NULL, NULL, 0, 0, 0, NULL, 0},
};
const uint16_t ports[] = {80, 443, 443, 443, 443, 4020}; /* a copy of the one in webrtc_video.cpp, nobody reads it */

static int ice_state;
static char *device_sn;
static char *device_model;
static int interrupted;
static char version[16];
static Service *service;
static unsigned int received;
static SignalingWebsockets *signaling;
static time_t pushed;
static char buffer[RECEIVED_SIZE];

int set_ice_server(const char *urls, const cJSON *username, const cJSON *credential)
{
    int port = 0;
    NiceRelayType type = NICE_RELAY_TYPE_TURN_TCP;
    const char *user = username->valuestring;
    const char *password = credential->valuestring;
    if (cJSON_IsString(username) && strchr(username->valuestring, ':')) {
        time(NULL);
        get_pc_manager()->websockets->ice_server_until = atoi(username->valuestring);
    }
    if (strstr(urls, "turn:")) {
        char *host = (char *)urls + 5;
        char *rest = strchr(host, ':');
        get_pc_manager()->websockets->has_ice_server = 1;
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
        peer_connection_set_ice_server(host, port, user, password, type);
        LOG(DEBUG, 99, "###iceServer %s portNum:%d relayType:%d\n", host, port, type);
    }
    return 0;
}

static int connect_client(void)
{
    struct lws_client_connect_info info;
    get_version();
    memset(&info, 0, sizeof(info));
    info.context = service->context;
    info.port = service->port;
    info.address = service->host;
    info.path = service->owner->path;
    info.host = info.address;
    info.origin = info.address;
    info.ssl_connection = info.port == 443 ? LCCSCF_USE_SSL | LCCSCF_ALLOW_EXPIRED | LCCSCF_ALLOW_INSECURE : 0;
    info.protocol = "lws-minimal";
    info.local_protocol_name = "lws-minimal";
    get_pc_manager()->websockets->joined = 0;
    get_pc_manager()->websockets->active_at = time(NULL);
    LOG(DEBUG, 135, "%s: connection %s:%d -> %s\n", __func__, info.address, info.port, info.path);
    if (lws_client_connect_via_info(&info) == NULL) {
        LOG(DEBUG, 137, "lws_client_connect_via_info 0 \r\n");
        return 1;
    }
    LOG(DEBUG, 141, "lws_client_connect_via_info 1 \r\n");
    return 0;
}

/* Nothing calls it. */
void write_file(const char *path, const char *data, int length)
{
    FILE *file = fopen(path, "wb");
    if (file) {
        int written = fwrite(data, 1, length, file);
        LOG(INFO, 156, "writefile:%d,ret:%d\n", length, written);
        fclose(file);
    }
}

char *get_file(const char *path)
{
    char *text = NULL;
    if (path == NULL) {
        return NULL;
    }
    LOG(INFO, 164, "getfile:%s\n", path);
    FILE *file = fopen(path, "r");
    if (file == NULL) {
        return NULL;
    }
    fseek(file, 0, SEEK_END);
    int length = ftell(file);
    LOG(INFO, 170, "getfile len:%d\n", length);
    if (length > 0) {
        text = malloc(length + 1);
        if (text) {
            memset(text, 0, length + 1);
            fseek(file, 0, SEEK_SET);
            fread(text, length, 1, file);
        }
    }
    fclose(file);
    return text;
}

int GetRegisterInfoFromFile(void)
{
    if (device_sn && device_model) {
        return 0;
    }
    char *text = get_file(CONFIG_FILE);
    if (text == NULL) {
        LOG(ERROR, 197, "getfile error!");
        return -1;
    }
    cJSON *config = cJSON_Parse(text);
    free(text);
    if (config == NULL) {
        LOG(ERROR, 206, "cJSON_Parse error!");
        return -1;
    }
    cJSON *info = cJSON_GetObjectItem(config, "device_info");
    if (info && cJSON_IsObject(info)) {
        cJSON *sn = cJSON_GetObjectItem(info, "device_sn");
        cJSON *mac = cJSON_GetObjectItem(info, "device_mac");
        cJSON *model = cJSON_GetObjectItem(info, "model_str");
        if (sn && mac && model && cJSON_IsString(sn) && cJSON_IsString(mac) && cJSON_IsString(model)) {
            device_sn = malloc(strlen(sn->valuestring) + 1);
            memset(device_sn, 0, strlen(sn->valuestring) + 1);
            memcpy(device_sn, sn->valuestring, strlen(sn->valuestring));
            device_model = malloc(strlen(model->valuestring) + 1);
            memset(device_model, 0, strlen(model->valuestring) + 1);
            memcpy(device_model, model->valuestring, strlen(model->valuestring));
            LOG(INFO, 226, "device sn = %s", sn->valuestring);
            LOG(INFO, 227, "device mac = %s", mac->valuestring);
            LOG(INFO, 228, "device model = %s\n", model->valuestring);
            cJSON_Delete(config);
            return 0;
        }
    }
    LOG(ERROR, 233, "GetRegisterInfoFromFile error!");
    cJSON_Delete(config);
    return -1;
}

static void update_ice_state(int event)
{
    LOG(DEBUG, 240, "update_icesig:%d for %d\r\n", event, ice_state);
    switch (ice_state) {
        case 1:
            ice_state = 2;
            break;
        case 2:
            if (event == 4) {
                ice_state = 6;
            } else if (event == 3) {
                ice_state = 4;
            }
            break;
        case 3:
            break;
        case 4:
            ice_state = 5;
            break;
        case 5:
        case 6:
            ice_state = 7;
            break;
        case 7:
            ice_state = 0;
            break;
    }
}

static void send_messages(struct lws *wsi);
static void push_state(struct lws *wsi);

int callback(struct lws *wsi, enum lws_callback_reasons reason, void *user, void *in, size_t len)
{
    switch (reason) {
        case LWS_CALLBACK_PROTOCOL_INIT:
            clients = 1;
            break;
        case LWS_CALLBACK_CLIENT_CONNECTION_ERROR:
            LOG(INFO, 305, "CLIENT_CONNECTION_ERROR: %s\n", in ? (char *)in : "(null)");
            interrupted = 1;
            break;
        case LWS_CALLBACK_CLIENT_ESTABLISHED:
            lws_callback_on_writable(wsi);
            ice_state = 1;
            get_pc_manager()->websockets->active_at = time(NULL);
            LOG(DEBUG, 317, "established connection, wsi = %p\n", wsi);
            break;
        case LWS_CALLBACK_CLIENT_CLOSED:
            LOG(INFO, 321, "%s: CLOSED\n", __func__);
            pthread_mutex_lock(&get_pc_manager()->websockets->token_lock);
            memset(get_pc_manager()->websockets->token, 0, sizeof(get_pc_manager()->websockets->token));
            pthread_mutex_unlock(&get_pc_manager()->websockets->token_lock);
            interrupted = 1;
            break;
        case LWS_CALLBACK_CLIENT_WRITEABLE:
            get_pc_manager()->websockets->active_at = time(NULL);
            if (!get_pc_manager()->websockets->joined) {
                char join[768];
                int length;
                GetRegisterInfoFromFile();
                if (get_pc_manager()->websockets->token[0]) {
                    length = snprintf(join, sizeof(join), join_format, version, device_sn ? device_sn : "", device_model ? device_model : "",
                                      get_pc_manager()->websockets->token);
                } else {
                    length = snprintf(join, sizeof(join), join_format, version, device_sn ? device_sn : "", device_model ? device_model : "", "");
                }
                get_pc_manager()->websockets->token_changed = 0;
                LOG(DEBUG, 340, "lws_write %s \n", join);
                length -= LWS_PRE;
                int written = lws_write(wsi, (unsigned char *)join + LWS_PRE, length, LWS_WRITE_TEXT);
                LOG(DEBUG, 343, "lws_write %d/%d done\n", written, length);
                update_ice_state(ice_state);
            } else if (get_pc_manager()->websockets->joined) {
                send_messages(wsi);
                push_state(wsi);
            }
            lws_set_timer_usecs(wsi, 1000000);
            break;
        case LWS_CALLBACK_CLIENT_RECEIVE:
            if (len == 0) {
                break;
            }
            ((char *)in)[len] = '\0';
            LOG(DEBUG, 382, "len:%ld RX: %s\n", (long)len, (char *)in);
            take_text(signaling->observer, in, len);
            if (strstr(in, "join")) {
                lws_callback_on_writable(wsi);
            }
            if (strstr(in, "offer")) {
                lws_callback_on_writable(wsi);
            }
            if (strstr(in, "peers")) {
                lws_callback_on_writable(wsi);
            }
            if (strstr(in, "answer")) {
                lws_callback_on_writable(wsi);
            }
            lws_callback_on_writable(wsi);
            break;
        case LWS_CALLBACK_TIMER:
            lws_callback_on_writable(wsi);
            break;
        case LWS_CALLBACK_WS_PEER_INITIATED_CLOSE:
            LOG(INFO, 405, "server initiated connection close: len = %lu, in = %s\n", (unsigned long)len, (char *)in);
            return 0;
        default:
            break;
    }
    return lws_callback_http_dummy(wsi, reason, user, in, len);
}

/* Nothing calls it. */
int get_session_count(void)
{
    int count = 0;
    PeerConnection *pc, *next;
    g_mutex_lock(&get_pc_manager()->mutex);
    RING_EACH_OF_TAKING(pc, next, &get_pc_manager()->connections, node) {
        if (pc->client_id && pc->connected_time > 0) {
            count++;
        }
    }
    g_mutex_unlock(&get_pc_manager()->mutex);
    LOG(DEBUG, 434, "getsessioncount %d\r\n", count);
    return count;
}

static int log_line(int level, const char *line)
{
    (void)level;
    LOG(DEBUG, 439, "##web::%s", line);
    return 0;
}

void *keep_connected(void *data)
{
    Service *service = data;
    unsigned long tries = 0;
    struct lws_context_creation_info info;
    pthread_detach(pthread_self());
    GetRegisterInfoFromFile();
    srandom(time(NULL));
    lws_set_log_level(LLL_ERR | LLL_WARN | LLL_NOTICE | LLL_INFO | LLL_USER, (void *)log_line);
    memset(&info, 0, sizeof(info));
    info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
    info.port = CONTEXT_PORT_NO_LISTEN;
    info.protocols = protocols;
    if (service->context == NULL) {
        LOG(ERROR, 465, "lws init failed\n");
        return NULL;
    }
    LOG(DEBUG, 471, "signaling_ws_thd start : %d\r\n", interrupted);
    while (1) {
        if (interrupted) {
            struct timespec now;
            struct timespec until;
            clock_gettime(CLOCK_MONOTONIC, &now);
            until.tv_sec = now.tv_sec + 15;
            until.tv_nsec = now.tv_nsec;
            pthread_mutex_lock(&get_pc_manager()->websockets->token_lock);
            pthread_cond_timedwait(&get_pc_manager()->websockets->token_ready, &get_pc_manager()->websockets->token_lock, &until);
            pthread_mutex_unlock(&get_pc_manager()->websockets->token_lock);
            if (get_pc_manager()->websockets->token[0] && interrupted) {
                LOG(DEBUG, 485, "##try to reconnect %lu \r\n", ++tries);
                interrupted = connect_client();
            }
        } else {
            int n = lws_service(service->context, 0);
            if (n < 0) {
                LOG(ERROR, 494, "##OOOO -- exiting service loop. n = %d, interrupted = %d\n", n, interrupted);
                break;
            }
        }
    }
    lws_context_destroy(service->context);
    return NULL;
}

int start_service(Service *service)
{
    pthread_t thread;
    pthread_condattr_t clock;
    pthread_condattr_setclock(&clock, CLOCK_MONOTONIC);
    pthread_cond_init(&get_pc_manager()->websockets->token_ready, &clock);
    pthread_condattr_destroy(&clock);
    pthread_mutex_init(&get_pc_manager()->websockets->token_lock, NULL);
    interrupted = 1;
    pthread_create(&thread, NULL, keep_connected, service);
    return 0;
}

void get_version(void)
{
    if (version[0]) {
        return;
    }
    char *text = get_file(VERSION_FILE);
    if (text == NULL) {
        LOG(ERROR, 525, "getfile error!");
        return;
    }
    cJSON *config = cJSON_Parse(text);
    free(text);
    if (config == NULL) {
        LOG(ERROR, 534, "cJSON_Parse error!");
        return;
    }
    cJSON *item = cJSON_GetObjectItem(config, "sys_version");
    if (item && cJSON_IsString(item)) {
        memset(version, 0, sizeof(version));
        memcpy(version, item->valuestring, strlen(item->valuestring) < sizeof(version) - 1 ? strlen(item->valuestring) : sizeof(version) - 1);
        LOG(INFO, 544, "get_ver_info :%s", version);
    }
    cJSON_Delete(config);
}

Service *create_service(const char *host, int port)
{
    Service *made = malloc(sizeof(Service));
    if (made == NULL) {
        lwsl_err("ws_serv malloc failed\n");
        return NULL;
    }
    get_version();
    made->unknown0 = 0;
    made->host = host;
    made->port = port;
    struct lws_context_creation_info info;
    memset(&info, 0, sizeof(info));
    info.options = LWS_SERVER_OPTION_DO_SSL_GLOBAL_INIT;
    info.port = CONTEXT_PORT_NO_LISTEN;
    info.protocols = protocols;
    info.fd_limit_per_thread = 1 + clients + 1;
    struct lws_context *context = lws_create_context(&info);
    if (context == NULL) {
        lwsl_err("lws init failed\n");
        free(made);
        return NULL;
    }
    made->context = context;
    return made;
}

void signaling_websockets_send_answer(SignalingWebsockets *websockets, PeerConnection *pc, const char *sdp)
{
    (void)websockets;
    cJSON *message = cJSON_CreateObject();
    cJSON_AddStringToObject(message, "action", "ice_msg");
    cJSON_AddStringToObject(message, "to", pc->client_id);
    cJSON *data = cJSON_CreateObject();
    cJSON *sdp_message = cJSON_CreateObject();
    cJSON_AddStringToObject(sdp_message, "type", "answer");
    cJSON_AddStringToObject(data, "type", "answer");
    cJSON_AddStringToObject(data, "sdp", sdp);
    cJSON_AddItemToObject(sdp_message, "data", data);
    cJSON_AddItemToObject(message, "sdpMessage", sdp_message);
    char *text = cJSON_Print(message);
    LOG(DEBUG, 603, "generate answer,and candidate:\n");
    cJSON_Delete(message);
    queue_message(pc, make_message(text));
    free(text);
    pc->unknown30 = 6;
    if (pc->sdp == NULL || pc->sdp->content[0] == '\0') {
        return;
    }
    gchar **lines = g_strsplit(pc->sdp->content, "\r\n", 256);
    if (lines == NULL) {
        return;
    }
    for (gchar **line = lines; *line; line++) {
        if (strstr(*line, "candidate")) {
            gchar **parts = g_strsplit(*line, "a=", 2);
            if (parts) {
                message = cJSON_CreateObject();
                cJSON_AddStringToObject(message, "action", "ice_msg");
                cJSON_AddStringToObject(message, "to", pc->client_id);
                sdp_message = cJSON_CreateObject();
                cJSON_AddStringToObject(sdp_message, "type", "candidate");
                data = cJSON_CreateObject();
                cJSON_AddStringToObject(data, "candidate", parts[1]);
                cJSON_AddNumberToObject(data, "sdpMLineIndex", 0);
                cJSON_AddStringToObject(data, "sdpMid", "0");
                cJSON_AddItemToObject(sdp_message, "data", data);
                cJSON_AddItemToObject(message, "sdpMessage", sdp_message);
                text = cJSON_Print(message);
                cJSON_Delete(message);
                if (text) {
                    LOG(DEBUG, 644, "%s\n", parts[1]);
                    queue_message(pc, make_message(text));
                    free(text);
                }
                g_strfreev(parts);
            }
        }
    }
    g_strfreev(lines);
}

/* False when a candidate without text ended it: the message is deleted then. */
static bool take_message(cJSON *message)
{
    char client_id[128];
    cJSON *item = cJSON_GetObjectItem(message, "action");
    const char *action;
    if (item == NULL || !cJSON_IsString(item) || (action = item->valuestring) == NULL) {
        return true;
    }
    cJSON *code = cJSON_GetObjectItem(message, "code");
    if (code == NULL || !cJSON_IsNumber(code) || code->valueint != 0) {
        return true;
    }
    cJSON *from = cJSON_GetObjectItem(message, "from");
    if (from == NULL || !cJSON_IsString(from) || from->valuestring == NULL) {
        return true;
    }
    strcpy(client_id, from->valuestring);
    if (strcmp(action, "join") == 0) {
        update_ice_state(1);
        get_pc_manager()->websockets->joined_at = time(NULL);
        get_pc_manager()->websockets->joined = 1;
        LOG(DEBUG, 722, "join ack\r\n");
    }
    if (strcmp(action, "push_online") == 0) {
        update_ice_state(1);
        get_pc_manager()->websockets->joined = 1;
        LOG(DEBUG, 729, "join success\r\n");
        cJSON *servers = cJSON_GetObjectItem(message, "iceServers");
        if (servers && cJSON_IsArray(servers)) {
            int count = cJSON_GetArraySize(servers);
            LOG(DEBUG, 735, "ObjArr Len: %d\n", count);
            cJSON *server = cJSON_GetArrayItem(servers, 0);
            if (server) {
                const char *urls = cJSON_GetObjectItem(server, "urls")->valuestring;
                cJSON *username = cJSON_GetObjectItem(server, "username");
                cJSON *credential = cJSON_GetObjectItem(server, "credential");
                LOG(DEBUG, 746, "urls:%s username:%s credential:%s\n", urls, username->valuestring, credential->valuestring);
                set_ice_server(urls, username, credential);
            }
        }
    } else if (strcmp(action, "ice_msg") == 0) {
        cJSON *sdp_message = cJSON_GetObjectItem(message, "sdpMessage");
        if (sdp_message == NULL || !cJSON_IsObject(sdp_message)) {
            return true;
        }
        cJSON *kind = cJSON_GetObjectItem(sdp_message, "type");
        const char *type;
        if (kind == NULL || !cJSON_IsString(kind) || (type = kind->valuestring) == NULL) {
            return true;
        }
        cJSON *data = cJSON_GetObjectItem(sdp_message, "data");
        if (data == NULL || !cJSON_IsObject(data)) {
            return true;
        }
        if (strcmp(type, "offer") == 0) {
            cJSON *servers = cJSON_GetObjectItem(message, "iceServers");
            if (servers && cJSON_IsArray(servers)) {
                int count = cJSON_GetArraySize(servers);
                LOG(DEBUG, 767, "ObjArr Len: %d\n", count);
                cJSON *server = cJSON_GetArrayItem(servers, 0);
                if (server) {
                    const char *urls = cJSON_GetObjectItem(server, "urls")->valuestring;
                    cJSON *username = cJSON_GetObjectItem(server, "username");
                    cJSON *credential = cJSON_GetObjectItem(server, "credential");
                    LOG(DEBUG, 778, "urls:%s username:%s credential:%s\n", urls, username->valuestring, credential->valuestring);
                    set_ice_server(urls, username, credential);
                }
            }
            cJSON *sdp = cJSON_GetObjectItem(data, "sdp");
            if (sdp && cJSON_IsString(sdp)) {
                signaling_observer_notify_event(signaling->observer, SIGNALING_EVENT_GET_OFFER, client_id, sdp->valuestring);
            }
        } else if (strcmp(type, "candidate") == 0) {
            cJSON *candidate = cJSON_GetObjectItem(data, "candidate");
            if (candidate && cJSON_IsString(candidate)) {
                if (candidate->valuestring[0] == '\0') {
                    cJSON_Delete(message);
                    return false;
                }
                signaling_observer_notify_event(signaling->observer, SIGNALING_EVENT_GET_CANDIDATE, client_id, candidate->valuestring);
            }
        }
    }
    return true;
}

/* Takes the messages out of what came, several or a part of one. */
void take_text(SignalingObserver *observer, const char *text, int length)
{
    const char *end = NULL;
    int kept = 0;
    (void)observer;
    while (1) {
        int left;
        cJSON *message = cJSON_ParseWithOpts(text, &end, 0);
        if (message == NULL) {
            if (kept) {
                break;
            }
            left = received + length;
            if ((size_t)left >= sizeof(buffer)) {
                LOG(ERROR, 687, "too big no space cur[%u] for cur_len: %d flush all\r\n", received, length);
                received = 0;
                break;
            }
            memcpy(buffer + received, text, length);
            buffer[left] = '\0';
            received = 0;
            text = buffer;
            kept = 1;
        } else {
            if (!take_message(message)) {
                return;
            }
            cJSON_Delete(message);
            left = 0;
            if (end) {
                left = length - (end - text);
                for (text = end; left; text++, left--) {
                    if (*text != '\n' && *text != '\r' && *text != ' ') {
                        break;
                    }
                }
            }
            if (left == 0) {
                received = 0;
                return;
            }
        }
        length = left;
    }
    if (length) {
        if (received + length >= sizeof(buffer)) {
            LOG(ERROR, 838, "2 too big no space cur[%u] for cur_len: %d flush all\r\n", received, length);
            received = 0;
            return;
        }
        received += length;
        buffer[received] = '\0';
        if (text != buffer) {
            memcpy(buffer + received, text, length);
        }
    }
}

SignalingWebsockets *signaling_websockets_create(const char *host, int port, const char *call, const char *index_html,
                                                 SignalingObserver *observer)
{
    LOG(DEBUG, 853, "signaling_wsocket_create %s:%d\r\n", host, port);
    SignalingWebsockets *websockets = malloc(sizeof(SignalingWebsockets));
    if (websockets == NULL) {
        return NULL;
    }
    snprintf(websockets->path, sizeof(websockets->path), "/api/cxy/ws/webrtc/signal/push/%s", call);
    websockets->index_html = index_html;
    websockets->answer = NULL;
    websockets->service = create_service(host, port);
    if (websockets->service == NULL) {
        return NULL;
    }
    websockets->service->owner = websockets;
    websockets->observer = observer;
    service = websockets->service;
    signaling = websockets;
    return websockets;
}

void signaling_websockets_destroy(SignalingWebsockets *websockets)
{
    if (websockets == NULL) {
        return;
    }
    LOG(DEBUG, 879, "signaling_wsocket_destroy\r\n");
    if (websockets->service) {
        free(websockets->service);
    }
    if (websockets->answer) {
        free(websockets->answer);
    }
    free(websockets);
    if (device_model) {
        free(device_model);
        device_model = NULL;
    }
    if (device_sn) {
        free(device_sn);
        device_sn = NULL;
    }
}

void signaling_websockets_dispatch(SignalingWebsockets *websockets)
{
    start_service(websockets->service);
}

void signaling_websockets_shutdown(SignalingWebsockets *websockets)
{
    (void)websockets;
}

SignalingMessage *make_message(const char *text)
{
    int size = strlen(text) + 1;
    if (size == 1) {
        return NULL;
    }
    SignalingMessage *message = malloc(sizeof(SignalingMessage));
    if (message == NULL) {
        LOG(ERROR, 921, "Allocate memory for ice send buffer failed!\n");
        return NULL;
    }
    message->size = size;
    message->text = malloc(LWS_PRE + size);
    if (message->text == NULL) {
        LOG(ERROR, 928, "Allocate memory %d for p_send->buf failed!\n", size);
        free(message);
        return NULL;
    }
    strncpy(message->text + LWS_PRE, text, size);
    return message;
}

void signaling_message_free(SignalingMessage *message)
{
    ring_take_marked(&message->node);
    if (message->text) {
        free(message->text);
    }
    free(message);
}

void queue_message(PeerConnection *pc, SignalingMessage *message)
{
    if (message == NULL) {
        return;
    }
    g_mutex_lock(&pc->mutex);
    ring_put_last(&message->node, &pc->messages);
    g_mutex_unlock(&pc->mutex);
}

static void send_messages(struct lws *wsi)
{
    PeerConnection *pc;
    g_mutex_lock(&get_pc_manager()->mutex);
    RING_EACH_OF(pc, &get_pc_manager()->connections, node) {
        g_mutex_lock(&pc->mutex);
        while (!ring_is_empty(&pc->messages) & (pc->messages.next != NULL)) {
            SignalingMessage *message = RING_RECORD_OF(pc->messages.next, SignalingMessage, node);
            if (message->text == NULL || message->size == 0) {
                LOG(ERROR, 979, "###no msg \r\n");
                signaling_message_free(message);
                break;
            }
            int written = lws_write(wsi, (unsigned char *)message->text + LWS_PRE, message->size - 1, LWS_WRITE_TEXT);
            if (written == -1) {
                LOG(ERROR, 987, "lws connection may be lost \r\n");
                break;
            }
            if ((size_t)written == message->size - 1) {
                signaling_message_free(message);
            } else {
                LOG(ERROR, 995, "[pc:%p %s] fail to send %d\r\n", pc, pc->client_id, written);
            }
        }
        g_mutex_unlock(&pc->mutex);
    }
    g_mutex_unlock(&get_pc_manager()->mutex);
}

/* Tells the cloud every 30 s which clients are connected; closes the connections that failed. */
static void push_state(struct lws *wsi)
{
    time_t now = time(NULL);
    if (now - pushed > 30 || now < pushed) {
        pushed = now;
    } else {
        return;
    }
    if (ring_is_empty(&get_pc_manager()->connections)) {
        return;
    }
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
            if (((strcmp(pc->state, "failed") == 0 || strcmp(pc->state, "closed") == 0) && time(NULL) - pc->connected_time >= 120) ||
                pc->send_errors > 600) {
                LOG(DEBUG, 1070, "bad pc recycle[pc:%p]:from:[%s] nice_agent_err:%d\n", pc, pc->client_id, pc->send_errors);
                g_mutex_unlock(&get_pc_manager()->mutex);
                destroy_connection(pc);
                g_mutex_lock(&get_pc_manager()->mutex);
            } else {
                cJSON *one = cJSON_CreateObject();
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
        int length = 0;
        char *text = cJSON_Print(message);
        if (text) {
            length = strlen(text);
            char *longer = realloc(text, length + LWS_PRE);
            if (longer == NULL) {
                free(text);
                cJSON_Delete(message);
                return;
            }
            text = longer;
            memmove(text + LWS_PRE, text, length);
            LOG(DEBUG, 1101, "push_state:%s\n", text + LWS_PRE);
        }
        int written = lws_write(wsi, (unsigned char *)text + LWS_PRE, length, LWS_WRITE_TEXT);
        free(text);
        if (written == -1) {
            LOG(ERROR, 1108, "lws connection may be lost \r\n");
            return;
        }
        if (length == written) {
            LOG(DEBUG, 1112, " ok send\r\n");
        }
    }
    cJSON_Delete(message);
}
