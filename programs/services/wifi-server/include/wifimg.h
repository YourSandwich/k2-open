/* What wifi-server uses of Allwinner's Wi-Fi manager 2.0, the closed libwifimg-v2.0.so of the stock image. No header of
 * it is at hand: the layouts are read from the code that uses them, the names follow the exported functions. GPLv3. */
#ifndef WIFIMG_H
#define WIFIMG_H

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SSID_SIZE 33

enum { WIFI_MODE_STATION = 1 };
enum { WIFI_SECURITY_NONE = 0, WIFI_SECURITY_WPA2 = 3 };
enum { WIFI_STATION_HAS_ADDRESS = 4 };
enum { WIFI_MSG_DEVICE, WIFI_MSG_STATION_EVENT, WIFI_MSG_STATION_STATE };

typedef struct wifi_wmg_state {
    uint8_t opaque00;
    uint8_t modes; /* bit 0: as a station */
    int station;
    uint8_t opaque08[16];
} wifi_wmg_state_t;

typedef struct wifi_sta_info {
    int id;
    int frequency;
    int signal;
    uint8_t bssid[6];
    char ssid[SSID_SIZE];
    uint8_t mac[6];
    uint8_t ip[4];
    uint8_t gateway[4];
    int security;
} wifi_sta_info_t;

typedef struct wifi_scan_result {
    uint8_t bssid[6];
    char ssid[SSID_SIZE];
    uint32_t frequency;
    int signal;
    int security;
} wifi_scan_result_t;

typedef struct wifi_sta_node {
    int id;
    char ssid[SSID_SIZE];
    uint8_t bssid[6];
    char flags[16];
} wifi_sta_node_t;

typedef struct wifi_sta_list {
    wifi_sta_node_t *nodes;
    int size;  /* room in nodes */
    int count; /* known to the system, maybe more */
} wifi_sta_list_t;

typedef struct wifi_sta_connect_para {
    const char *ssid;
    const char *password;
    int security;
    int isFast;
} wifi_sta_connect_para_t;

typedef struct wifi_msg {
    unsigned int id;
    unsigned int value;
    void *arg;
} wifi_msg_t;

static_assert(offsetof(wifi_sta_info_t, ssid) == 18 && offsetof(wifi_sta_info_t, ip) == 57, "stock offset");
static_assert(sizeof(wifi_sta_info_t) == 72, "stock size");
static_assert(sizeof(wifi_scan_result_t) == 52, "stock size");
static_assert(offsetof(wifi_sta_node_t, flags) == 43 && sizeof(wifi_sta_node_t) == 60, "stock offset");

int wifimanager_init(void);
int wifi_on(int mode);
int wifi_register_msg_cb(void (*callback)(wifi_msg_t *msg), void *arg);
int wifi_get_wmg_state(wifi_wmg_state_t *state);
int wifi_get_scan_results(wifi_scan_result_t *results, uint32_t *count, uint32_t max);
int wifi_sta_connect(wifi_sta_connect_para_t *para);
int wifi_sta_disconnect(void);
int wifi_sta_auto_reconnect(bool isOn);
int wifi_sta_reconnect(const char *id);
int wifi_sta_get_info(wifi_sta_info_t *info);
int wifi_sta_list_networks(wifi_sta_list_t *list);
int wifi_sta_remove_networks(const char *ssid);

#endif
