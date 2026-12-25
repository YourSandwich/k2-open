/* The twelve calls that Creality's wifi-server makes into Allwinner's closed libwifimg-v2.0.so, written for any Linux whose
 * wpa_supplicant is already running (k2-wifi.service): they go to its control socket. The address comes from the system's own
 * DHCP client. One connection carries orders, a second one the events, which a thread hands to the callback. GPLv3. */
#define _GNU_SOURCE
#include "wifimg.h"

#include <arpa/inet.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <wpa_ctrl.h>

enum { WIFI_SECURITY_WPA3 = 5 };
enum { EVENT_DISCONNECTED = 0, EVENT_NOT_FOUND = 4, EVENT_WRONG_PASSWORD = 5, EVENT_CONNECTED = 14, EVENT_HAS_ADDRESS = 19 };
enum { SCAN_SECONDS = 10, CONNECT_SECONDS = 40, MISSES_MAX = 3, REPLY_SIZE = 16384 };
enum { NAME_SIZE = 4 * (SSID_SIZE - 1) + 1 }; /* a network's name as wpa_supplicant writes it, with \x00 at worst */

static pthread_mutex_t orders = PTHREAD_MUTEX_INITIALIZER;
static struct wpa_ctrl *control;

static pthread_mutex_t eventLock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t eventCame;       /* on the clock that nobody sets: the first connection brings the right time */
static int scans;                      /* finished so far */
static enum { OUT, FAILED, IN } trial; /* how the running connection ends */
static int misses;                     /* scans that did not find its network */
static void (*callback)(wifi_msg_t *msg);
static void *callbackArgument;

static const char *SocketPath(void)
{
    const char *path = getenv("K2_WPA_SOCKET");
    return path != NULL ? path : "/run/wpa_supplicant/wlan0";
}

/* The reply to an order as text, "" when there is none. */
static bool Order(const char *order, char *reply, size_t size)
{
    size_t len = size - 1;
    pthread_mutex_lock(&orders);
    if (control == NULL) {
        control = wpa_ctrl_open(SocketPath());
    }
    bool isDone = control != NULL && wpa_ctrl_request(control, order, strlen(order), reply, &len, NULL) == 0;
    if (control != NULL && !isDone) { /* a new wpa_supplicant has a new socket */
        wpa_ctrl_close(control);
        control = NULL;
    }
    pthread_mutex_unlock(&orders);
    reply[isDone ? len : 0] = 0;
    return isDone;
}

static bool Done(const char *order)
{
    char reply[64];
    return Order(order, reply, sizeof(reply)) && strncmp(reply, "OK", 2) == 0;
}

/* The rest of the line that begins with key= in a reply of STATUS or SIGNAL_POLL. */
static bool Value(const char *reply, const char *key, char *value, size_t size)
{
    size_t len = strlen(key);
    for (const char *line = reply; line != NULL; line = strchr(line, '\n')) {
        line += *line == '\n';
        if (strncmp(line, key, len) == 0 && line[len] == '=') {
            snprintf(value, size, "%.*s", (int)strcspn(line + len + 1, "\n"), line + len + 1);
            return true;
        }
    }
    value[0] = 0;
    return false;
}

/* wpa_supplicant writes a name's bytes as \xNN, \" and the like. */
static void Unescape(const char *text, char *name, size_t size)
{
    size_t len = 0;
    while (*text != 0 && len + 1 < size) {
        char byte = *text++;
        if (byte == '\\' && *text != 0) {
            char kind = *text++;
            unsigned int value;
            if (kind == 'x' && sscanf(text, "%2x", &value) == 1) {
                byte = (char)value;
                text += strspn(text, "0123456789abcdefABCDEF") > 1 ? 2 : 1;
            } else {
                byte = kind == 'n' ? '\n' : kind == 'r' ? '\r' : kind == 't' ? '\t' : kind == 'e' ? '\033' : kind;
            }
        }
        name[len++] = byte;
    }
    name[len] = 0;
}

/* The next field of a line of fields between tabs, "" behind the last. */
static const char *Field(char **line)
{
    const char *field = strsep(line, "\t");
    return field != NULL ? field : "";
}

static void ReadBssid(const char *text, uint8_t *bssid)
{
    unsigned int part[6];
    if (sscanf(text, "%2x:%2x:%2x:%2x:%2x:%2x", &part[0], &part[1], &part[2], &part[3], &part[4], &part[5]) == 6) {
        for (int i = 0; i < 6; i++) {
            bssid[i] = (uint8_t)part[i];
        }
    }
}

static bool HasAddress(void)
{
    char reply[REPLY_SIZE], state[32], address[32];
    return Order("STATUS", reply, sizeof(reply)) && Value(reply, "wpa_state", state, sizeof(state)) &&
           strcmp(state, "COMPLETED") == 0 && Value(reply, "ip_address", address, sizeof(address));
}

static void Tell(unsigned int event)
{
    wifi_msg_t msg = {.id = WIFI_MSG_STATION_EVENT, .value = event, .arg = callbackArgument};
    if (callback != NULL) {
        callback(&msg);
    }
}

static void End(int how)
{
    pthread_mutex_lock(&eventLock);
    trial = how;
    misses = 0;
    pthread_cond_broadcast(&eventCame);
    pthread_mutex_unlock(&eventLock);
}

static void *EventThread(void *unused)
{
    bool isWaiting = false; /* connected, but without an address */
    while (1) {
        struct wpa_ctrl *events = wpa_ctrl_open(SocketPath());
        if (events == NULL || wpa_ctrl_attach(events) != 0) {
            if (events != NULL) {
                wpa_ctrl_close(events);
            }
            sleep(1);
            continue;
        }
        int pending;
        int quiet = 0;
        while (1) {
            struct timespec pause = {.tv_nsec = 200000000};
            while ((pending = wpa_ctrl_pending(events)) == 0) {
                if (isWaiting && HasAddress()) {
                    isWaiting = false;
                    Tell(EVENT_HAS_ADDRESS);
                    End(IN);
                }
                if (++quiet == 5 * 30) { /* is it still there after 30 s? its end is not an event */
                    char pong[8];
                    size_t len = sizeof(pong);
                    if (wpa_ctrl_request(events, "PING", 4, pong, &len, NULL) != 0) {
                        break;
                    }
                    quiet = 0;
                }
                nanosleep(&pause, NULL);
            }
            char event[4096];
            size_t len = sizeof(event) - 1;
            if (pending <= 0 || wpa_ctrl_recv(events, event, &len) != 0) {
                break;
            }
            event[len] = 0;
            quiet = 0;
            if (strstr(event, WPA_EVENT_SCAN_RESULTS) != NULL) {
                pthread_mutex_lock(&eventLock);
                scans++;
                pthread_cond_broadcast(&eventCame);
                pthread_mutex_unlock(&eventLock);
            } else if (strstr(event, WPA_EVENT_CONNECTED) != NULL) {
                isWaiting = true;
                Tell(EVENT_CONNECTED);
            } else if (strstr(event, WPA_EVENT_DISCONNECTED) != NULL) {
                isWaiting = false;
                Tell(EVENT_DISCONNECTED);
            } else if (strstr(event, WPA_EVENT_NETWORK_NOT_FOUND) != NULL) {
                Tell(EVENT_NOT_FOUND);
                pthread_mutex_lock(&eventLock);
                bool isGone = ++misses == MISSES_MAX;
                pthread_mutex_unlock(&eventLock);
                if (isGone) {
                    End(FAILED);
                }
            } else if (strstr(event, WPA_EVENT_TEMP_DISABLED) != NULL && strstr(event, "reason=WRONG_KEY") != NULL) {
                Tell(EVENT_WRONG_PASSWORD);
                End(FAILED);
            }
        }
        wpa_ctrl_detach(events);
        wpa_ctrl_close(events);
    }
    return unused;
}

static struct timespec In(int seconds)
{
    struct timespec end;
    clock_gettime(CLOCK_MONOTONIC, &end);
    end.tv_sec += seconds;
    return end;
}

int wifimanager_init(void)
{
    static pthread_t thread;
    static bool isRunning;
    if (!isRunning) {
        pthread_condattr_t clock;
        pthread_condattr_init(&clock);
        pthread_condattr_setclock(&clock, CLOCK_MONOTONIC);
        pthread_cond_init(&eventCame, &clock);
        pthread_condattr_destroy(&clock);
        isRunning = pthread_create(&thread, NULL, EventThread, NULL) == 0;
    }
    return isRunning ? 0 : -1;
}

int wifi_on(int mode)
{
    char reply[64];
    return mode == WIFI_MODE_STATION && Order("PING", reply, sizeof(reply)) ? 0 : -1;
}

int wifi_register_msg_cb(void (*function)(wifi_msg_t *msg), void *arg)
{
    callbackArgument = arg;
    callback = function;
    return 0;
}

int wifi_get_wmg_state(wifi_wmg_state_t *state)
{
    memset(state, 0, sizeof(*state));
    state->modes = 1;
    state->station = HasAddress() ? WIFI_STATION_HAS_ADDRESS : 0;
    return 0;
}

int wifi_get_scan_results(wifi_scan_result_t *results, uint32_t *count, uint32_t max)
{
    struct timespec end = In(SCAN_SECONDS);
    pthread_mutex_lock(&eventLock);
    int before = scans;
    pthread_mutex_unlock(&eventLock);
    char reply[REPLY_SIZE];
    if (!Order("SCAN", reply, sizeof(reply)) || (strncmp(reply, "OK", 2) != 0 && strncmp(reply, "FAIL-BUSY", 9) != 0)) {
        return -1; /* busy: a scan is running already, and its end will do */
    }
    int late = 0;
    pthread_mutex_lock(&eventLock);
    while (scans == before && late == 0) {
        late = pthread_cond_timedwait(&eventCame, &eventLock, &end);
    }
    pthread_mutex_unlock(&eventLock);
    if (late != 0 || !Order("SCAN_RESULTS", reply, sizeof(reply))) {
        return -1;
    }
    *count = 0;
    char *rest = reply, *line;
    strsep(&rest, "\n"); /* the headings */
    while ((line = strsep(&rest, "\n")) != NULL && *count < max) {
        const char *bssid = strsep(&line, "\t"), *frequency = Field(&line), *signal = Field(&line), *flags = Field(&line);
        if (line == NULL) {
            continue;
        }
        wifi_scan_result_t *result = &results[(*count)++];
        memset(result, 0, sizeof(*result));
        ReadBssid(bssid, result->bssid);
        Unescape(line, result->ssid, sizeof(result->ssid));
        result->frequency = (uint32_t)atoi(frequency);
        result->signal = abs(atoi(signal)); /* wifi-server writes the minus itself */
        result->security = strstr(flags, "PSK") != NULL ? WIFI_SECURITY_WPA2 : strstr(flags, "SAE") != NULL ? WIFI_SECURITY_WPA3 : WIFI_SECURITY_NONE;
        if (strstr(flags, "WEP") != NULL || strstr(flags, "EAP") != NULL) {
            result->security = WIFI_SECURITY_WPA2; /* shown as closed; neither kind can be joined with a password alone */
        }
    }
    return 0;
}

/* Goes to one network, waits until it has an address, and lets the saved ones be tried again. */
static int Select(const char *id)
{
    char order[64];
    struct timespec end = In(CONNECT_SECONDS);
    End(OUT);
    snprintf(order, sizeof(order), "SELECT_NETWORK %s", id);
    int late = Done(order) ? 0 : -1;
    pthread_mutex_lock(&eventLock);
    while (trial == OUT && late == 0) {
        late = pthread_cond_timedwait(&eventCame, &eventLock, &end);
    }
    bool isIn = trial == IN;
    pthread_mutex_unlock(&eventLock);
    if (isIn) {
        Done("ENABLE_NETWORK all");
    }
    return isIn ? 0 : -1;
}

/* Takes the networks of this name out, all but one. */
static int Remove(const char *ssid, const char *kept)
{
    char reply[REPLY_SIZE], order[64], *rest = reply, *line;
    if (!Order("LIST_NETWORKS", reply, sizeof(reply))) {
        return -1;
    }
    int removed = 0;
    strsep(&rest, "\n"); /* the headings */
    while ((line = strsep(&rest, "\n")) != NULL) {
        char name[SSID_SIZE];
        const char *id = strsep(&line, "\t");
        Unescape(Field(&line), name, sizeof(name));
        if (strcmp(name, ssid) == 0 && strcmp(id, kept) != 0) {
            snprintf(order, sizeof(order), "REMOVE_NETWORK %.11s", id);
            removed += Done(order);
        }
    }
    return removed;
}

static bool SetText(const char *id, const char *name, const char *text, char quote)
{
    char order[256];
    int len = snprintf(order, sizeof(order), "SET_NETWORK %s %s %.1s%s%.1s", id, name, &quote, text, &quote);
    return len > 0 && (size_t)len < sizeof(order) && Done(order);
}

int wifi_sta_connect(wifi_sta_connect_para_t *para)
{
    char id[16], hex[2 * SSID_SIZE] = "";
    size_t len = strlen(para->ssid);
    if (len == 0 || len >= SSID_SIZE || !Order("ADD_NETWORK", id, sizeof(id)) || strspn(id, "0123456789") == 0) {
        return -1;
    }
    id[strspn(id, "0123456789")] = 0;
    for (size_t i = 0; i < len; i++) {
        snprintf(hex + 2 * i, 3, "%02x", (unsigned char)para->ssid[i]);
    }
    bool isOpen = para->password == NULL, isWpa3 = para->security == WIFI_SECURITY_WPA3;
    bool isSet = SetText(id, "ssid", hex, 0) && SetText(id, "scan_ssid", "1", 0) && /* a hidden one answers to its name alone */
                 SetText(id, "key_mgmt", isOpen ? "NONE" : isWpa3 ? "SAE" : "WPA-PSK WPA-PSK-SHA256", 0) &&
                 (isOpen || (SetText(id, "psk", para->password, '"') && SetText(id, "ieee80211w", isWpa3 ? "2" : "1", 0)));
    int ret = isSet ? Select(id) : -1;
    if (ret == 0) {
        Remove(para->ssid, id);
        Done("SAVE_CONFIG");
    } else {
        char order[64];
        snprintf(order, sizeof(order), "REMOVE_NETWORK %s", id);
        Done(order);
        Done("ENABLE_NETWORK all");
    }
    return ret;
}

int wifi_sta_disconnect(void)
{
    return Done("DISCONNECT") ? 0 : -1;
}

int wifi_sta_auto_reconnect(bool isOn)
{
    return !isOn || Done("RECONNECT") ? 0 : -1; /* it goes on trying by itself until DISCONNECT */
}

int wifi_sta_reconnect(const char *id)
{
    if (id[0] == 0 || strspn(id, "0123456789") != strlen(id)) {
        return -1;
    }
    int ret = Select(id);
    if (ret != 0) {
        Done("ENABLE_NETWORK all");
    }
    return ret;
}

int wifi_sta_get_info(wifi_sta_info_t *info)
{
    char reply[REPLY_SIZE], value[NAME_SIZE];
    memset(info, 0, sizeof(*info));
    if (!Order("STATUS", reply, sizeof(reply)) || !Value(reply, "id", value, sizeof(value))) {
        return -1;
    }
    info->id = atoi(value);
    Value(reply, "freq", value, sizeof(value));
    info->frequency = atoi(value);
    Value(reply, "bssid", value, sizeof(value));
    ReadBssid(value, info->bssid);
    Value(reply, "address", value, sizeof(value));
    ReadBssid(value, info->mac);
    Value(reply, "ssid", value, sizeof(value));
    Unescape(value, info->ssid, sizeof(info->ssid));
    Value(reply, "key_mgmt", value, sizeof(value));
    info->security = strstr(value, "PSK") != NULL ? WIFI_SECURITY_WPA2 : strstr(value, "SAE") != NULL ? WIFI_SECURITY_WPA3 : WIFI_SECURITY_NONE;
    if (Value(reply, "ip_address", value, sizeof(value))) {
        inet_pton(AF_INET, value, info->ip);
    }
    if (Order("SIGNAL_POLL", reply, sizeof(reply)) && Value(reply, "RSSI", value, sizeof(value))) {
        info->signal = atoi(value);
    }
    return 0;
}

int wifi_sta_list_networks(wifi_sta_list_t *list)
{
    char reply[REPLY_SIZE], *rest = reply, *line;
    list->count = 0;
    if (!Order("LIST_NETWORKS", reply, sizeof(reply))) {
        return -1;
    }
    strsep(&rest, "\n"); /* the headings */
    while ((line = strsep(&rest, "\n")) != NULL) {
        const char *id = strsep(&line, "\t"), *name = Field(&line), *bssid = Field(&line), *flags = Field(&line);
        if (id[0] == 0) {
            continue;
        }
        if (list->count < list->size) {
            wifi_sta_node_t *node = &list->nodes[list->count];
            memset(node, 0, sizeof(*node));
            node->id = atoi(id);
            Unescape(name, node->ssid, sizeof(node->ssid));
            ReadBssid(bssid, node->bssid);
            snprintf(node->flags, sizeof(node->flags), "%s", flags);
        }
        list->count++;
    }
    return 0;
}

int wifi_sta_remove_networks(const char *ssid)
{
    return Remove(ssid, "") > 0 && Done("SAVE_CONFIG") ? 0 : -1;
}
