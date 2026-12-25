/* Message/wifiServerWpa_T113.c of stock 1.1.8.0's wifi-server: the orders it carries out over Allwinner's library. The
 * names with User, UpdataDeviceWifiInfo, GetWifiStatus and wifi_msg_cb are stock's own. GPLv3. */
#ifndef WIFISERVERWPA_T113_H
#define WIFISERVERWPA_T113_H

#include <stdbool.h>
#include <stddef.h>

int UserScanNetworks(void);                                                   /* 0x14d40 */
int UserConnectNetworks(const char *ssid, const char *password, int security); /* 0x14b38: security -1 is WPA2 */
int UserConnectSavedNetworks(const char *ssid);                               /* 0x1498c */
int UserDisconnectNetworks(void);                                             /* 0x14684 */
int UserRemoveNetworks(const char *ssid, size_t size);                        /* 0x14784 */
int UserGetDeviceWifiInfo(void);                                              /* 0x148d8 */
int WifiOpen(void);                                                           /* 0x14944: a log line; nothing calls it */
int WifiClose(void);                                                          /* 0x14968: a log line; nothing calls it */
void *CheckWifiStateThread(void *arg);                                        /* 0x1506c */
int WifiRelease(void);                                                        /* 0x1522c */

#endif
