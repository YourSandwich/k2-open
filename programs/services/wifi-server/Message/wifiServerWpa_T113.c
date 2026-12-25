/* Message/wifiServerWpa_T113.c of stock 1.1.8.0's wifi-server: scans, joins and leaves Wi-Fi networks through
 * Allwinner's libwifimg-v2.0.so, which drives wpa_supplicant, and reports to master-server. GPLv3. */
#include "wifiServerWpa_T113.h"

#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "MsgFrame.h"
#include "ServerMessage.h"
#include "SystemServer.pb-c.h"
#include "logc.h"
#include "wifimg.h"

enum { MSG_SCAN_REPLY = 103, MSG_CONNECT_REPLY = 105, MSG_INFO = 109, MSG_DISCONNECT_REPLY = 111, MSG_REMOVE_REPLY = 113 };
enum { SCAN_MAX = 50, SAVED_MAX = 10 };
/* What master-server hears of the connection, and of an order to connect. */
enum { STATE_CONNECTING, STATE_CONNECTED, STATE_OFF, STATE_ONLINE };
enum { CONNECT_FAILED, CONNECT_DONE, CONNECT_RUNNING, CONNECT_WRONG_PASSWORD, CONNECT_NOT_FOUND = 5, CONNECT_REFUSED };
enum { USAGE_NEW, USAGE_SAVED, USAGE_CURRENT };
enum { TEXT_BSSID, TEXT_FREQUENCY, TEXT_SIGNAL, TEXT_FLAGS, TEXT_SSID, TEXTS };

typedef struct WifiState {
    int state;
    char ssid[SSID_SIZE];
    bool isNotFound; /* the saved network was not there */
    int attempts;    /* to find it by scanning */
    bool isOnline;
    bool isConnecting;
    bool isRefused; /* the running order has had its answer */
    int reply;
} WifiState;

typedef struct ScanText {
    char *data;
    unsigned char size;
} ScanText;

typedef struct ScanNetwork {
    int count; /* TEXTS */
    ScanText texts[TEXTS];
    int usage;
    int security;
} ScanNetwork;

typedef struct ScanList {
    size_t size;
    ScanNetwork **networks;
} ScanList;

WifiState wifiState;

static void ConnectReply(int result)
{
    logcImpl(1, "Message/wifiServerWpa_T113.c:61", "wifi connect response;  cur = %d, last = %d", result,
             wifiState.reply);
    if (wifiState.reply != result) {
        wifiState.reply = result;
        GeneralRes reply = GENERAL_RES__INIT;
        reply.result = result;
        unsigned char packed[MSG_FRAME_DATA] = {0};
        size_t len = general_res__pack(&reply, packed);
        MsgFrame frame;
        memset(&frame, 0, sizeof(frame));
        frame.mtype = 1;
        frame.origin = MSG_ORIGIN_WIFI_SERVER;
        frame.cmd = MSG_CONNECT_REPLY;
        frame.len = len;
        memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
        SendToManager(&frame, len + offsetof(MsgFrame, data));
    }
}

static int StationConnect(const char *ssid, const char *password, int security)
{
    if (security == -1) {
        security = WIFI_SECURITY_WPA2;
    }
    wifi_sta_connect_para_t para;
    memset(&para, 0, sizeof(para));
    para.ssid = ssid;
    para.password = password;
    para.security = security;
    int ret = wifi_sta_connect(&para);
    if (ret == 0) {
        logcImpl(1, "Message/wifiServerWpa_T113.c:85", "StationConnect success now sec : %d", security);
        return 0;
    } else {
        logcImpl(1, "Message/wifiServerWpa_T113.c:88", "StationConnect fail now sec : %d,ret : %d", security, ret);
    }
    return ret;
}

static int GetWifiStatus(void)
{
    wifi_wmg_state_t state;
    wifi_get_wmg_state(&state);
    if ((state.modes & 1) == 0) {
        return STATE_OFF;
    }
    logcImpl(1, "Message/wifiServerWpa_T113.c:112", "GetWifiStatus wifi state:%d", state.station);
    if (state.station != WIFI_STATION_HAS_ADDRESS) {
        return STATE_CONNECTING;
    }
    return !wifiState.isOnline ? STATE_CONNECTED : STATE_ONLINE;
}

static void UpdataDeviceWifiInfo(wifi_sta_info_t *info, int state)
{
    logcImpl(1, "Message/wifiServerWpa_T113.c:129", "#########UpdataDeviceWifiInfo state: %d", state);
    wifiState.state = state;
    NetworksInfo reply = NETWORKS_INFO__INIT;
    reply.has_status = 1;
    reply.status = state;
    char ip[32] = {0};
    if (state == STATE_CONNECTED || state == STATE_ONLINE) {
        snprintf(ip, sizeof(ip), "%d.%d.%d.%d", info->ip[0], info->ip[1], info->ip[2], info->ip[3]);
        logcImpl(1, "Message/wifiServerWpa_T113.c:138", "UpdataDeviceWifiInfo rssi = %d, ip = %s,ssid = [%s]",
                 info->signal, ip, info->ssid);
        reply.has_ip = 1;
        reply.ip.data = (uint8_t *)ip;
        reply.ip.len = sizeof(ip);
        reply.has_ssid = 1;
        reply.ssid.data = (uint8_t *)info->ssid;
        reply.ssid.len = sizeof(info->ssid);
        reply.has_signal = 1;
        reply.signal = info->signal;
        strcpy(wifiState.ssid, info->ssid);
    }
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = networks_info__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_WIFI_SERVER;
    frame.cmd = MSG_INFO;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
}

int UserConnectNetworks(const char *ssid, const char *password, int security)
{
    int ret = -1;
    if (ssid == NULL || ssid[0] == 0) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:168", "UserConnectNetworks invalid ssid");
        ConnectReply(CONNECT_FAILED);
        return -1;
    }
    wifi_sta_connect_para_t para;
    memset(&para, 0, sizeof(para));
    para.ssid = ssid;
    para.password = password;
    wifiState.state = STATE_CONNECTING;
    wifiState.isConnecting = true;
    wifiState.isRefused = false;
    ConnectReply(CONNECT_RUNNING);
    if (password == NULL) {
        para.security = WIFI_SECURITY_NONE;
        ret = wifi_sta_connect(&para);
    } else if (strlen(ssid) > 32 || strlen(password) < 8 || strlen(password) > 63) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:190", "The length of psk(%d) needs to be between 8 and %d\n",
                 strlen(password), 64);
        ret = -1;
    } else {
        ret = StationConnect(ssid, password, security);
    }
    if (ret == 0) {
        memset(wifiState.ssid, 0, sizeof(wifiState.ssid));
        memcpy(wifiState.ssid, ssid, strlen(ssid));
    } else {
        if (!wifiState.isRefused) {
            ConnectReply(CONNECT_FAILED);
        }
        wifiState.state = STATE_OFF;
        if (!wifiState.isRefused && strlen(wifiState.ssid) != 0) {
            UserConnectSavedNetworks(wifiState.ssid);
        }
    }
    wifiState.isConnecting = false;
    wifiState.isRefused = false;
    logcImpl(1, "Message/wifiServerWpa_T113.c:211", "UserConnectNetworks ret = %d", ret);
    return ret;
}

int UserDisconnectNetworks(void)
{
    GeneralRes reply = GENERAL_RES__INIT;
    reply.result = 1;
    wifi_sta_auto_reconnect(false);
    int ret = wifi_sta_disconnect();
    wifiState.state = STATE_OFF;
    if (ret != 0) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:228", "UserDisconnectNetworks fail");
        reply.result = 0;
        ret = -1;
    }
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = general_res__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_WIFI_SERVER;
    frame.cmd = MSG_DISCONNECT_REPLY;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
    return ret;
}

int UserRemoveNetworks(const char *ssid, size_t size)
{
    int ret = -1;
    logcImpl(1, "Message/wifiServerWpa_T113.c:251", "removing wifi ssid: %s", ssid);
    char *name = malloc(size + 1);
    if (name != NULL) {
        memset(name, 0, size + 1);
        memcpy(name, ssid, size);
        ret = wifi_sta_remove_networks(name);
        if (strcmp(name, wifiState.ssid) == 0) {
            memset(wifiState.ssid, 0, sizeof(wifiState.ssid));
        }
    }
    GeneralRes reply = GENERAL_RES__INIT;
    reply.result = ret == 0;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = general_res__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_WIFI_SERVER;
    frame.cmd = MSG_REMOVE_REPLY;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
    return ret;
}

int UserGetDeviceWifiInfo(void)
{
    int ret = -1;
    logcImpl(1, "Message/wifiServerWpa_T113.c:279", "User Get Device Wifi Info");
    wifi_sta_info_t info;
    memset(&info, 0, sizeof(info));
    int state = GetWifiStatus();
    if (state == STATE_CONNECTED || state == STATE_ONLINE) {
        ret = wifi_sta_get_info(&info);
    }
    UpdataDeviceWifiInfo(&info, state);
    return ret;
}

int WifiOpen(void)
{
    logcImpl(1, "Message/wifiServerWpa_T113.c:299", "opening wifi daemon......");
    return 0;
}

int WifiClose(void)
{
    logcImpl(1, "Message/wifiServerWpa_T113.c:310", "closing wifi daemon......");
    return 0;
}

int UserConnectSavedNetworks(const char *ssid)
{
    wifi_sta_node_t nodes[SAVED_MAX];
    memset(nodes, 0, sizeof(nodes));
    wifi_sta_list_t saved;
    saved.nodes = nodes;
    saved.size = SAVED_MAX;
    const wifi_sta_node_t *node = NULL;
    int ret = wifi_sta_list_networks(&saved);
    logcImpl(1, "Message/wifiServerWpa_T113.c:329", "UserConnectSavedNetworks name :%s\n", ssid);
    if (ret == 0) {
        int count = saved.count > saved.size ? saved.size : saved.count;
        if (count == 0) {
            logcImpl(1, "Message/wifiServerWpa_T113.c:333", "System has no entry save\n");
        }
        for (int i = 0; i < count; i++) {
            if (strcmp(ssid, nodes[i].ssid) == 0) {
                node = &nodes[i];
                break;
            }
        }
    }
    if (node != NULL) {
        logcImpl(1, "Message/wifiServerWpa_T113.c:339", "UserConnectSavedNetworks find flags : %s", node->flags);
        char id[10] = {0};
        snprintf(id, sizeof(id), "%d", node->id);
        logcImpl(1, "Message/wifiServerWpa_T113.c:349", "UserConnectSavedNetworks start reconnect: %s flags %s", id,
                 node->flags);
        if (strstr(node->flags, "CURRENT") == NULL) {
            wifiState.state = STATE_CONNECTING;
            ConnectReply(CONNECT_RUNNING);
            wifiState.isConnecting = true;
            ret = wifi_sta_reconnect(id);
        }
    } else {
        ConnectReply(CONNECT_FAILED);
    }
    wifiState.isConnecting = false;
    return ret;
}

static ScanNetwork **ReadResults(wifi_scan_result_t *results, size_t found, size_t *size)
{
    int count = found < SCAN_MAX ? found : SCAN_MAX;
    logcImpl(1, "Message/wifiServerWpa_T113.c:388", "get scan wifi num = %d", count);
    if (count == 0) {
        return NULL;
    }
    ScanNetwork **networks = malloc(count * sizeof(ScanNetwork *));
    if (networks == NULL) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:395", "no memory to allocate\n");
        return NULL;
    }
    for (int i = 0; i < count; i++) {
        networks[i] = malloc(sizeof(ScanNetwork));
        if (networks[i] == NULL) {
            logcImpl(3, "Message/wifiServerWpa_T113.c:405", "no memory to allocate\n");
            continue;
        }
        memset(networks[i], 0, sizeof(ScanNetwork));
        networks[i]->count = TEXTS;
        networks[i]->texts[TEXT_BSSID].size = 32;
        networks[i]->texts[TEXT_BSSID].data = malloc(32);
        memset(networks[i]->texts[TEXT_BSSID].data, 0, 32);
        snprintf(networks[i]->texts[TEXT_BSSID].data, 32, "%x:%x:%x:%x:%x:%x", results[i].bssid[0], results[i].bssid[1],
                 results[i].bssid[2], results[i].bssid[3], results[i].bssid[4], results[i].bssid[5]);
        networks[i]->texts[TEXT_FREQUENCY].size = 10;
        networks[i]->texts[TEXT_FREQUENCY].data = malloc(11);
        memset(networks[i]->texts[TEXT_FREQUENCY].data, 0, 11);
        snprintf(networks[i]->texts[TEXT_FREQUENCY].data, networks[i]->texts[TEXT_FREQUENCY].size, "%d",
                 results[i].frequency);
        networks[i]->texts[TEXT_SIGNAL].size = 10;
        networks[i]->texts[TEXT_SIGNAL].data = malloc(11);
        memset(networks[i]->texts[TEXT_SIGNAL].data, 0, 11);
        snprintf(networks[i]->texts[TEXT_SIGNAL].data, networks[i]->texts[TEXT_SIGNAL].size, "-%d", results[i].signal);
        networks[i]->texts[TEXT_FLAGS].size = 10;
        networks[i]->texts[TEXT_FLAGS].data = malloc(10);
        memset(networks[i]->texts[TEXT_FLAGS].data, 0, 10);
        if (results[i].security == WIFI_SECURITY_NONE) {
            memcpy(networks[i]->texts[TEXT_FLAGS].data, "[ESS]", strlen("[ESS]"));
        } else {
            memcpy(networks[i]->texts[TEXT_FLAGS].data, "none", strlen("none"));
        }
        networks[i]->security = results[i].security;
        networks[i]->texts[TEXT_SSID].size = strlen(results[i].ssid) + 1;
        networks[i]->texts[TEXT_SSID].data = malloc(networks[i]->texts[TEXT_SSID].size);
        memset(networks[i]->texts[TEXT_SSID].data, 0, networks[i]->texts[TEXT_SSID].size);
        memcpy(networks[i]->texts[TEXT_SSID].data, results[i].ssid, strlen(results[i].ssid));
        networks[i]->texts[TEXT_SSID].size = strlen(networks[i]->texts[TEXT_SSID].data) + 1;
    }
    *size = count;
    return networks;
}

static int FreeScanNetworks(ScanList *list)
{
    logcImpl(1, "Message/wifiServerWpa_T113.c:452", "Free Scan Networks Info\n");
    if (list->networks != NULL) {
        for (int i = 0; (size_t)i < list->size; i++) {
            for (int j = 0; j < list->networks[i]->count; j++) {
                free(list->networks[i]->texts[j].data);
                list->networks[i]->texts[j].data = NULL;
            }
            free(list->networks[i]);
            list->networks[i] = NULL;
        }
        free(list->networks);
        list->networks = NULL;
        list->size = 0;
    }
    return 0;
}

/* Leaves out hidden networks and keeps the strongest of those with the same name. */
static void DropDoubles(ScanList *list)
{
    size_t count = 0;
    ScanNetwork **kept = malloc(list->size * sizeof(ScanNetwork *));
    if (kept == NULL) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:486", "no memory to allocate\n");
        FreeScanNetworks(list);
        list->size = 0;
        list->networks = NULL;
        return;
    }
    for (int i = 0; (size_t)i < list->size; i++) {
        if (list->networks[i]->texts[TEXT_SSID].size == 1) {
            continue;
        }
        size_t j;
        for (j = 0; j < count; j++) {
            if (strcmp(kept[j]->texts[TEXT_SSID].data, list->networks[i]->texts[TEXT_SSID].data) == 0) {
                if (atoi(kept[j]->texts[TEXT_SIGNAL].data) < atoi(list->networks[i]->texts[TEXT_SIGNAL].data)) {
                    kept[j]->count = list->networks[i]->count;
                    kept[j]->security = list->networks[i]->security;
                    for (int k = 0; k < list->networks[i]->count; k++) {
                        kept[j]->texts[k].size = list->networks[i]->texts[k].size;
                        free(kept[j]->texts[k].data);
                        kept[j]->texts[k].data = malloc(list->networks[i]->texts[k].size + 1);
                        if (kept[j]->texts[k].data == NULL) {
                            logcImpl(3, "Message/wifiServerWpa_T113.c:515", "no memory to allocate\n");
                            continue;
                        }
                        memset(kept[j]->texts[k].data, 0, list->networks[i]->texts[k].size + 1);
                        memcpy(kept[j]->texts[k].data, list->networks[i]->texts[k].data, list->networks[i]->texts[k].size);
                    }
                }
                break;
            }
        }
        if (j >= count) {
            kept[count] = malloc(sizeof(ScanNetwork));
            if (kept[count] == NULL) {
                logcImpl(3, "Message/wifiServerWpa_T113.c:531", "no memory to allocate\n");
                continue;
            }
            memset(kept[count], 0, sizeof(ScanNetwork));
            kept[count]->security = list->networks[i]->security;
            kept[count]->count = list->networks[i]->count;
            for (int k = 0; k < list->networks[i]->count; k++) {
                kept[count]->texts[k].size = list->networks[i]->texts[k].size;
                kept[count]->texts[k].data = malloc(list->networks[i]->texts[k].size);
                if (kept[count]->texts[k].data == NULL) {
                    logcImpl(3, "Message/wifiServerWpa_T113.c:543", "no memory to allocate\n");
                    continue;
                }
                memset(kept[count]->texts[k].data, 0, list->networks[i]->texts[k].size);
                memcpy(kept[count]->texts[k].data, list->networks[i]->texts[k].data, list->networks[i]->texts[k].size);
            }
            count++;
        }
    }
    FreeScanNetworks(list);
    logcImpl(1, "Message/wifiServerWpa_T113.c:553", "Filter the remaining number after the SSID is empty %d", count);
    ScanNetwork **networks = malloc(count * sizeof(ScanNetwork *));
    if (networks == NULL) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:559", "no memory to allocate\n");
        free(kept);
        list->size = 0;
        list->networks = NULL;
        return;
    }
    for (size_t i = 0; i < count; i++) {
        networks[i] = kept[i];
    }
    free(kept);
    list->size = count;
    list->networks = networks;
    logcImpl(1, "Message/wifiServerWpa_T113.c:575", "Filter SSID is empty or the same name is completed");
}

static void SortBySignal(ScanList *list)
{
    for (int i = 0; (size_t)i < list->size - 1; i++) {
        for (int j = 0; (size_t)j < list->size - 1 - i; j++) {
            if (atoi(list->networks[j]->texts[TEXT_SIGNAL].data) < atoi(list->networks[j + 1]->texts[TEXT_SIGNAL].data)) {
                ScanNetwork *network = list->networks[j];
                list->networks[j] = list->networks[j + 1];
                list->networks[j + 1] = network;
            }
        }
    }
    logcImpl(1, "Message/wifiServerWpa_T113.c:603", "Sort by signal strength\n");
}

static void MarkSaved(ScanList *list)
{
    logcImpl(1, "Message/wifiServerWpa_T113.c:616", "Mark hotspots for saving passwords");
    wifi_sta_node_t nodes[SAVED_MAX];
    memset(nodes, 0, sizeof(nodes));
    wifi_sta_list_t saved;
    saved.nodes = nodes;
    saved.size = SAVED_MAX;
    if (wifi_sta_list_networks(&saved) != 0) {
        logcImpl(2, "Message/wifiServerWpa_T113.c:627", "wifi_shell: get wifi list network fail\n");
    }
    int count = saved.count > saved.size ? saved.size : saved.count;
    logcImpl(2, "Message/wifiServerWpa_T113.c:631", "wifi_sta_list_networks %d\n", count);
    for (int i = 0; (size_t)i < list->size; i++) {
        bool isFound = false;
        for (int j = 0; j < count; j++) {
            if (strcmp(list->networks[i]->texts[TEXT_SSID].data, nodes[j].ssid) == 0) {
                logcImpl(1, "Message/wifiServerWpa_T113.c:640", "network_info %d flags : %s\n", j, nodes[j].flags);
                if (strstr(nodes[j].flags, "CURRENT") != NULL) {
                    list->networks[i]->usage = USAGE_CURRENT;
                } else {
                    list->networks[i]->usage = USAGE_SAVED;
                }
                isFound = true;
                break;
            }
        }
        if (!isFound) {
            list->networks[i]->usage = USAGE_NEW;
        }
    }
}

/* The current network first, then the saved ones. */
static void SortByUsage(ScanList *list)
{
    int count = 0;
    ScanNetwork **sorted = malloc(list->size * sizeof(ScanNetwork *));
    if (sorted == NULL) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:658", "no memory to allocate\n");
        free(list->networks);
        list->networks = NULL;
        list->size = 0;
        return;
    }
    for (int i = 0; (size_t)i < list->size; i++) {
        if (list->networks[i]->usage == USAGE_CURRENT) {
            sorted[count++] = list->networks[i];
            break;
        }
    }
    for (int i = 0; (size_t)i < list->size; i++) {
        if (list->networks[i]->usage == USAGE_SAVED) {
            sorted[count++] = list->networks[i];
        }
    }
    for (int i = 0; (size_t)i < list->size; i++) {
        if (list->networks[i]->usage != USAGE_SAVED && list->networks[i]->usage != USAGE_CURRENT) {
            sorted[count++] = list->networks[i];
        }
    }
    free(list->networks);
    logcImpl(1, "Message/wifiServerWpa_T113.c:684", "Done using status flag");
    list->size = count;
    list->networks = sorted;
}

static void MakeScanList(wifi_scan_result_t *results, size_t found, ScanList *list)
{
    size_t size;
    ScanNetwork **networks = ReadResults(results, found, &size);
    if (networks != NULL) {
        list->size = size;
        list->networks = networks;
        DropDoubles(list);
        SortBySignal(list);
        MarkSaved(list);
        SortByUsage(list);
    } else {
        logcImpl(2, "Message/wifiServerWpa_T113.c:711", "There are no hotspots scanned in the current environment");
        list->size = 0;
        list->networks = NULL;
    }
}

static int ScanNetworks(ScanList *list)
{
    uint32_t found = 0;
    wifi_scan_result_t results[SCAN_MAX];
    memset(results, 0, sizeof(results));
    int ret = wifi_get_scan_results(results, &found, SCAN_MAX);
    if (ret != 0) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:732", "scanWifiList FAIL");
        return ret;
    }
    MakeScanList(results, found, list);
    logcImpl(1, "Message/wifiServerWpa_T113.c:739", "Generate a list of hotspots that can be used, network size = %ld",
             list->size);
    if (list->size != 0) {
        wifiState.isNotFound = false;
    }
    return ret;
}

static void WifiNotFindProc(void)
{
    wifiState.attempts++;
    logcImpl(1, "Message/wifiServerWpa_T113.c:748", "wifiNotFindProc");
    ScanList list;
    int ret = ScanNetworks(&list);
    if (ret == 0) {
        for (size_t i = 0; i < list.size; i++) {
            if (list.networks[i]->usage == USAGE_SAVED) {
                ret = UserConnectSavedNetworks(list.networks[i]->texts[TEXT_SSID].data);
                break;
            }
        }
        logcImpl(1, "Message/wifiServerWpa_T113.c:759", "wifiNotFindProc ret = %d", ret);
    }
}

static int FindProcess(const char *wanted)
{
    DIR *folder = opendir("/proc");
    if (folder == NULL) {
        return -1;
    }
    struct dirent *entry;
    while ((entry = readdir(folder)) != NULL) {
        if (entry->d_type != DT_DIR || strspn(entry->d_name, "0123456789") != strlen(entry->d_name)) {
            continue;
        }
        char path[1024];
        memset(path, 0, sizeof(path));
        snprintf(path, sizeof(path), "/proc/%s/comm", entry->d_name);
        FILE *file = fopen(path, "r");
        if (file == NULL) {
            continue;
        }
        char name[1024];
        memset(name, 0, sizeof(name));
        if (fgets(name, sizeof(name), file) != NULL) {
            name[strcspn(name, "\n")] = 0;
            if (strcmp(name, wanted) == 0) {
                fclose(file);
                closedir(folder);
                return atoi(entry->d_name);
            }
        }
        fclose(file);
    }
    closedir(folder);
    return -1;
}

/* The service that starts this program starts it again. */
static void ResetWifi(void)
{
    logcImpl(3, "Message/wifiServerWpa_T113.c:807", "resetWifi");
    int pid = FindProcess("wpa_supplicant");
    if (pid == -1) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:810", "wpa_supplicant not found");
        return;
    }
    logcImpl(3, "Message/wifiServerWpa_T113.c:813", "resetWifi pid = %d", pid);
    if (kill(pid, SIGKILL) == -1) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:815", "wpa_supplicant kill fail!");
        return;
    }
    logcImpl(3, "Message/wifiServerWpa_T113.c:818", "EXIT:!!!\n\n");
    exit(1);
}

int UserScanNetworks(void)
{
    int ret;
    ScanList list;
    int attempts = 3;
    do {
        ret = ScanNetworks(&list);
        if (ret == 0) {
            break;
        }
        sleep(1);
        attempts--;
    } while (attempts > 0);
    if (ret != 0) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:840", "get wifilist fail!");
        ResetWifi();
        return ret;
    }
    WifiInfo *infos[list.size];
    logcImpl(1, "Message/wifiServerWpa_T113.c:847", "num / usage / frequency / signal / ssid / bssid / encryptype");
    for (int i = 0; (size_t)i < list.size; i++) {
        logcImpl(1, "Message/wifiServerWpa_T113.c:855", "[%d]\t%d\t%s\t%s\t%s\t%s\t%d", i + 1, list.networks[i]->usage,
                 list.networks[i]->texts[TEXT_FREQUENCY].data, list.networks[i]->texts[TEXT_SIGNAL].data,
                 list.networks[i]->texts[TEXT_SSID].data, list.networks[i]->texts[TEXT_BSSID].data,
                 list.networks[i]->security);
        infos[i] = malloc(sizeof(WifiInfo));
        if (infos[i] == NULL) {
            logcImpl(3, "Message/wifiServerWpa_T113.c:860", "no memory to allocate\n");
            continue;
        }
        wifi_info__init(infos[i]);
        infos[i]->has_bssid = 1;
        infos[i]->bssid.data = (uint8_t *)list.networks[i]->texts[TEXT_BSSID].data;
        infos[i]->bssid.len = list.networks[i]->texts[TEXT_BSSID].size;
        infos[i]->has_frequer = 1;
        infos[i]->frequer.data = (uint8_t *)list.networks[i]->texts[TEXT_FREQUENCY].data;
        infos[i]->frequer.len = list.networks[i]->texts[TEXT_FREQUENCY].size;
        infos[i]->has_signal = 1;
        infos[i]->signal.data = (uint8_t *)list.networks[i]->texts[TEXT_SIGNAL].data;
        infos[i]->signal.len = list.networks[i]->texts[TEXT_SIGNAL].size;
        infos[i]->has_flags = 1;
        infos[i]->flags.data = (uint8_t *)list.networks[i]->texts[TEXT_FLAGS].data;
        infos[i]->flags.len = list.networks[i]->texts[TEXT_FLAGS].size;
        infos[i]->has_ssid = 1;
        infos[i]->ssid.data = (uint8_t *)list.networks[i]->texts[TEXT_SSID].data;
        infos[i]->ssid.len = list.networks[i]->texts[TEXT_SSID].size;
        infos[i]->has_wifiusage = 1;
        infos[i]->wifiusage = list.networks[i]->usage;
        infos[i]->has_encrypttype = 1;
        infos[i]->encrypttype = list.networks[i]->security;
        infos[i]->has_encrypt = 1;
        if (memcmp(list.networks[i]->texts[TEXT_FLAGS].data, "[ESS]", strlen("[ESS]")) == 0) {
            infos[i]->encrypt = 0;
        }
    }
    logcImpl(1, "Message/wifiServerWpa_T113.c:888", "=====================================================\n");
    NetworksInfo reply = NETWORKS_INFO__INIT;
    reply.n_list = list.size;
    reply.list = infos;
    unsigned char packed[MSG_FRAME_DATA] = {0};
    size_t len = networks_info__pack(&reply, packed);
    MsgFrame frame;
    memset(&frame, 0, sizeof(frame));
    frame.mtype = 1;
    frame.origin = MSG_ORIGIN_WIFI_SERVER;
    frame.cmd = MSG_SCAN_REPLY;
    frame.len = len;
    memcpy(frame.data, packed, len < MSG_FRAME_DATA ? len : MSG_FRAME_DATA);
    SendToManager(&frame, len + offsetof(MsgFrame, data));
    UserGetDeviceWifiInfo();
    for (int i = 0; (size_t)i < list.size; i++) {
        if (infos[i] != NULL) {
            free(infos[i]);
        }
    }
    FreeScanNetworks(&list);
    return ret;
}

static void wifi_msg_cb(wifi_msg_t *msg)
{
    WifiState *state = msg->arg;
    if (state != &wifiState) {
        logcImpl(2, "Message/wifiServerWpa_T113.c:932", "wifi_msg_cb Other msg......");
        return;
    }
    switch (msg->id) {
    case WIFI_MSG_DEVICE:
        logcImpl(1, "Message/wifiServerWpa_T113.c:937", "dev status %d", msg->value);
        break;
    case WIFI_MSG_STATION_EVENT:
        logcImpl(1, "Message/wifiServerWpa_T113.c:948", "##########sta event :%d %d", msg->value, 5);
        switch (msg->value) {
        case 0: /* disconnected */
            if (state->state != STATE_OFF) {
                UpdataDeviceWifiInfo(NULL, STATE_OFF);
            }
            break;
        case 4: /* no such network */
            if (!state->isConnecting) {
                state->isNotFound = true;
            } else if (!state->isRefused) {
                logcImpl(2, "Message/wifiServerWpa_T113.c:964", "not found network while connecting\n");
                ConnectReply(CONNECT_NOT_FOUND);
                state->isRefused = true;
            }
            break;
        case 5: /* wrong password */
            ConnectReply(CONNECT_WRONG_PASSWORD);
            break;
        case 9:
            ConnectReply(CONNECT_REFUSED);
            break;
        case 14: /* connected */
            state->isNotFound = false;
            state->attempts = 0;
            break;
        case 19: { /* it has an address */
            wifi_sta_info_t info;
            memset(&info, 0, sizeof(info));
            int now = GetWifiStatus();
            if (now == STATE_CONNECTED || now == STATE_ONLINE) {
                wifi_sta_get_info(&info);
            }
            if (now != wifiState.state || strcmp(wifiState.ssid, info.ssid) != 0) {
                UpdataDeviceWifiInfo(&info, now);
            }
            ConnectReply(CONNECT_DONE);
            break;
        }
        }
        break;
    case WIFI_MSG_STATION_STATE:
        logcImpl(1, "Message/wifiServerWpa_T113.c:1018", "sta state :%d", msg->value);
        break;
    }
}

void CheckOnline(void)
{
    bool isOnline = false;
    if (wifiState.state == STATE_CONNECTED || wifiState.state == STATE_ONLINE) {
        isOnline = PingCloud() == 0;
    }
    if (wifiState.isOnline != isOnline) {
        wifiState.isOnline = isOnline;
        UserGetDeviceWifiInfo();
    }
}

void *CheckWifiStateThread(void *arg)
{
    (void)arg;
    logcImpl(1, "Message/wifiServerWpa_T113.c:1071", "Check Wifi State Thread init");
    memset(&wifiState, 0, sizeof(wifiState));
    if (wifimanager_init() != 0) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:1076", "wifimanager_init fail");
    }
    int ret = wifi_on(WIFI_MODE_STATION);
    if (ret != 0) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:1081", "wifi_on fail:%d", ret);
    }
    wifi_sta_disconnect();
    wifiState.state = STATE_OFF;
    wifi_sta_auto_reconnect(true);
    if (wifi_register_msg_cb(wifi_msg_cb, &wifiState) != 0) {
        logcImpl(3, "Message/wifiServerWpa_T113.c:1087", "register msg cb failed\n");
    }
    while (1) {
        CheckOnline();
        if (wifiState.isNotFound && wifiState.attempts < 3) {
            WifiNotFindProc();
        }
        if (wifiState.isNotFound && wifiState.attempts == 3) {
            logcImpl(3, "Message/wifiServerWpa_T113.c:1100", "get wifilist fail!");
            wifiState.attempts++;
            ResetWifi();
        }
        sleep(5);
    }
    return NULL;
}

int WifiRelease(void)
{
    ResetWifi();
    return 0;
}
