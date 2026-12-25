/* The settings: network, account, region, sleep, light, voice and the ways to the other pages: display-server
 * 1.1.8.0's k1_horizontal_ui/ui_Screen_Settings.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_SETTINGS_H
#define UI_SCREEN_SETTINGS_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "custom.h"

/* One line of a list of networks. */
typedef struct {
    lv_obj_t *button;
    lv_obj_t *nameLabel;
    lv_obj_t *stateImage;
    lv_obj_t *levelImage;
    lv_obj_t *ipLabel;
    int state;      /* 0x14: 1 known, 2 connected */
} WifiNetwork;
_Static_assert(sizeof(WifiNetwork) == 0x18, "stock size");

extern WifiNetwork settingsNetworks[100];     /* 0x1ab8b7c */
extern signed char settingsVersionFlag;       /* 0x1ab94dd: answers to come that only this page wants */
extern lv_obj_t *ui_Screen_SettingsKeyboard;  /* 0x207a004 */
extern lv_obj_t *ui_Screen_SettingsPassword;  /* 0x207a038 */
extern lv_obj_t *ui_Screen_SettingsWifiPanel; /* 0x207a0a8 */
extern lv_obj_t *ui_Screen_SettingsSsid;      /* 0x207a0e8 */
extern lv_obj_t *ui_Screen_Settings;          /* 0x207a164 */

void ui_Screen_Settings_screen_init(void);                        /* 0xe76a0 */
void SettingsLoad(void);                                          /* 0xf41d8 */
void ShowWifiDialog(unsigned char known, lv_obj_t *line, WifiNetwork *network); /* 0xf459c: connect or disconnect, and forget */
unsigned char WifiLevelToBars(short level);                       /* 0xf584c: 0 to 3 */
void SetWifiPicture(char *path, int bars);              /* 0xf58f4 */
void SettingsShowNetworks(char *list, int length);                /* 0xf5a48 */
void SettingsSelectLanguage(int language);                        /* 0xf6ae4 */
void SettingsShowLanguage(void);                                  /* 0xf6b74 */
void SettingsShowIp(const char *ip, int unused);                  /* 0xf7c3c: beside the connected network */
void SettingsShowVersion(const char *version);                    /* 0xf7d74 */
void SettingsShowBrightness(int percent);                         /* 0xf7db4: 10 to 100 */
void SettingsShowScreensaver(int minutes);                        /* 0xf7f54: 3, 5 or 120: never */
void SettingsShowNewVersion(bool there);                          /* 0xf801c */
void SettingsShowWired(bool connected);                           /* 0xf8104 */
void SettingsShowUpgradeRemind(int on);                           /* 0xf8194 */
void SettingsShowSound(int on);                                   /* 0xf8240 */
void SettingsShowDarkUpgrade(bool on);                            /* 0xf8320 */
void StartDropbear(void);                                         /* 0xf83e8: when the user has agreed to root access */
void SettingsShowUser(bool result, CloudUser user);             /* 0xf851c */
void SettingsShowServerOption(int option);                        /* 0xf87dc */
void SettingsShowQrcode(void);                                    /* 0xf899c: to bind the printer to an account */
void SettingsSetNetwork(bool wifi, bool wired);                   /* 0xf8c18 */
bool HasNetwork(void);                                            /* 0xf8d20 */
void SettingsSearchNetworks(bool search);                         /* 0xf8d78: not while it prints */
void SettingsShowKeyboard(void);                                  /* 0xf9180 */
void SettingsOpenAccount(void);                                   /* 0xf9240: as if its button were pressed */
int GetLoginSite(void);                                           /* 0xf9284: 1 to 5, which QR code page */
bool SettingsHasUser(void);                                       /* 0xf9a3c */
void SettingsForgetUser(void);                                    /* 0xf9a60 */

/* nothing in stock's program calls these */
void ui_event_list(lv_event_t *e);                              /* 0xf2f90 */
void ui_event_touchtone(lv_event_t *e);                         /* 0xf3440 */
void SettingsEmpty(int unused);                                 /* 0xf6518 */
void ui_event_addresses(lv_event_t *e);                         /* 0xf7bf0 */
int HasDeviceName(void);                                        /* 0xf9a88 */

#endif
