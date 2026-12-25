/* Calls wifimg.c as wifi-server does and prints what comes back, for selftest.py and by hand on the printer's system.
 * usage: probe scan | list | info | connect NAME [PASSWORD [SECURITY]] | again ID | remove NAME      GPLv3. */
#include "wifimg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static void Heard(wifi_msg_t *msg)
{
    printf("event %u\n", msg->value);
}

static void Print(const char *what, const char *name, int security, int frequency, int signal, const uint8_t *bssid)
{
    printf("%s [%s] security %d, %d MHz, %d dBm, %02x:%02x\n", what, name, security, frequency, signal, bssid[0], bssid[5]);
}

int main(int argc, char **argv)
{
    const char *order = argc > 1 ? argv[1] : "", *name = argc > 2 ? argv[2] : "";
    setvbuf(stdout, NULL, _IOLBF, 0);
    if (wifimanager_init() != 0 || wifi_on(WIFI_MODE_STATION) != 0) {
        puts("no wpa_supplicant");
        return 1;
    }
    wifi_register_msg_cb(Heard, NULL);
    sleep(1); /* the events' connection */
    int ret = 2;
    if (strcmp(order, "scan") == 0) {
        wifi_scan_result_t results[50];
        uint32_t count = 0;
        ret = wifi_get_scan_results(results, &count, 50);
        for (uint32_t i = 0; ret == 0 && i < count; i++) {
            Print("scan", results[i].ssid, results[i].security, (int)results[i].frequency, results[i].signal, results[i].bssid);
        }
    } else if (strcmp(order, "list") == 0) {
        wifi_sta_node_t nodes[3];
        wifi_sta_list_t list = {.nodes = nodes, .size = 3};
        ret = wifi_sta_list_networks(&list);
        printf("%d saved\n", list.count);
        for (int i = 0; ret == 0 && i < list.count && i < list.size; i++) {
            printf("saved %d [%s] %s\n", nodes[i].id, nodes[i].ssid, nodes[i].flags);
        }
    } else if (strcmp(order, "info") == 0) {
        wifi_sta_info_t info;
        wifi_wmg_state_t state;
        wifi_get_wmg_state(&state);
        ret = wifi_sta_get_info(&info);
        Print("info", info.ssid, info.security, info.frequency, info.signal, info.bssid);
        printf("state %d, network %d, address %d.%d.%d.%d\n", state.station, info.id, info.ip[0], info.ip[1], info.ip[2], info.ip[3]);
    } else if (strcmp(order, "connect") == 0) {
        wifi_sta_connect_para_t para = {.ssid = name, .password = argc > 3 ? argv[3] : NULL, .security = argc > 4 ? atoi(argv[4]) : WIFI_SECURITY_WPA2};
        ret = wifi_sta_connect(&para);
    } else if (strcmp(order, "again") == 0) {
        ret = wifi_sta_reconnect(name);
    } else if (strcmp(order, "remove") == 0) {
        ret = wifi_sta_remove_networks(name);
    }
    printf("returns %d\n", ret);
    return ret != 0;
}
