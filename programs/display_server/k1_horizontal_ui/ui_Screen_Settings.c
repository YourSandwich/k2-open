/* The settings: general, network, system and account.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Settings.c (0xe7440-0xf9b3c), 1:1 reference. GPLv3. */
#include "ui_Screen_Settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_AboutDevice.h"
#include "ui_screen_camera_settings.h"
#include "ui_screen_CameraList.h"
#include "ui_Screen_Changelanguage.h"
#include "ui_Screen_Devicebinding.h"
#include "ui_Screen_Exportlog.h"
#include "ui_Screen_NetworkInfo.h"
#include "ui_Screen_ResetMachine.h"
#include "ui_Screen_RootAccountInfo.h"
#include "ui_Screen_RootPolicy.h"
#include "ui_Screen_SelftestNetwork.h"
#include "ui_screen_smart_light_settings.h"
#include "ui_Screen_Touchtone.h"
#include "ui_Screen_Updateversion.h"
#include "ui_Screen_VersionCheck.h"
#include "ui_Screen_Widgets.h"

WifiNetwork settingsNetworks[100] = {0};
bool isShown = 0;
lv_obj_t *ui_Screen_SettingsKeyboard;
lv_obj_t *ui_Screen_SettingsPassword;
lv_obj_t *ui_Screen_SettingsWifiPanel;
lv_obj_t *ui_Screen_SettingsSsid;
lv_obj_t *ui_Screen_Settings;
static char isFirstLoad = 1;
#pragma GCC diagnostic ignored "-Wformat-truncation"

/* clang-format off */
static const char *const capitals[] = {
    "1#", "Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", LV_SYMBOL_BACKSPACE, "\n",
    "abc", "A", "S", "D", "F", "G", "H", "J", "K", "L", LV_SYMBOL_NEW_LINE, "\n",
    "-", "Z", "X", "C", "V", "B", "N", "M", ".", ",", ";", "\n",
    LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, ""};
static const char *const letters[] = {
    "1#", "q", "w", "e", "r", "t", "y", "u", "i", "o", "p", LV_SYMBOL_BACKSPACE, "\n",
    "ABC", "a", "s", "d", "f", "g", "h", "j", "k", "l", LV_SYMBOL_NEW_LINE, "\n",
    "_", "-", "z", "x", "c", "v", "b", "n", "m", ".", ",", ":", "\n",
    LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, ""};
static const char *const digits[] = {
    "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", LV_SYMBOL_BACKSPACE, "\n",
    "abc", "+", "-", "/", "*", "=", "%", "!", "?", "#", "<", ">", "\n",
    "\\", "@", "$", "(", ")", "{", "}", "[", "]", ";", "\"", "'", "\n",
    "&", "~", "|", "`", "^", LV_SYMBOL_LEFT, " ", LV_SYMBOL_RIGHT, LV_SYMBOL_NEW_LINE, ""};
/* clang-format on */
static const char **keyMaps[] = {(const char **)capitals, (const char **)letters, (const char **)digits};
signed char settingsVersionFlag = 0;

enum { TAB_GENERAL, TAB_NETWORK, TAB_SYSTEM, TAB_ACCOUNT };
enum { QRCODE_LOADING, QRCODE_SHOWN, QRCODE_FAILED };
enum { NETWORK_WIRED = 1, NETWORK_WIFI = 2 };

static lv_obj_t *panelNightHint;
static lv_obj_t *imageNightHintArrow;
static lv_obj_t *labelNightHint;
static lv_obj_t *panelAccount;
static lv_obj_t *listAccount;
static lv_obj_t *rowCloudLogin;
static lv_obj_t *arrowCloudLogin;
static lv_obj_t *labelCloudLogin;
static lv_obj_t *panelUser;
static lv_obj_t *panelPortrait;
static lv_obj_t *imagePortrait;
static lv_obj_t *imagePortraitMask;
static lv_obj_t *labelUserName;
static lv_obj_t *labelUserId;
static lv_obj_t *buttonLogout;
static lv_obj_t *labelLogout;
static lv_obj_t *panelBind;
static lv_obj_t *labelRegion;
static lv_obj_t *dropdownRegion;
static lv_obj_t *buttonRegionHelp;
static lv_obj_t *labelRegionHelp;
static lv_obj_t *qrcodeBind;
static lv_obj_t *imageNoQrcode;
static lv_obj_t *buttonRefreshQrcode;
static lv_obj_t *labelBindHint;
static lv_obj_t *imageRegionHintArrow;
static lv_obj_t *labelRegionHint;
static lv_obj_t *panelNoInternet;
static lv_obj_t *labelNoInternet;
static bool isWaiting;
static bool isOnAccountTab;
static unsigned int waitStart;
static unsigned char networkBits;
static int chosenTab;
static lv_obj_t *shownPanel;
static lv_obj_t *shownButton;
static lv_obj_t *shownLabel;
static bool hasUser;
static bool hasAskedForAccount;
static unsigned char isSleepListStyled;
static lv_style_t styleSleepChosen;
static lv_style_t styleSleepList;
static lv_style_t styleSleepScrollbar;
static unsigned char isListStyled;
static lv_style_t styleListChosen;
static lv_style_t styleList;
static lv_style_t styleListScrollbar;
static unsigned char isRegionListStyled;
static WifiNetwork *dialogNetwork;
lv_obj_t *settingsSwitchSound;
lv_obj_t *arrowWired;
lv_obj_t *listSystem;
lv_obj_t *rowSelfCheck;
lv_obj_t *buttonService;
lv_obj_t *settingsLabelWired;
lv_obj_t *labelTimeZone;
lv_obj_t *labelPrivacy;
lv_obj_t *settingsLabelMac;
lv_obj_t *settingsLabelSelfCheck;
lv_obj_t *imageCloseWifi;
lv_obj_t *arrowExpertMode;
void *settingsUnused3;
lv_obj_t *labelNewVersion;
lv_obj_t *settingsImageSettings;
lv_obj_t *rowNightUpdate;
lv_obj_t *labelRootAccount;
lv_obj_t *shadeAddress;
lv_obj_t *rowCamera;
lv_obj_t *rowLanguage;
lv_obj_t *buttonForget;
lv_obj_t *labelIp;
lv_obj_t *labelConnect;
lv_obj_t *rowChamberLight;
lv_obj_t *listNetwork;
lv_obj_t *rowFactoryReset;
lv_obj_t *panelSystem;
lv_obj_t *labelSystem;
lv_obj_t *rowVersion;
lv_obj_t *rowUpdateReminder;
lv_obj_t *buttonGeneral;
void *settingsUnused4;
lv_obj_t *buttonConnect;
lv_obj_t *listWifi;
lv_obj_t *rowWired;
lv_obj_t *settingsImageWired;
lv_obj_t *arrowRootAccount;
void *settingsUnused5[3];
lv_obj_t *imageCamera;
lv_obj_t *arrowSelfCheck;
lv_obj_t *rowBrightness;
lv_obj_t *labelLanguage;
lv_obj_t *labelBrightness;
lv_obj_t *rowSound;
lv_obj_t *arrowTimeZone;
lv_obj_t *buttonHome;
lv_obj_t *labelNightHelp;
lv_obj_t *dropdownSleep;
lv_obj_t *buttonNetwork;
lv_obj_t *labelUpdateReminder;
lv_obj_t *settingsLabelSound;
lv_obj_t *rowRootAccount;
lv_obj_t *arrowCamera;
lv_obj_t *labelExportLog;
lv_obj_t *arrowChamberLight;
lv_obj_t *rowExpertMode;
lv_obj_t *switchUpdateReminder;
lv_obj_t *settingsLabelAddress;
lv_obj_t *labelWifiTitle;
lv_obj_t *arrowVersion;
lv_obj_t *dropdownLanguage;
lv_obj_t *labelCamera;
lv_obj_t *panelWifiDialog;
lv_obj_t *labelChamberLight;
lv_obj_t *labelSleep;
lv_obj_t *buttonSystem;
lv_obj_t *panelNetwork;
unsigned char pressedState;
lv_obj_t *labelVersion;
lv_obj_t *panelPassword;
lv_obj_t *buttonBrighter;
lv_obj_t *buttonFiles;
lv_obj_t *arrowFactoryReset;
lv_obj_t *rowAboutPrinter;
lv_obj_t *arrowAboutPrinter;
lv_obj_t *buttonNightHelp;
lv_obj_t *rowPrivacy;
lv_obj_t *labelForget;
lv_obj_t *buttonAccount;
void *settingsUnused6;
lv_obj_t *listGeneral;
lv_obj_t *rowExportLog;
void *settingsUnused7;
lv_obj_t *imageShowPassword;
lv_obj_t *panelTabs;
lv_obj_t *panelGeneral;
lv_obj_t *labelGeneral;
lv_obj_t *arrowPrivacy;
lv_obj_t *buttonAxisMove;
lv_obj_t *buttonDarker;
lv_obj_t *labelNightUpdate;
lv_obj_t *settingsLabelWiredState;
lv_obj_t *rowSleep;
lv_obj_t *switchNightUpdate;
lv_obj_t *arrowExportLog;
lv_obj_t *rowTimeZone;
lv_obj_t *labelNetwork;
lv_obj_t *settingsLabelExpertMode;
lv_obj_t *labelVersionTitle;
lv_obj_t *labelFactoryReset;
lv_obj_t *labelAccount;
lv_obj_t *shadeWifiDialog;
void *settingsUnused8;
lv_obj_t *labelAboutPrinter;

static void ui_event_Screen_Settings(lv_event_t *e);
static void ui_event_buttonHome(lv_event_t *e);
static void ui_event_buttonAxisMove(lv_event_t *e);
static void ui_event_buttonFiles(lv_event_t *e);
static void ui_event_imageSettings(lv_event_t *e);
static void ui_event_buttonService(lv_event_t *e);
static void ui_event_tab(lv_event_t *e);
static void ui_event_rowCamera(lv_event_t *e);
static void ui_event_brightness(lv_event_t *e);
static void ui_event_dropdownSleep(lv_event_t *e);
static void ui_event_dropdownLanguage(lv_event_t *e);
static void ui_event_rowTimeZone(lv_event_t *e);
static void ui_event_switchUpdateReminder(lv_event_t *e);
static void ui_event_rowCloudLogin(lv_event_t *e);
static void ui_event_buttonLogout(lv_event_t *e);
static void ui_event_dropdownRegion(lv_event_t *e);
static void ui_event_buttonRegionHelp(lv_event_t *e);
static void ui_event_panelBind(lv_event_t *e);
static void ui_event_buttonRefreshQrcode(lv_event_t *e);
static void ui_event_rowExportLog(lv_event_t *e);
static void ui_event_rowFactoryReset(lv_event_t *e);
static void ui_event_rowAboutPrinter(lv_event_t *e);
static void ui_event_rowSelfCheck(lv_event_t *e);
static void ui_event_rowRootAccount(lv_event_t *e);
static void ui_event_rowPrivacy(lv_event_t *e);
static void ui_event_rowChamberLight(lv_event_t *e);
static void ui_event_switchNightUpdate(lv_event_t *e);
static void ui_event_buttonNightHelp(lv_event_t *e);
static void ui_event_rowExpertMode(lv_event_t *e);
static void ui_event_rowVersion(lv_event_t *e);
static void ui_event_imageCloseWifi(lv_event_t *e);
static void ui_event_keyboard(lv_event_t *e);
static void ui_event_imageShowPassword(lv_event_t *e);
static void OpenGeneralTab(void);
static WifiNetwork MakeNetworkRow(lv_obj_t *parent, lv_align_t align, lv_coord_t x, lv_coord_t y);
static void ui_event_rowWired(lv_event_t *e);
static void ui_event_wifiText(lv_event_t *e);
static void ShowOwnLanguage(void);
static void ShowRegionHint(char on);
static void StopWaiting(lv_timer_t *timer);
static void ShowQrcodeLoading(void);
static void SetBindHint(const char *text);
static void ShowQrcodeState(int state);
static void HideKeyboard(void);
static void OpenAccountTab(void);
static void LeaveAccountTab(void);
static void ShowTab(int tab);
static void AskForSettings(lv_timer_t *timer);
static void AskForNetworksLater(lv_timer_t *timer);
static void AskForAccount(lv_timer_t *timer);
static void ShowUserPanel(char on);
static void HideNightHint(void);

static void ui_event_switchSound(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (lv_obj_has_state(settingsSwitchSound, LV_STATE_CHECKED)) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:371", "open voice a1");
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "a1");
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:376", "close voice a0");
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "a0");
        }
    }
}

void ui_Screen_Settings_screen_init(void)
{
    ui_Screen_Settings = lv_obj_create(NULL);
    unsigned char language = GetLanguage();
    buttonHome = lv_btn_create(ui_Screen_Settings);
    lv_obj_set_width(buttonHome, 80);
    lv_obj_set_height(buttonHome, 96);
    lv_obj_set_x(buttonHome, 0);
    lv_obj_set_y(buttonHome, 0);
    lv_obj_add_flag(buttonHome, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonHome, &ui_img_shared_80x96_3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonHome, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHome, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHome, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonAxisMove = lv_btn_create(ui_Screen_Settings);
    lv_obj_set_width(buttonAxisMove, 80);
    lv_obj_set_height(buttonAxisMove, 96);
    lv_obj_set_x(buttonAxisMove, 0);
    lv_obj_set_y(buttonAxisMove, 96);
    lv_obj_add_flag(buttonAxisMove, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonAxisMove, &ui_img_shared_80x96_5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonAxisMove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonAxisMove, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonAxisMove, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonFiles = lv_btn_create(ui_Screen_Settings);
    lv_obj_set_width(buttonFiles, 80);
    lv_obj_set_height(buttonFiles, 96);
    lv_obj_set_x(buttonFiles, 0);
    lv_obj_set_y(buttonFiles, 192);
    lv_obj_add_flag(buttonFiles, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonFiles, &ui_img_shared_80x96_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonFiles, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonFiles, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonFiles, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    settingsImageSettings = lv_img_create(ui_Screen_Settings);
    lv_img_set_src(settingsImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(settingsImageSettings, 80);
    lv_obj_set_height(settingsImageSettings, 96);
    lv_obj_set_x(settingsImageSettings, 0);
    lv_obj_set_y(settingsImageSettings, 288);
    lv_obj_add_flag(settingsImageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(settingsImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(settingsImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(settingsImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonService = lv_btn_create(ui_Screen_Settings);
    lv_obj_set_width(buttonService, 80);
    lv_obj_set_height(buttonService, 96);
    lv_obj_set_x(buttonService, 0);
    lv_obj_set_y(buttonService, 384);
    lv_obj_add_flag(buttonService, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonService, &ui_img_shared_80x96_7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonService, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonService, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonService, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_event_cb(buttonHome, ui_event_buttonHome, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonAxisMove, ui_event_buttonAxisMove, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonFiles, ui_event_buttonFiles, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(settingsImageSettings, ui_event_imageSettings, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_buttonService, LV_EVENT_CLICKED, NULL);
    panelTabs = lv_obj_create(ui_Screen_Settings);
    lv_obj_set_width(panelTabs, 720);
    lv_obj_set_height(panelTabs, 50);
    lv_obj_set_x(panelTabs, 80);
    lv_obj_set_y(panelTabs, 0);
    lv_obj_clear_flag(panelTabs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTabs, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTabs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTabs, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTabs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonGeneral = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonGeneral, 165);
    lv_obj_set_height(buttonGeneral, 45);
    lv_obj_set_x(buttonGeneral, 17);
    lv_obj_set_y(buttonGeneral, 5);
    lv_obj_set_align(buttonGeneral, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(buttonGeneral, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonGeneral, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonGeneral, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonGeneral, &ui_img_Settings_165x45, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelGeneral = lv_label_create(buttonGeneral);
    lv_obj_set_width(labelGeneral, LV_SIZE_CONTENT);
    lv_obj_set_height(labelGeneral, LV_SIZE_CONTENT);
    lv_obj_set_align(labelGeneral, LV_ALIGN_CENTER);
    lv_label_set_text(labelGeneral, textSystem[language]);
    lv_obj_set_style_text_color(labelGeneral, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelGeneral, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelGeneral, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonNetwork = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonNetwork, 165);
    lv_obj_set_height(buttonNetwork, 45);
    lv_obj_align_to(buttonNetwork, buttonGeneral, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_add_flag(buttonNetwork, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonNetwork, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNetwork, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonNetwork, &ui_img_Settings_165x45, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(buttonNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNetwork = lv_label_create(buttonNetwork);
    lv_obj_set_width(labelNetwork, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNetwork, LV_SIZE_CONTENT);
    lv_obj_set_align(labelNetwork, LV_ALIGN_CENTER);
    lv_label_set_text(labelNetwork, textNetwork_1[language]);
    lv_obj_set_style_text_color(labelNetwork, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNetwork, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNetwork, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSystem = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonSystem, 165);
    lv_obj_set_height(buttonSystem, 45);
    lv_obj_align_to(buttonSystem, buttonNetwork, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_add_flag(buttonSystem, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSystem, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonSystem, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonSystem, &ui_img_Settings_165x45, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(buttonSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSystem = lv_label_create(buttonSystem);
    lv_obj_set_width(labelSystem, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSystem, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSystem, LV_ALIGN_CENTER);
    lv_label_set_text(labelSystem, textSystem[language]);
    lv_obj_set_style_text_color(labelSystem, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSystem, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSystem, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonAccount = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonAccount, 165);
    lv_obj_set_height(buttonAccount, 45);
    lv_obj_align_to(buttonAccount, buttonSystem, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_add_flag(buttonAccount, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonAccount, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonAccount, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonAccount, &ui_img_Settings_165x45, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(buttonAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelAccount = lv_label_create(buttonAccount);
    lv_obj_set_width(labelAccount, LV_SIZE_CONTENT);
    lv_obj_set_height(labelAccount, LV_SIZE_CONTENT);
    lv_obj_set_align(labelAccount, LV_ALIGN_CENTER);
    lv_label_set_text(labelAccount, textAccount_2[language]);
    lv_obj_set_style_text_color(labelAccount, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAccount, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(labelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(labelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(labelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(labelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelGeneral = lv_obj_create(ui_Screen_Settings);
    lv_obj_set_width(panelGeneral, 720);
    lv_obj_set_height(panelGeneral, 430);
    lv_obj_set_x(panelGeneral, 80);
    lv_obj_set_y(panelGeneral, 50);
    lv_obj_clear_flag(panelGeneral, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelGeneral, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelGeneral, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelGeneral, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelGeneral, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    listGeneral = lv_obj_create(panelGeneral);
    lv_obj_set_width(listGeneral, 696);
    lv_obj_set_height(listGeneral, 406);
    lv_obj_set_align(listGeneral, LV_ALIGN_CENTER);
    lv_obj_add_flag(listGeneral, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(listGeneral, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(listGeneral, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(listGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(listGeneral, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(listGeneral, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(listGeneral, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_row(listGeneral, 40, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(listGeneral, 26, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowBrightness = lv_obj_create(listGeneral);
    lv_obj_set_width(rowBrightness, 685);
    lv_obj_set_height(rowBrightness, 52);
    lv_obj_set_style_bg_color(rowBrightness, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowBrightness, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowBrightness, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowBrightness, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBrightness = lv_label_create(rowBrightness);
    lv_obj_set_width(labelBrightness, 300);
    lv_obj_set_height(labelBrightness, 24);
    lv_obj_align(labelBrightness, LV_ALIGN_LEFT_MID, 24, 0);
    lv_label_set_text(labelBrightness, textBrightness[language]);
    lv_obj_set_style_text_color(labelBrightness, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBrightness, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBrightness, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBrightness, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonDarker = lv_btn_create(rowBrightness);
    lv_obj_set_width(buttonDarker, 151);
    lv_obj_set_height(buttonDarker, 52);
    lv_obj_align(buttonDarker, LV_ALIGN_LEFT_MID, 372, 0);
    lv_obj_add_flag(buttonDarker, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonDarker, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonDarker, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonDarker, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonDarker, 153, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonDarker, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonDarker, lv_color_hex(0x60646C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonDarker, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonDarker, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonDarker, &ui_img_Settings_151x52_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(buttonDarker, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBrighter = lv_btn_create(rowBrightness);
    lv_obj_set_width(buttonBrighter, 151);
    lv_obj_set_height(buttonBrighter, 52);
    lv_obj_align(buttonBrighter, LV_ALIGN_LEFT_MID, 521, 0);
    lv_obj_add_flag(buttonBrighter, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBrighter, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBrighter, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBrighter, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBrighter, 153, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonBrighter, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonBrighter, lv_color_hex(0x60646C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBrighter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBrighter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonBrighter, &ui_img_Settings_151x52_4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(buttonBrighter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowSleep = lv_obj_create(listGeneral);
    lv_obj_set_width(rowSleep, 685);
    lv_obj_set_height(rowSleep, 50);
    lv_obj_set_style_bg_color(rowSleep, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowSleep, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowSleep, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowSleep, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSleep = lv_label_create(rowSleep);
    lv_obj_set_width(labelSleep, 300);
    lv_obj_set_height(labelSleep, 24);
    lv_obj_align(labelSleep, LV_ALIGN_LEFT_MID, 24, 0);
    lv_label_set_text(labelSleep, textSleep[language]);
    lv_obj_set_style_text_color(labelSleep, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSleep, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSleep, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    char options[150] = {0};
    sprintf(options, "3%s\n5%s\n120%s", textMinutes[language], textMinutes[language], textMinutes[language]);
    dropdownSleep = lv_dropdown_create(rowSleep);
    lv_dropdown_set_options(dropdownSleep, options);
    lv_obj_set_width(dropdownSleep, 300);
    lv_obj_set_height(dropdownSleep, 50);
    lv_obj_align(dropdownSleep, LV_ALIGN_LEFT_MID, 371, 0);
    lv_obj_add_flag(dropdownSleep, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownSleep, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownSleep, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownSleep, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownSleep, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownSleep, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownSleep, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownSleep, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownSleep, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownSleep, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownSleep, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownSleep, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownSleep, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownSleep, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_clear_flag(dropdownSleep, LV_OBJ_FLAG_SCROLLABLE);
    lv_dropdown_set_symbol(dropdownSleep, &ui_img_shared_21x18);
    rowLanguage = lv_obj_create(listGeneral);
    lv_obj_set_width(rowLanguage, 685);
    lv_obj_set_height(rowLanguage, 50);
    lv_obj_set_style_bg_color(rowLanguage, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowLanguage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowLanguage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowLanguage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLanguage = lv_label_create(rowLanguage);
    lv_obj_set_width(labelLanguage, 300);
    lv_obj_set_height(labelLanguage, 24);
    lv_obj_align(labelLanguage, LV_ALIGN_LEFT_MID, 24, 0);
    lv_label_set_text(labelLanguage, textLanguage[language]);
    lv_obj_set_style_text_color(labelLanguage, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLanguage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLanguage, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dropdownLanguage = lv_dropdown_create(rowLanguage);
    lv_dropdown_set_options(dropdownLanguage, "Option 1\nOption 2\nOption 3\nOption 4");
    lv_dropdown_set_dir(dropdownLanguage, LV_DIR_BOTTOM);
    lv_obj_set_width(dropdownLanguage, 300);
    lv_obj_set_height(dropdownLanguage, 50);
    lv_obj_align(dropdownLanguage, LV_ALIGN_LEFT_MID, 371, 0);
    lv_obj_add_flag(dropdownLanguage, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownLanguage, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownLanguage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownLanguage, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownLanguage, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownLanguage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownLanguage, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownLanguage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownLanguage, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownLanguage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownLanguage, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownLanguage, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownLanguage, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownLanguage, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(dropdownLanguage, &ui_img_shared_21x18);
    rowSelfCheck = lv_obj_create(listGeneral);
    lv_obj_set_width(rowSelfCheck, 685);
    lv_obj_set_height(rowSelfCheck, 39);
    lv_obj_set_style_bg_color(rowSelfCheck, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowSelfCheck, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowSelfCheck, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowSelfCheck, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowSelfCheck, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(rowSelfCheck, LV_OBJ_FLAG_HIDDEN);
    arrowSelfCheck = lv_img_create(rowSelfCheck);
    lv_img_set_src(arrowSelfCheck, &ui_img_shared_14x28);
    lv_obj_set_width(arrowSelfCheck, 14);
    lv_obj_set_height(arrowSelfCheck, 28);
    lv_obj_set_x(arrowSelfCheck, -20);
    lv_obj_set_y(arrowSelfCheck, 0);
    lv_obj_set_align(arrowSelfCheck, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowSelfCheck, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowSelfCheck, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowSelfCheck, LV_OBJ_FLAG_CLICKABLE);
    settingsLabelSelfCheck = lv_label_create(rowSelfCheck);
    lv_obj_set_width(settingsLabelSelfCheck, 500);
    lv_obj_set_height(settingsLabelSelfCheck, LV_SIZE_CONTENT);
    lv_obj_set_x(settingsLabelSelfCheck, 24);
    lv_obj_set_y(settingsLabelSelfCheck, 0);
    lv_obj_set_align(settingsLabelSelfCheck, LV_ALIGN_LEFT_MID);
    lv_label_set_text(settingsLabelSelfCheck, textSelfCheck_1[language]);
    lv_obj_set_style_text_color(settingsLabelSelfCheck, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(settingsLabelSelfCheck, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(settingsLabelSelfCheck, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(settingsLabelSelfCheck, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowCamera = lv_obj_create(listGeneral);
    lv_obj_set_width(rowCamera, 685);
    lv_obj_set_height(rowCamera, 39);
    lv_obj_clear_flag(rowCamera, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowCamera, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowCamera, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowCamera, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowCamera, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageCamera = lv_img_create(rowCamera);
    lv_img_set_src(imageCamera, &ui_img_Settings_25x25);
    lv_obj_set_width(imageCamera, 25);
    lv_obj_set_height(imageCamera, 25);
    lv_obj_set_x(imageCamera, 24);
    lv_obj_set_align(imageCamera, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(imageCamera, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCamera, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageCamera, LV_OBJ_FLAG_HIDDEN);
    labelCamera = lv_label_create(rowCamera);
    lv_obj_set_width(labelCamera, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCamera, LV_SIZE_CONTENT);
    lv_obj_set_x(labelCamera, 24);
    lv_obj_set_y(labelCamera, 0);
    lv_obj_set_align(labelCamera, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelCamera, textCamera[language]);
    lv_obj_set_style_text_color(labelCamera, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCamera, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCamera, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowCamera = lv_img_create(rowCamera);
    lv_img_set_src(arrowCamera, &ui_img_shared_14x28);
    lv_obj_set_width(arrowCamera, 14);
    lv_obj_set_height(arrowCamera, 28);
    lv_obj_set_x(arrowCamera, -20);
    lv_obj_set_y(arrowCamera, 0);
    lv_obj_set_align(arrowCamera, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowCamera, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowCamera, LV_OBJ_FLAG_SCROLLABLE);
    if (deviceModel == 1017)
        lv_obj_add_flag(rowCamera, LV_OBJ_FLAG_HIDDEN);
    rowChamberLight = lv_obj_create(listGeneral);
    lv_obj_set_width(rowChamberLight, 685);
    lv_obj_set_height(rowChamberLight, 39);
    lv_obj_set_style_bg_color(rowChamberLight, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowChamberLight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowChamberLight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowChamberLight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowChamberLight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowChamberLight = lv_img_create(rowChamberLight);
    lv_img_set_src(arrowChamberLight, &ui_img_shared_14x28);
    lv_obj_set_width(arrowChamberLight, 14);
    lv_obj_set_height(arrowChamberLight, 28);
    lv_obj_set_x(arrowChamberLight, -20);
    lv_obj_set_y(arrowChamberLight, 0);
    lv_obj_set_align(arrowChamberLight, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowChamberLight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowChamberLight, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowChamberLight, LV_OBJ_FLAG_EVENT_BUBBLE);
    labelChamberLight = lv_label_create(rowChamberLight);
    lv_obj_set_width(labelChamberLight, 550);
    lv_obj_set_height(labelChamberLight, LV_SIZE_CONTENT);
    lv_obj_set_x(labelChamberLight, 24);
    lv_obj_set_y(labelChamberLight, 0);
    lv_obj_set_align(labelChamberLight, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelChamberLight, textChamberLight[language]);
    lv_obj_set_style_text_color(labelChamberLight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelChamberLight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelChamberLight, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelChamberLight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel == 1017)
        lv_obj_add_flag(rowChamberLight, LV_OBJ_FLAG_HIDDEN);
    rowPrivacy = lv_obj_create(listGeneral);
    lv_obj_set_width(rowPrivacy, 685);
    lv_obj_set_height(rowPrivacy, 39);
    lv_obj_set_style_bg_color(rowPrivacy, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowPrivacy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowPrivacy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowPrivacy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowPrivacy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowPrivacy = lv_img_create(rowPrivacy);
    lv_img_set_src(arrowPrivacy, &ui_img_shared_14x28);
    lv_obj_set_width(arrowPrivacy, 14);
    lv_obj_set_height(arrowPrivacy, 28);
    lv_obj_set_x(arrowPrivacy, -20);
    lv_obj_set_y(arrowPrivacy, 0);
    lv_obj_set_align(arrowPrivacy, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowPrivacy, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowPrivacy, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowPrivacy, LV_OBJ_FLAG_CLICKABLE);
    labelPrivacy = lv_label_create(rowPrivacy);
    lv_obj_set_width(labelPrivacy, 500);
    lv_obj_set_height(labelPrivacy, LV_SIZE_CONTENT);
    lv_obj_set_x(labelPrivacy, 24);
    lv_obj_set_y(labelPrivacy, 0);
    lv_obj_set_align(labelPrivacy, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelPrivacy, textPrivacyPolicy[language]);
    lv_obj_set_style_text_color(labelPrivacy, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrivacy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrivacy, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelPrivacy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowRootAccount = lv_obj_create(listGeneral);
    lv_obj_set_width(rowRootAccount, 685);
    lv_obj_set_height(rowRootAccount, 39);
    lv_obj_set_style_bg_color(rowRootAccount, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowRootAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowRootAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowRootAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowRootAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowRootAccount = lv_img_create(rowRootAccount);
    lv_img_set_src(arrowRootAccount, &ui_img_shared_14x28);
    lv_obj_set_width(arrowRootAccount, 14);
    lv_obj_set_height(arrowRootAccount, 28);
    lv_obj_set_x(arrowRootAccount, -20);
    lv_obj_set_y(arrowRootAccount, 0);
    lv_obj_set_align(arrowRootAccount, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowRootAccount, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowRootAccount, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowRootAccount, LV_OBJ_FLAG_CLICKABLE);
    labelRootAccount = lv_label_create(rowRootAccount);
    lv_obj_set_width(labelRootAccount, 500);
    lv_obj_set_height(labelRootAccount, LV_SIZE_CONTENT);
    lv_obj_set_x(labelRootAccount, 24);
    lv_obj_set_y(labelRootAccount, 0);
    lv_obj_set_align(labelRootAccount, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelRootAccount, textRootAccount[language]);
    lv_obj_set_style_text_color(labelRootAccount, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRootAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRootAccount, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelRootAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
        rowSound = lv_obj_create(listGeneral);
        lv_obj_set_width(rowSound, 685);
        lv_obj_set_height(rowSound, 39);
        lv_obj_set_style_bg_color(rowSound, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(rowSound, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(rowSound, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_opa(rowSound, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(rowSound, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_y(rowSound, 108);
        settingsSwitchSound = lv_switch_create(rowSound);
        lv_obj_set_width(settingsSwitchSound, 74);
        lv_obj_set_height(settingsSwitchSound, 36);
        lv_obj_set_x(settingsSwitchSound, -20);
        lv_obj_set_y(settingsSwitchSound, 0);
        lv_obj_set_align(settingsSwitchSound, LV_ALIGN_RIGHT_MID);
        lv_obj_add_flag(settingsSwitchSound, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_radius(settingsSwitchSound, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(settingsSwitchSound, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(settingsSwitchSound, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(settingsSwitchSound, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(settingsSwitchSound, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_radius(settingsSwitchSound, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(settingsSwitchSound, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(settingsSwitchSound, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(settingsSwitchSound, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(settingsSwitchSound, 255, LV_PART_KNOB | LV_STATE_CHECKED);
        settingsLabelSound = lv_label_create(rowSound);
        lv_obj_set_width(settingsLabelSound, 500);
        lv_obj_set_height(settingsLabelSound, LV_SIZE_CONTENT);
        lv_obj_set_x(settingsLabelSound, 24);
        lv_obj_set_y(settingsLabelSound, 0);
        lv_obj_set_align(settingsLabelSound, LV_ALIGN_LEFT_MID);
        lv_label_set_text(settingsLabelSound, textPromptSoundEffect[language]);
        lv_obj_set_style_text_color(settingsLabelSound, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(settingsLabelSound, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(settingsLabelSound, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_opa(settingsLabelSound, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    rowNightUpdate = lv_obj_create(listGeneral);
    lv_obj_set_width(rowNightUpdate, 685);
    lv_obj_set_height(rowNightUpdate, 39);
    lv_obj_set_style_bg_color(rowNightUpdate, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowNightUpdate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowNightUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowNightUpdate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowNightUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    switchNightUpdate = lv_switch_create(rowNightUpdate);
    lv_obj_set_width(switchNightUpdate, 74);
    lv_obj_set_height(switchNightUpdate, 36);
    lv_obj_set_x(switchNightUpdate, -20);
    lv_obj_set_y(switchNightUpdate, 0);
    lv_obj_set_align(switchNightUpdate, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(switchNightUpdate, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchNightUpdate, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchNightUpdate, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchNightUpdate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchNightUpdate, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchNightUpdate, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchNightUpdate, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchNightUpdate, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchNightUpdate, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchNightUpdate, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchNightUpdate, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    labelNightUpdate = lv_label_create(rowNightUpdate);
    lv_obj_set_width(labelNightUpdate, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNightUpdate, LV_SIZE_CONTENT);
    lv_obj_set_x(labelNightUpdate, 24);
    lv_obj_set_y(labelNightUpdate, 0);
    lv_obj_set_align(labelNightUpdate, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelNightUpdate, textNighttimeAutomaticUpgrade[language]);
    lv_obj_set_style_text_color(labelNightUpdate, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNightUpdate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNightUpdate, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelNightUpdate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelNightUpdate, 1);
    lv_obj_set_style_max_width(labelNightUpdate, 500, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonNightHelp = lv_obj_create(rowNightUpdate);
    lv_obj_set_width(buttonNightHelp, 30);
    lv_obj_set_height(buttonNightHelp, 30);
    lv_obj_align_to(buttonNightHelp, labelNightUpdate, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_obj_clear_flag(buttonNightHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonNightHelp, 536871012, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNightHelp, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNightHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonNightHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonNightHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonNightHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonNightHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonNightHelp, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(buttonNightHelp, 15);
    labelNightHelp = lv_label_create(buttonNightHelp);
    lv_obj_set_width(labelNightHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNightHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelNightHelp, LV_ALIGN_CENTER, 6, 0);
    lv_label_set_long_mode(labelNightHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelNightHelp, "？");
    lv_obj_set_style_text_color(labelNightHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNightHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNightHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNightHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelNightHelp, LV_OBJ_FLAG_EVENT_BUBBLE);
    panelNightHint = lv_obj_create(panelGeneral);
    lv_obj_set_width(panelNightHint, lv_pct(100));
    lv_obj_set_height(panelNightHint, lv_pct(100));
    lv_obj_clear_flag(panelNightHint, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNightHint, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNightHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNightHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNightHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelNightHint, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_CLICK_FOCUSABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_align(panelNightHint, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(panelNightHint, LV_OBJ_FLAG_HIDDEN);
    imageNightHintArrow = lv_img_create(panelNightHint);
    lv_obj_set_width(imageNightHintArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNightHintArrow, LV_SIZE_CONTENT);
    char arrow[256] = {0};
    snprintf(arrow, sizeof(arrow), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_dir_down.png");
    lv_img_set_src(imageNightHintArrow, arrow);
    lv_obj_add_flag(imageNightHintArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNightHintArrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(imageNightHintArrow, LV_OBJ_FLAG_EVENT_BUBBLE);
    labelNightHint = lv_label_create(panelNightHint);
    lv_obj_set_width(labelNightHint, lv_pct(90));
    lv_obj_set_height(labelNightHint, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(labelNightHint, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelNightHint, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(labelNightHint, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNightHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNightHint, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNightHint, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelNightHint, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelNightHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(labelNightHint, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelNightHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_min_height(labelNightHint, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelNightHint, textWhenEnabledTheSystemAutoUpdates[language]);
    lv_obj_add_flag(labelNightHint, LV_OBJ_FLAG_EVENT_BUBBLE);
    rowTimeZone = lv_obj_create(listGeneral);
    lv_obj_set_width(rowTimeZone, 685);
    lv_obj_set_height(rowTimeZone, 39);
    lv_obj_set_style_bg_color(rowTimeZone, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowTimeZone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowTimeZone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowTimeZone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowTimeZone, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowTimeZone = lv_img_create(rowTimeZone);
    lv_img_set_src(arrowTimeZone, &ui_img_shared_14x28);
    lv_obj_set_width(arrowTimeZone, 14);
    lv_obj_set_height(arrowTimeZone, 28);
    lv_obj_set_x(arrowTimeZone, -20);
    lv_obj_set_y(arrowTimeZone, 0);
    lv_obj_set_align(arrowTimeZone, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowTimeZone, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowTimeZone, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowTimeZone, LV_OBJ_FLAG_CLICKABLE);
    labelTimeZone = lv_label_create(rowTimeZone);
    lv_obj_set_width(labelTimeZone, 500);
    lv_obj_set_height(labelTimeZone, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTimeZone, 24);
    lv_obj_set_y(labelTimeZone, 0);
    lv_obj_set_align(labelTimeZone, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelTimeZone, textTimeZone_2[language]);
    lv_obj_set_style_text_color(labelTimeZone, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTimeZone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTimeZone, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelTimeZone, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowExportLog = lv_obj_create(listGeneral);
    lv_obj_set_width(rowExportLog, 685);
    lv_obj_set_height(rowExportLog, 39);
    lv_obj_set_style_bg_color(rowExportLog, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowExportLog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowExportLog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowExportLog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowExportLog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(rowExportLog, LV_OBJ_FLAG_HIDDEN);
    arrowExportLog = lv_img_create(rowExportLog);
    lv_img_set_src(arrowExportLog, &ui_img_shared_14x28);
    lv_obj_set_width(arrowExportLog, 14);
    lv_obj_set_height(arrowExportLog, 28);
    lv_obj_set_x(arrowExportLog, -20);
    lv_obj_set_y(arrowExportLog, 0);
    lv_obj_set_align(arrowExportLog, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowExportLog, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowExportLog, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowExportLog, LV_OBJ_FLAG_CLICKABLE);
    labelExportLog = lv_label_create(rowExportLog);
    lv_obj_set_width(labelExportLog, 500);
    lv_obj_set_height(labelExportLog, LV_SIZE_CONTENT);
    lv_obj_set_x(labelExportLog, 24);
    lv_obj_set_y(labelExportLog, 0);
    lv_obj_set_align(labelExportLog, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelExportLog, textExportTheLog[language]);
    lv_obj_set_style_text_color(labelExportLog, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelExportLog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelExportLog, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelExportLog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowExpertMode = lv_obj_create(listGeneral);
    lv_obj_set_width(rowExpertMode, 685);
    lv_obj_set_height(rowExpertMode, 39);
    lv_obj_set_style_bg_color(rowExpertMode, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowExpertMode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowExpertMode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowExpertMode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowExpertMode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowExpertMode = lv_img_create(rowExpertMode);
    lv_img_set_src(arrowExpertMode, &ui_img_shared_14x28);
    lv_obj_set_width(arrowExpertMode, 14);
    lv_obj_set_height(arrowExpertMode, 28);
    lv_obj_set_x(arrowExpertMode, -20);
    lv_obj_set_y(arrowExpertMode, 0);
    lv_obj_set_align(arrowExpertMode, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowExpertMode, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowExpertMode, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowExpertMode, LV_OBJ_FLAG_CLICKABLE);
    settingsLabelExpertMode = lv_label_create(rowExpertMode);
    lv_obj_set_width(settingsLabelExpertMode, 500);
    lv_obj_set_height(settingsLabelExpertMode, LV_SIZE_CONTENT);
    lv_obj_set_x(settingsLabelExpertMode, 24);
    lv_obj_set_y(settingsLabelExpertMode, 0);
    lv_obj_set_align(settingsLabelExpertMode, LV_ALIGN_LEFT_MID);
    lv_label_set_text(settingsLabelExpertMode, textExpertMode[language]);
    lv_obj_set_style_text_color(settingsLabelExpertMode, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(settingsLabelExpertMode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(settingsLabelExpertMode, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(settingsLabelExpertMode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowAboutPrinter = lv_obj_create(listGeneral);
    lv_obj_set_width(rowAboutPrinter, 685);
    lv_obj_set_height(rowAboutPrinter, 55);
    lv_obj_set_style_bg_color(rowAboutPrinter, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowAboutPrinter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowAboutPrinter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowAboutPrinter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowAboutPrinter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowAboutPrinter = lv_img_create(rowAboutPrinter);
    lv_img_set_src(arrowAboutPrinter, &ui_img_shared_14x28);
    lv_obj_set_width(arrowAboutPrinter, 14);
    lv_obj_set_height(arrowAboutPrinter, 28);
    lv_obj_set_x(arrowAboutPrinter, -20);
    lv_obj_set_y(arrowAboutPrinter, 0);
    lv_obj_set_align(arrowAboutPrinter, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowAboutPrinter, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowAboutPrinter, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowAboutPrinter, LV_OBJ_FLAG_CLICKABLE);
    labelAboutPrinter = lv_label_create(rowAboutPrinter);
    lv_obj_set_width(labelAboutPrinter, 500);
    lv_obj_set_height(labelAboutPrinter, LV_SIZE_CONTENT);
    lv_obj_set_x(labelAboutPrinter, 24);
    lv_obj_set_y(labelAboutPrinter, 0);
    lv_obj_set_align(labelAboutPrinter, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelAboutPrinter, textAboutThisPrinter_1[language]);
    lv_obj_set_style_text_color(labelAboutPrinter, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAboutPrinter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAboutPrinter, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelAboutPrinter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (settingsSwitchSound != NULL)
        lv_obj_add_event_cb(settingsSwitchSound, ui_event_switchSound, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(settingsImageSettings, ui_event_imageSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownSleep, ui_event_dropdownSleep, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownLanguage, ui_event_dropdownLanguage, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonDarker, ui_event_brightness, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBrighter, ui_event_brightness, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowTimeZone, ui_event_rowTimeZone, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowTimeZone, ui_event_rowTimeZone, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowCamera, ui_event_rowCamera, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowExportLog, ui_event_rowExportLog, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowExportLog, ui_event_rowExportLog, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowAboutPrinter, ui_event_rowAboutPrinter, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowAboutPrinter, ui_event_rowAboutPrinter, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowSelfCheck, ui_event_rowSelfCheck, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowSelfCheck, ui_event_rowSelfCheck, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowExpertMode, ui_event_rowExpertMode, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowExpertMode, ui_event_rowExpertMode, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowPrivacy, ui_event_rowPrivacy, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowPrivacy, ui_event_rowPrivacy, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowChamberLight, ui_event_rowChamberLight, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(rowRootAccount, ui_event_rowRootAccount, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowRootAccount, ui_event_rowRootAccount, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(switchNightUpdate, ui_event_switchNightUpdate, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonNightHelp, ui_event_buttonNightHelp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelNightHint, ui_event_buttonNightHelp, LV_EVENT_ALL, NULL);
    panelNetwork = lv_obj_create(ui_Screen_Settings);
    lv_obj_set_width(panelNetwork, 720);
    lv_obj_set_height(panelNetwork, 430);
    lv_obj_set_x(panelNetwork, 80);
    lv_obj_set_y(panelNetwork, 50);
    lv_obj_clear_flag(panelNetwork, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNetwork, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNetwork, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNetwork, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelNetwork, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    listNetwork = lv_obj_create(panelNetwork);
    lv_obj_set_width(listNetwork, 696);
    lv_obj_set_height(listNetwork, 406);
    lv_obj_set_align(listNetwork, LV_ALIGN_CENTER);
    lv_obj_clear_flag(listNetwork, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(listNetwork, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(listNetwork, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(listNetwork, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(listNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(listNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(listNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(listNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(listNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowWired = lv_obj_create(listNetwork);
    lv_obj_set_width(rowWired, 676);
    lv_obj_set_height(rowWired, 65);
    lv_obj_set_x(rowWired, 10);
    lv_obj_set_y(rowWired, 0);
    lv_obj_clear_flag(rowWired, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(rowWired, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(rowWired, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowWired, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(rowWired, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(rowWired, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowWired, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowWired, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(rowWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(rowWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(rowWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(rowWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    settingsImageWired = lv_img_create(rowWired);
    lv_img_set_src(settingsImageWired, &ui_img_shared_29x29);
    lv_obj_set_width(settingsImageWired, LV_SIZE_CONTENT);
    lv_obj_set_height(settingsImageWired, LV_SIZE_CONTENT);
    lv_obj_set_x(settingsImageWired, 14);
    lv_obj_set_y(settingsImageWired, 0);
    lv_obj_set_align(settingsImageWired, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(settingsImageWired, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(settingsImageWired, LV_OBJ_FLAG_SCROLLABLE);
    settingsLabelWired = lv_label_create(rowWired);
    lv_obj_set_width(settingsLabelWired, 300);
    lv_obj_set_height(settingsLabelWired, 25);
    lv_obj_set_x(settingsLabelWired, 55);
    lv_obj_set_y(settingsLabelWired, -3);
    lv_obj_set_align(settingsLabelWired, LV_ALIGN_LEFT_MID);
    lv_label_set_text(settingsLabelWired, textLocalAreaConnection[language]);
    lv_obj_set_style_text_color(settingsLabelWired, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(settingsLabelWired, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(settingsLabelWired, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    settingsLabelWiredState = lv_label_create(rowWired);
    lv_obj_set_width(settingsLabelWiredState, LV_SIZE_CONTENT);
    lv_obj_set_height(settingsLabelWiredState, LV_SIZE_CONTENT);
    lv_label_set_text(settingsLabelWiredState, textNotConnected[language]);
    lv_obj_align(settingsLabelWiredState, LV_ALIGN_RIGHT_MID, -45, 0);
    lv_obj_set_style_text_color(settingsLabelWiredState, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(settingsLabelWiredState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(settingsLabelWiredState, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(settingsLabelWiredState, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    arrowWired = lv_img_create(rowWired);
    lv_img_set_src(arrowWired, &ui_img_shared_14x28);
    lv_obj_set_width(arrowWired, 14);
    lv_obj_set_height(arrowWired, 28);
    lv_obj_set_x(arrowWired, -24);
    lv_obj_set_y(arrowWired, 0);
    lv_obj_set_align(arrowWired, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowWired, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowWired, LV_OBJ_FLAG_SCROLLABLE);
    listWifi = lv_obj_create(listNetwork);
    lv_obj_set_width(listWifi, 672);
    lv_obj_set_height(listWifi, 300);
    lv_obj_set_x(listWifi, 20);
    lv_obj_set_y(listWifi, 80);
    lv_obj_add_flag(listWifi, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(listWifi, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(listWifi, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(listWifi, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(listWifi, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(listWifi, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(listWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(listWifi, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(listWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(listWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(listWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(listWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(listWifi, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(listWifi, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(listWifi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    ui_Screen_SettingsWifiPanel = lv_obj_create(ui_Screen_Settings);
    lv_obj_set_width(ui_Screen_SettingsWifiPanel, 800);
    lv_obj_set_height(ui_Screen_SettingsWifiPanel, 480);
    lv_obj_clear_flag(ui_Screen_SettingsWifiPanel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SettingsWifiPanel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SettingsWifiPanel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SettingsWifiPanel, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_Screen_SettingsWifiPanel, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(ui_Screen_SettingsWifiPanel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_SettingsWifiPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(ui_Screen_SettingsWifiPanel, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_Screen_SettingsWifiPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    ui_Screen_SettingsSsid = lv_textarea_create(ui_Screen_SettingsWifiPanel);
    lv_obj_set_width(ui_Screen_SettingsSsid, 776);
    lv_obj_set_height(ui_Screen_SettingsSsid, 54);
    lv_obj_set_x(ui_Screen_SettingsSsid, 12);
    lv_obj_set_y(ui_Screen_SettingsSsid, 73);
    lv_textarea_set_text(ui_Screen_SettingsSsid, "");
    lv_obj_set_style_bg_color(ui_Screen_SettingsSsid, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SettingsSsid, 229, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_Screen_SettingsSsid, lv_color_hex(0x888989), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(ui_Screen_SettingsSsid, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_SettingsSsid, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(ui_Screen_SettingsSsid, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui_Screen_SettingsSsid, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ui_Screen_SettingsSsid, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SettingsSsid, lv_color_hex(0x000000), LV_PART_CURSOR | LV_STATE_DEFAULT);
    lv_textarea_set_placeholder_text(ui_Screen_SettingsSsid, textWiFiName[language]);
    lv_obj_set_style_border_color(ui_Screen_SettingsSsid, lv_color_white(), LV_PART_CURSOR | LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(ui_Screen_SettingsSsid, 255, LV_PART_CURSOR | LV_STATE_DEFAULT);
    lv_textarea_set_max_length(ui_Screen_SettingsSsid, 32);
    panelPassword = lv_obj_create(ui_Screen_SettingsWifiPanel);
    lv_obj_set_width(panelPassword, 776);
    lv_obj_set_height(panelPassword, 54);
    lv_obj_set_x(panelPassword, 12);
    lv_obj_set_y(panelPassword, 143);
    lv_obj_clear_flag(panelPassword, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(panelPassword, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(panelPassword, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPassword, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPassword, 229, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPassword, lv_color_hex(0x888989), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelPassword, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPassword, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPassword, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPassword, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(panelPassword, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    ui_Screen_SettingsPassword = lv_textarea_create(panelPassword);
    lv_obj_set_width(ui_Screen_SettingsPassword, 715);
    lv_obj_set_height(ui_Screen_SettingsPassword, 54);
    lv_obj_align(ui_Screen_SettingsPassword, LV_ALIGN_LEFT_MID, 10, 0);
    lv_obj_set_style_bg_color(ui_Screen_SettingsPassword, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SettingsPassword, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_Screen_SettingsPassword, lv_color_hex(0x888989), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(ui_Screen_SettingsPassword, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_SettingsPassword, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(ui_Screen_SettingsPassword, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui_Screen_SettingsPassword, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_textarea_set_placeholder_text(ui_Screen_SettingsPassword, textPleaseEnterYourPassword[language]);
    lv_obj_set_style_text_font(ui_Screen_SettingsPassword, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SettingsPassword, lv_color_hex(0x000000), LV_PART_CURSOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ui_Screen_SettingsPassword, lv_color_white(), LV_PART_CURSOR | LV_STATE_FOCUSED);
    lv_obj_set_style_border_opa(ui_Screen_SettingsPassword, 255, LV_PART_CURSOR | LV_STATE_DEFAULT);
    lv_textarea_set_max_length(ui_Screen_SettingsPassword, 63);
    lv_textarea_set_one_line(ui_Screen_SettingsPassword, 1);
    lv_obj_set_style_text_align(ui_Screen_SettingsPassword, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_Screen_SettingsPassword, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(ui_Screen_SettingsPassword, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(ui_Screen_SettingsPassword, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageShowPassword = lv_img_create(panelPassword);
    lv_obj_set_width(imageShowPassword, LV_SIZE_CONTENT);
    lv_obj_set_height(imageShowPassword, LV_SIZE_CONTENT);
    lv_obj_align(imageShowPassword, LV_ALIGN_RIGHT_MID, -5, 0);
    char picture[256] = {0};
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "Visible.png");
    lv_img_set_src(imageShowPassword, picture);
    lv_obj_add_flag(imageShowPassword, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(imageShowPassword, 80);
    ui_Screen_SettingsKeyboard = lv_btnmatrix_create(ui_Screen_SettingsWifiPanel);
    lv_btnmatrix_set_map(ui_Screen_SettingsKeyboard, keyMaps[1]);
    lv_obj_align(ui_Screen_SettingsKeyboard, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_obj_set_width(ui_Screen_SettingsKeyboard, 776);
    lv_obj_set_height(ui_Screen_SettingsKeyboard, 260);
    lv_obj_set_style_text_font(ui_Screen_SettingsKeyboard, lv_font25.font, LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(ui_Screen_SettingsKeyboard, lv_color_hex(0xFFFFFF), LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SettingsKeyboard, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SettingsKeyboard, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_Screen_SettingsKeyboard, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_SettingsKeyboard, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SettingsKeyboard, lv_color_hex(0x4C5057), LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SettingsKeyboard, 255, LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(ui_Screen_SettingsKeyboard, 0, LV_PART_ITEMS | LV_STATE_DEFAULT);
    imageCloseWifi = lv_img_create(ui_Screen_SettingsWifiPanel);
    lv_img_set_src(imageCloseWifi, &ui_img_Settings_23x23);
    lv_obj_set_width(imageCloseWifi, LV_SIZE_CONTENT);
    lv_obj_set_height(imageCloseWifi, LV_SIZE_CONTENT);
    lv_obj_set_x(imageCloseWifi, 19);
    lv_obj_set_y(imageCloseWifi, 21);
    lv_obj_add_flag(imageCloseWifi, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(imageCloseWifi, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageCloseWifi, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_ext_click_area(imageCloseWifi, 30);
    labelWifiTitle = lv_label_create(ui_Screen_SettingsWifiPanel);
    lv_obj_set_width(labelWifiTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelWifiTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelWifiTitle, 0);
    lv_obj_set_y(labelWifiTitle, 21);
    lv_obj_set_align(labelWifiTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelWifiTitle, textNetworkConnections[language]);
    lv_obj_set_style_text_color(labelWifiTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelWifiTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelWifiTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelWifiTitle, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_keyboard_set_textarea(ui_Screen_SettingsKeyboard, ui_Screen_SettingsPassword);
    lv_obj_add_flag(ui_Screen_SettingsWifiPanel, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(imageCloseWifi, ui_event_imageCloseWifi, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowWired, ui_event_rowWired, LV_EVENT_ALL, NULL);
    panelSystem = lv_obj_create(ui_Screen_Settings);
    lv_obj_set_width(panelSystem, 720);
    lv_obj_set_height(panelSystem, 430);
    lv_obj_set_x(panelSystem, 80);
    lv_obj_set_y(panelSystem, 50);
    lv_obj_clear_flag(panelSystem, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSystem, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSystem, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelSystem, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelSystem, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    listSystem = lv_obj_create(panelSystem);
    lv_obj_set_width(listSystem, 696);
    lv_obj_set_height(listSystem, 406);
    lv_obj_set_align(listSystem, LV_ALIGN_CENTER);
    lv_obj_clear_flag(listSystem, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(listSystem, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(listSystem, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(listSystem, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(listSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(listSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(listSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(listSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(listSystem, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowUpdateReminder = lv_obj_create(listSystem);
    lv_obj_set_width(rowUpdateReminder, 685);
    lv_obj_set_height(rowUpdateReminder, 39);
    lv_obj_set_style_bg_color(rowUpdateReminder, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowUpdateReminder, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowUpdateReminder, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowUpdateReminder, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowUpdateReminder, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_y(rowUpdateReminder, 28);
    switchUpdateReminder = lv_switch_create(rowUpdateReminder);
    lv_obj_set_width(switchUpdateReminder, 74);
    lv_obj_set_height(switchUpdateReminder, 36);
    lv_obj_set_x(switchUpdateReminder, -20);
    lv_obj_set_y(switchUpdateReminder, 0);
    lv_obj_set_align(switchUpdateReminder, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(switchUpdateReminder, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(switchUpdateReminder, 90, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchUpdateReminder, lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchUpdateReminder, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchUpdateReminder, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchUpdateReminder, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(switchUpdateReminder, 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchUpdateReminder, lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(switchUpdateReminder, 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(switchUpdateReminder, lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(switchUpdateReminder, 255, LV_PART_KNOB | LV_STATE_CHECKED);
    labelUpdateReminder = lv_label_create(rowUpdateReminder);
    lv_obj_set_width(labelUpdateReminder, 500);
    lv_obj_set_height(labelUpdateReminder, 24);
    lv_obj_set_x(labelUpdateReminder, 24);
    lv_obj_set_y(labelUpdateReminder, 0);
    lv_obj_set_align(labelUpdateReminder, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelUpdateReminder, textUpdateReminder[language]);
    lv_obj_set_style_text_color(labelUpdateReminder, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUpdateReminder, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUpdateReminder, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelUpdateReminder, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowVersion = lv_obj_create(listSystem);
    lv_obj_set_width(rowVersion, 685);
    lv_obj_set_height(rowVersion, 39);
    lv_obj_set_style_bg_color(rowVersion, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowVersion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowVersion, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowVersion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowVersion, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_y(rowVersion, 108);
    arrowVersion = lv_img_create(rowVersion);
    lv_img_set_src(arrowVersion, &ui_img_shared_14x28);
    lv_obj_set_width(arrowVersion, 14);
    lv_obj_set_height(arrowVersion, 28);
    lv_obj_set_x(arrowVersion, -20);
    lv_obj_set_y(arrowVersion, 0);
    lv_obj_set_align(arrowVersion, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowVersion, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowVersion, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowVersion, LV_OBJ_FLAG_CLICKABLE);
    labelVersionTitle = lv_label_create(rowVersion);
    lv_obj_set_width(labelVersionTitle, 500);
    lv_obj_set_height(labelVersionTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelVersionTitle, 24);
    lv_obj_set_y(labelVersionTitle, 0);
    lv_obj_set_align(labelVersionTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelVersionTitle, textVersionChecking[language]);
    lv_obj_set_style_text_color(labelVersionTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelVersionTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelVersionTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelVersionTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    memset(options, 0, sizeof(options));
    sprintf(options, "%s", textYourVersion[language]);
    labelVersion = lv_label_create(rowVersion);
    lv_obj_set_width(labelVersion, 300);
    lv_obj_set_height(labelVersion, LV_SIZE_CONTENT);
    lv_obj_align(labelVersion, LV_ALIGN_RIGHT_MID, -60, 0);
    lv_label_set_text(labelVersion, options);
    lv_obj_set_style_text_color(labelVersion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelVersion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelVersion, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelVersion, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelVersion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNewVersion = lv_label_create(rowVersion);
    lv_obj_set_width(labelNewVersion, 9);
    lv_obj_set_height(labelNewVersion, 9);
    lv_obj_align(labelNewVersion, LV_ALIGN_TOP_LEFT, 637, 0);
    lv_label_set_text(labelNewVersion, "");
    lv_obj_set_style_opa(labelNewVersion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelNewVersion, lv_color_hex(0xF55254), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelNewVersion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(labelNewVersion, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelNewVersion, LV_OBJ_FLAG_HIDDEN);
    rowFactoryReset = lv_obj_create(listSystem);
    lv_obj_set_width(rowFactoryReset, 685);
    lv_obj_set_height(rowFactoryReset, 39);
    lv_obj_set_style_bg_color(rowFactoryReset, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowFactoryReset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowFactoryReset, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowFactoryReset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowFactoryReset, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_y(rowFactoryReset, 188);
    arrowFactoryReset = lv_img_create(rowFactoryReset);
    lv_img_set_src(arrowFactoryReset, &ui_img_shared_14x28);
    lv_obj_set_width(arrowFactoryReset, 14);
    lv_obj_set_height(arrowFactoryReset, 28);
    lv_obj_set_x(arrowFactoryReset, -20);
    lv_obj_set_y(arrowFactoryReset, 0);
    lv_obj_set_align(arrowFactoryReset, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowFactoryReset, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowFactoryReset, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowFactoryReset, LV_OBJ_FLAG_CLICKABLE);
    labelFactoryReset = lv_label_create(rowFactoryReset);
    lv_obj_set_width(labelFactoryReset, 500);
    lv_obj_set_height(labelFactoryReset, LV_SIZE_CONTENT);
    lv_obj_set_x(labelFactoryReset, 24);
    lv_obj_set_y(labelFactoryReset, 0);
    lv_obj_set_align(labelFactoryReset, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelFactoryReset, textFactoryReset[language]);
    lv_obj_set_style_text_color(labelFactoryReset, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFactoryReset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFactoryReset, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelFactoryReset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(buttonAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(buttonFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(switchUpdateReminder, ui_event_switchUpdateReminder, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowVersion, ui_event_rowVersion, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowVersion, ui_event_rowVersion, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowFactoryReset, ui_event_rowFactoryReset, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowFactoryReset, ui_event_rowFactoryReset, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SettingsKeyboard, ui_event_keyboard, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageShowPassword, ui_event_imageShowPassword, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonGeneral, ui_event_tab, LV_EVENT_ALL, (void *)'0');
    lv_obj_add_event_cb(buttonNetwork, ui_event_tab, LV_EVENT_ALL, (void *)'1');
    lv_obj_add_event_cb(buttonSystem, ui_event_tab, LV_EVENT_ALL, (void *)'2');
    lv_obj_add_event_cb(buttonAccount, ui_event_tab, LV_EVENT_ALL, (void *)'3');
    lv_obj_add_event_cb(ui_Screen_Settings, ui_event_Screen_Settings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SettingsSsid, ui_event_wifiText, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SettingsPassword, ui_event_wifiText, LV_EVENT_ALL, NULL);
    panelAccount = lv_obj_create(ui_Screen_Settings);
    lv_obj_set_width(panelAccount, 720);
    lv_obj_set_height(panelAccount, 430);
    lv_obj_set_x(panelAccount, 80);
    lv_obj_set_y(panelAccount, 50);
    lv_obj_clear_flag(panelAccount, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelAccount, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelAccount, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    listAccount = lv_obj_create(panelAccount);
    lv_obj_set_width(listAccount, 696);
    lv_obj_set_height(listAccount, 406);
    lv_obj_set_align(listAccount, LV_ALIGN_CENTER);
    lv_obj_clear_flag(listAccount, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(listAccount, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(listAccount, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(listAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(listAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(listAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(listAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(listAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(listAccount, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowCloudLogin = lv_obj_create(listAccount);
    lv_obj_set_width(rowCloudLogin, 685);
    lv_obj_set_height(rowCloudLogin, 39);
    lv_obj_set_style_bg_color(rowCloudLogin, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowCloudLogin, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rowCloudLogin, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(rowCloudLogin, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowCloudLogin, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_y(rowCloudLogin, 28);
    lv_obj_add_flag(rowCloudLogin, LV_OBJ_FLAG_HIDDEN);
    arrowCloudLogin = lv_img_create(rowCloudLogin);
    lv_img_set_src(arrowCloudLogin, &ui_img_shared_14x28);
    lv_obj_set_width(arrowCloudLogin, 14);
    lv_obj_set_height(arrowCloudLogin, 28);
    lv_obj_set_x(arrowCloudLogin, -20);
    lv_obj_set_y(arrowCloudLogin, 0);
    lv_obj_set_align(arrowCloudLogin, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(arrowCloudLogin, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(arrowCloudLogin, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(arrowCloudLogin, LV_OBJ_FLAG_CLICKABLE);
    labelCloudLogin = lv_label_create(rowCloudLogin);
    lv_obj_set_width(labelCloudLogin, 500);
    lv_obj_set_height(labelCloudLogin, LV_SIZE_CONTENT);
    lv_obj_set_x(labelCloudLogin, 24);
    lv_obj_set_y(labelCloudLogin, 0);
    lv_obj_set_align(labelCloudLogin, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelCloudLogin, textCrealityCloudLogin[language]);
    lv_obj_set_style_text_color(labelCloudLogin, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCloudLogin, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCloudLogin, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(labelCloudLogin, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelUser = lv_obj_create(listAccount);
    lv_obj_set_width(panelUser, 696);
    lv_obj_set_height(panelUser, 406);
    lv_obj_align(panelUser, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(panelUser, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUser, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUser, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelUser, LV_OBJ_FLAG_HIDDEN);
    panelPortrait = lv_obj_create(panelUser);
    lv_obj_set_width(panelPortrait, 127);
    lv_obj_set_height(panelPortrait, 127);
    lv_obj_align(panelPortrait, LV_ALIGN_TOP_MID, 0, 67);
    lv_obj_clear_flag(panelPortrait, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPortrait, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPortrait, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPortrait, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPortrait, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPortrait, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imagePortrait = lv_img_create(panelPortrait);
    lv_obj_set_width(imagePortrait, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePortrait, LV_SIZE_CONTENT);
    lv_obj_align(imagePortrait, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(imagePortrait, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imagePortrait, LV_OBJ_FLAG_SCROLLABLE);
    imagePortraitMask = lv_img_create(panelPortrait);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_account_mask.png");
    lv_obj_set_width(imagePortraitMask, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePortraitMask, LV_SIZE_CONTENT);
    lv_obj_align(imagePortraitMask, LV_ALIGN_CENTER, 0, 0);
    lv_img_set_src(imagePortraitMask, picture);
    lv_obj_add_flag(imagePortraitMask, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imagePortraitMask, LV_OBJ_FLAG_SCROLLABLE);
    labelUserName = lv_label_create(panelUser);
    lv_obj_set_width(labelUserName, LV_SIZE_CONTENT);
    lv_obj_set_height(labelUserName, 30);
    lv_obj_set_align(labelUserName, LV_ALIGN_TOP_MID);
    lv_obj_set_y(labelUserName, 210);
    lv_label_set_text(labelUserName, "");
    lv_obj_set_style_text_color(labelUserName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUserName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUserName, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUserName, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUserId = lv_label_create(panelUser);
    lv_obj_set_width(labelUserId, 400);
    lv_obj_set_height(labelUserId, 30);
    lv_obj_align_to(labelUserId, labelUserName, LV_ALIGN_OUT_BOTTOM_MID, 0, 15);
    lv_label_set_long_mode(labelUserId, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelUserId, "ID:");
    lv_obj_set_style_text_color(labelUserId, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUserId, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUserId, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUserId, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonLogout = lv_btn_create(panelUser);
    lv_obj_set_width(buttonLogout, 116);
    lv_obj_set_height(buttonLogout, 60);
    lv_obj_align(buttonLogout, LV_ALIGN_TOP_MID, 0, 311);
    lv_obj_add_flag(buttonLogout, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonLogout, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonLogout, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLogout, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonLogout, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonLogout, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonLogout, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonLogout, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonLogout, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLogout = lv_label_create(buttonLogout);
    lv_obj_set_width(labelLogout, lv_pct(100));
    lv_obj_set_height(labelLogout, LV_SIZE_CONTENT);
    lv_obj_set_align(labelLogout, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelLogout, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelLogout, textLogout[language]);
    lv_obj_set_style_text_align(labelLogout, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLogout, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLogout, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelLogout, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBind = lv_obj_create(listAccount);
    lv_obj_set_width(panelBind, 696);
    lv_obj_set_height(panelBind, 406);
    lv_obj_set_align(panelBind, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelBind, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBind, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBind, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBind, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelRegion = lv_label_create(panelBind);
    lv_label_set_text(labelRegion, "区域");
    lv_obj_set_width(labelRegion, 180);
    lv_obj_set_height(labelRegion, 38);
    lv_obj_set_align(labelRegion, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelRegion, 22);
    lv_obj_set_y(labelRegion, 55);
    lv_obj_set_style_text_font(labelRegion, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRegion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRegion, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    char regions[150] = {0};
    dropdownRegion = lv_dropdown_create(panelBind);
    if (GetConfig().serverOpt == 2) {
        snprintf(regions, sizeof(regions), "%s",
                 GetConfig().serverLocal == 1 ? textChinasMainland[language] : textInternational[language]);
    } else {
        snprintf(regions, sizeof(regions), "%s\n%s", textChinasMainland[language], textInternational[language]);
    }
    lv_dropdown_set_options(dropdownRegion, regions);
    lv_obj_set_width(dropdownRegion, 343);
    lv_obj_set_height(dropdownRegion, 52);
    lv_obj_set_align(dropdownRegion, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(dropdownRegion, 212);
    lv_obj_set_y(dropdownRegion, 41);
    lv_obj_add_flag(dropdownRegion, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownRegion, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownRegion, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownRegion, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownRegion, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownRegion, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownRegion, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownRegion, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownRegion, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownRegion, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownRegion, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(dropdownRegion, &ui_img_shared_21x18);
    buttonRegionHelp = lv_obj_create(panelBind);
    lv_obj_set_width(buttonRegionHelp, 30);
    lv_obj_set_height(buttonRegionHelp, 30);
    lv_obj_align_to(buttonRegionHelp, dropdownRegion, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_clear_flag(buttonRegionHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonRegionHelp, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRegionHelp, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRegionHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonRegionHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonRegionHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonRegionHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonRegionHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonRegionHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonRegionHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonRegionHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonRegionHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonRegionHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(buttonRegionHelp, 15);
    labelRegionHelp = lv_label_create(buttonRegionHelp);
    lv_obj_set_width(labelRegionHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelRegionHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelRegionHelp, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelRegionHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelRegionHelp, "?");
    lv_obj_set_style_text_color(labelRegionHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRegionHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRegionHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRegionHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    qrcodeBind = lv_qrcode_create(panelBind, 160, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
    lv_obj_set_width(qrcodeBind, 160);
    lv_obj_set_height(qrcodeBind, 160);
    lv_obj_align(qrcodeBind, LV_ALIGN_TOP_MID, 0, 118);
    lv_obj_add_flag(qrcodeBind, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(qrcodeBind, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(qrcodeBind, LV_OBJ_FLAG_HIDDEN);
    imageNoQrcode = lv_img_create(panelBind);
    lv_obj_set_width(imageNoQrcode, 160);
    lv_obj_set_height(imageNoQrcode, 160);
    lv_obj_align(imageNoQrcode, LV_ALIGN_TOP_MID, 0, 118);
    lv_obj_add_flag(imageNoQrcode, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNoQrcode, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_qrcode_tips.png");
    lv_img_set_src(imageNoQrcode, picture);
    buttonRefreshQrcode = lv_obj_create(panelBind);
    lv_obj_set_width(buttonRefreshQrcode, 160);
    lv_obj_set_height(buttonRefreshQrcode, 160);
    lv_obj_align(buttonRefreshQrcode, LV_ALIGN_TOP_MID, 0, 118);
    lv_obj_clear_flag(buttonRefreshQrcode, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonRefreshQrcode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRefreshQrcode, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRefreshQrcode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonRefreshQrcode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonRefreshQrcode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonRefreshQrcode, 1, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonRefreshQrcode, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonRefreshQrcode, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(buttonRefreshQrcode, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *imageRefresh = lv_img_create(buttonRefreshQrcode);
    lv_obj_set_width(imageRefresh, LV_SIZE_CONTENT);
    lv_obj_set_height(imageRefresh, LV_SIZE_CONTENT);
    lv_obj_align(imageRefresh, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(imageRefresh, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageRefresh, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_refresh.png");
    lv_img_set_src(imageRefresh, picture);
    imageRegionHintArrow = lv_img_create(panelBind);
    lv_obj_set_width(imageRegionHintArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageRegionHintArrow, LV_SIZE_CONTENT);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_dir_up.png");
    lv_img_set_src(imageRegionHintArrow, picture);
    lv_obj_align_to(imageRegionHintArrow, buttonRegionHelp, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
    lv_obj_add_flag(imageRegionHintArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageRegionHintArrow, LV_OBJ_FLAG_SCROLLABLE);
    labelRegionHint = lv_label_create(panelBind);
    lv_obj_set_width(labelRegionHint, 441);
    lv_obj_set_height(labelRegionHint, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(labelRegionHint, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelRegionHint, imageRegionHintArrow, LV_ALIGN_OUT_BOTTOM_RIGHT, 30, -1);
    lv_label_set_long_mode(labelRegionHint, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelRegionHint, textYourPrintersRegionMustMatchYour[language]);
    lv_obj_set_style_text_color(labelRegionHint, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRegionHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRegionHint, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRegionHint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelRegionHint, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelRegionHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(labelRegionHint, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(labelRegionHint, LV_OBJ_FLAG_HIDDEN);
    labelBindHint = lv_label_create(panelBind);
    lv_obj_set_width(labelBindHint, lv_pct(96));
    lv_obj_set_height(labelBindHint, LV_SIZE_CONTENT);
    lv_obj_align(labelBindHint, LV_ALIGN_TOP_MID, 0, 290);
    lv_label_set_long_mode(labelBindHint, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelBindHint, textUseTheCrealityCloudAppTo_3[language]);
    lv_obj_set_style_text_color(labelBindHint, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBindHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBindHint, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBindHint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNoInternet = lv_obj_create(panelBind);
    lv_obj_set_width(panelNoInternet, 600);
    lv_obj_set_height(panelNoInternet, 100);
    lv_obj_align_to(panelNoInternet, labelBindHint, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
    lv_obj_clear_flag(panelNoInternet, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNoInternet, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNoInternet, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNoInternet, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNoInternet, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNoInternet, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelNoInternet, LV_OBJ_FLAG_HIDDEN);
    labelNoInternet = lv_label_create(panelNoInternet);
    lv_obj_set_width(labelNoInternet, 600);
    lv_obj_set_height(labelNoInternet, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelNoInternet, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelNoInternet, textPleaseCheckYourInternetConnection[language]);
    lv_obj_set_style_text_color(labelNoInternet, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNoInternet, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNoInternet, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNoInternet, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    ShowRegionHint(0);
    lv_obj_add_event_cb(rowCloudLogin, ui_event_rowCloudLogin, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(arrowCloudLogin, ui_event_rowCloudLogin, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonLogout, ui_event_buttonLogout, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownRegion, ui_event_dropdownRegion, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonRegionHelp, ui_event_buttonRegionHelp, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelBind, ui_event_panelBind, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonRefreshQrcode, ui_event_buttonRefreshQrcode, LV_EVENT_ALL, NULL);
    if (deviceModel == 1017)
        lv_obj_clear_flag(dropdownRegion, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(panelNetwork, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelSystem, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelAccount, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(labelNetwork, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSystem, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelAccount, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    ShowTab(TAB_GENERAL);
    if (deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017) {
        lv_obj_align_to(rowSound, rowRootAccount, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 44);
        lv_obj_align_to(rowTimeZone, rowSound, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 44);
        lv_obj_align_to(rowExpertMode, rowTimeZone, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 44);
        lv_obj_align_to(rowAboutPrinter, rowFactoryReset, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 44);
    }
    switch (deviceModel - 1000) {
    case 3:
    case 15:
    case 17:
        lv_obj_add_flag(rowWired, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(listWifi, 20);
        lv_obj_set_y(listWifi, 20);
        lv_obj_set_height(listWifi, 350);
        break;
    case 4:
    case 13:
    case 14:
    case 16:
    case 18:
        lv_obj_clear_flag(rowWired, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(listWifi, 20);
        lv_obj_set_y(listWifi, 80);
        lv_obj_set_height(listWifi, 300);
        break;
    default:
        break;
    }
}

static void ui_event_Screen_Settings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        if (isFirstLoad != 0)
            isFirstLoad = 0;
        if (chosenTab == TAB_SYSTEM) {
            LeaveAccountTab();
        } else if (chosenTab == TAB_NETWORK) {
            LeaveAccountTab();
            lv_timer_t *timer = lv_timer_create(AskForNetworksLater, 100, NULL);
            lv_timer_set_repeat_count(timer, 1);
        } else if (chosenTab == TAB_ACCOUNT) {
            ShowRegionHint(0);
            OpenAccountTab();
        } else {
            LeaveAccountTab();
        }
        lv_timer_t *timer = lv_timer_create(AskForSettings, 200, NULL);
        lv_timer_set_repeat_count(timer, 1);
        isShown = true;
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        isShown = false;
        isOnAccountTab = false;
        HideNightHint();
    }
}

static void ui_event_buttonHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_PRINT_HOME);
    }
}

static void ui_event_buttonAxisMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_AXIS_MOVE);
}

static void ui_event_buttonFiles(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_FILE_MANAGE);
    }
}

static void ui_event_imageSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        PlayTouchTone(1);
}

static void ui_event_buttonService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_CUSTOMER_SERVICE);
    }
}

static void ui_event_tab(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        unsigned short tab = (unsigned short)(unsigned int)lv_event_get_user_data(e);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2248", "%c", tab);
        switch (tab) {
        case '0':
            LeaveAccountTab();
            ShowTab(TAB_GENERAL);
            break;
        case '1': {
            ShowTab(TAB_NETWORK);
            LeaveAccountTab();
            lv_timer_t *timer = lv_timer_create(AskForNetworksLater, 100, NULL);
            lv_timer_set_repeat_count(timer, 1);
            break;
        }
        case '2':
            LeaveAccountTab();
            ShowTab(TAB_SYSTEM);
            break;
        case '3':
            if (isOnAccountTab)
                return;
            ShowTab(TAB_ACCOUNT);
            ShowRegionHint(0);
            OpenAccountTab();
            break;
        default:
            LeaveAccountTab();
            ShowTab(TAB_GENERAL);
            break;
        }
    }
}

static void ui_event_rowCamera(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_CAMERA_SETTINGS);
        CmdGetVideoSwitch();
        CmdGetVideoFrameRate();
        CmdGetVideoInterval();
        CmdGetVideoLocation();
    }
}

static void ui_event_brightness(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        int percent = systemState.lightValue;
        if (target == buttonDarker) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2308", "light value down, current lightvalue:%d",
                     percent);
            percent -= 10;
            if (percent <= 10)
                percent = 10;
            char text[5] = {0};
            snprintf(text, sizeof(text), "e%d", percent);
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, strlen(text), text);
        }
        if (target == buttonBrighter) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2320", "light value up, current lightvalue:%d", percent);
            percent += 10;
            if (percent > 99)
                percent = 100;
            char text[5] = {0};
            snprintf(text, sizeof(text), "e%d", percent);
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, strlen(text), text);
        }
    }
}

static void ui_event_dropdownSleep(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        unsigned short selected = lv_dropdown_get_selected(dropdownSleep);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2342", "screen_save_value set %d", selected);
        switch (selected) {
        case 0:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "b3");
            break;
        case 1:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "b5");
            break;
        case 2:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 4, "b120");
            break;
        default:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "b3");
            break;
        }
        if (listGeneral != NULL && !lv_obj_has_flag(listGeneral, LV_OBJ_FLAG_SCROLLABLE))
            lv_obj_add_flag(listGeneral, LV_OBJ_FLAG_SCROLLABLE);
    } else if (code == LV_EVENT_READY) {
        if (isSleepListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        isSleepListStyled++;
        if (styleSleepChosen.prop_cnt > 1) {
            lv_style_reset(&styleSleepChosen);
        } else {
            lv_style_init(&styleSleepChosen);
        }
        lv_style_set_radius(&styleSleepChosen, 0);
        lv_style_set_bg_color(&styleSleepChosen, lv_color_hex(0x17CC5F));
        lv_style_set_bg_grad_dir(&styleSleepChosen, LV_GRAD_DIR_NONE);
        lv_style_set_bg_opa(&styleSleepChosen, 255);
        lv_style_set_border_color(&styleSleepChosen, lv_color_hex(0x17CC5F));
        lv_style_set_border_width(&styleSleepChosen, 0);
        lv_style_set_text_color(&styleSleepChosen, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleSleepChosen, lv_font25.font);
        lv_obj_add_style(list, &styleSleepChosen, LV_PART_SELECTED | LV_STATE_FOCUSED);
        lv_obj_add_style(list, &styleSleepChosen, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_add_style(list, &styleSleepChosen, LV_PART_SELECTED | LV_STATE_CHECKED);
        if (styleSleepList.prop_cnt > 1) {
            lv_style_reset(&styleSleepList);
        } else {
            lv_style_init(&styleSleepList);
        }
        lv_style_set_radius(&styleSleepList, 0);
        lv_style_set_bg_color(&styleSleepList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&styleSleepList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&styleSleepList, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleSleepList, 255);
        lv_style_set_border_color(&styleSleepList, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleSleepList, 0);
        lv_style_set_text_color(&styleSleepList, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleSleepList, lv_font25.font);
        lv_style_set_max_height(&styleSleepList, 150);
        lv_obj_add_style(list, &styleSleepList, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (styleSleepScrollbar.prop_cnt > 1) {
            lv_style_reset(&styleSleepScrollbar);
        } else {
            lv_style_init(&styleSleepScrollbar);
        }
        lv_style_set_radius(&styleSleepScrollbar, 3);
        lv_style_set_bg_grad_color(&styleSleepScrollbar, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&styleSleepScrollbar, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleSleepScrollbar, 0);
        lv_obj_add_style(list, &styleSleepScrollbar, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    } else if (code == LV_EVENT_CANCEL) {
        if (listGeneral != NULL && !lv_obj_has_flag(listGeneral, LV_OBJ_FLAG_SCROLLABLE))
            lv_obj_add_flag(listGeneral, LV_OBJ_FLAG_SCROLLABLE);
    } else if (code == LV_EVENT_PRESSED && listGeneral != NULL) {
        lv_obj_clear_flag(listGeneral, LV_OBJ_FLAG_SCROLLABLE);
    }
}

static void ui_event_dropdownLanguage(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_CHANGE_LANGUAGE);
    if (code == LV_EVENT_READY && lv_dropdown_get_list(target) != NULL)
        lv_obj_add_flag(lv_dropdown_get_list(target), LV_OBJ_FLAG_HIDDEN);
}

void ui_event_list(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED)
        PlayTouchTone(1);
    if (code == LV_EVENT_READY) {
        if (isListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        isListStyled++;
        if (styleListChosen.prop_cnt > 1) {
            lv_style_reset(&styleListChosen);
        } else {
            lv_style_init(&styleListChosen);
        }
        lv_style_set_radius(&styleListChosen, 0);
        lv_style_set_bg_color(&styleListChosen, lv_color_make(23, 204, 95));
        lv_style_set_bg_grad_color(&styleListChosen, lv_color_make(23, 204, 95));
        lv_style_set_bg_grad_dir(&styleListChosen, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleListChosen, 255);
        lv_style_set_border_color(&styleListChosen, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleListChosen, 0);
        lv_style_set_text_color(&styleListChosen, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleListChosen, lv_font25.font);
        lv_obj_add_style(list, &styleListChosen, LV_PART_SELECTED | LV_STATE_DEFAULT);
        if (styleList.prop_cnt > 1) {
            lv_style_reset(&styleList);
        } else {
            lv_style_init(&styleList);
        }
        lv_style_set_radius(&styleList, 0);
        lv_style_set_bg_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&styleList, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleList, 255);
        lv_style_set_border_color(&styleList, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleList, 0);
        lv_style_set_text_color(&styleList, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleList, lv_font25.font);
        lv_style_set_max_height(&styleList, 150);
        lv_obj_add_style(list, &styleList, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (styleListScrollbar.prop_cnt > 1) {
            lv_style_reset(&styleListScrollbar);
        } else {
            lv_style_init(&styleListScrollbar);
        }
        lv_style_set_radius(&styleListScrollbar, 3);
        lv_style_set_bg_color(&styleListScrollbar, lv_color_make(0, 255, 0));
        lv_style_set_bg_grad_color(&styleListScrollbar, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&styleListScrollbar, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleListScrollbar, 255);
        lv_obj_add_style(list, &styleListScrollbar, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

static void ui_event_rowTimeZone(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_TIMEZONE);
}

static void ui_event_switchUpdateReminder(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (lv_obj_has_state(switchUpdateReminder, LV_STATE_CHECKED)) {
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "o1");
        } else {
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "o0");
        }
    }
}

void ui_event_touchtone(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED && ui_Screen_Touchtone != NULL)
        LoadScreen(ui_Screen_Touchtone, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
}

static void ui_event_rowCloudLogin(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_DEVICE_BINDING);
}

static void Logout(void)
{
    PlayTouchTone(1);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2573", "log out cxyclound");
    SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 3, "61");
    CloseSelftestMsgbox();
    isWaiting = true;
    waitStart = lv_tick_get();
    SettingsForgetUser();
    ShowQrcodeLoading();
    ShowUserPanel(0);
    ShowWaiting(true);
    SetWaitingPos(40, 20);
    lv_timer_t *timer = lv_timer_create(StopWaiting, 15000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

static void CancelLogout(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void ui_event_buttonLogout(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2599", "user sure log out");
        void (*actions[2])(void) = {CancelLogout, Logout};
        ShowSelftestMsgbox(textAreYouSure[GetLanguage()], textIfYouLogOutYouWill[GetLanguage()],
                           textCancel_1[GetLanguage()], textLogout[GetLanguage()], actions);
    }
}

static void ui_event_dropdownRegion(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        int selected = lv_dropdown_get_selected(target);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2611", "setting Change the Serveroptions:%d", selected);
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowMsgbox(textYourConsentToThePrivacyPolicy[language], NULL, 1000, lv_scr_act());
            SetMsgboxClosed(OpenGeneralTab);
        } else {
            ShowRegionHint(0);
            if (!HasNetwork()) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2624", "settings network unconnected");
                ShowQrcodeState(QRCODE_FAILED);
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2629", "cloud server area mqttstate %d",
                         systemState.mqttState);
                if (GetConfig().serverOpt != 2) {
                    char item[10] = {0};
                    snprintf(item, sizeof(item), "p%d", selected + 1);
                    SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, item);
                }
                isWaiting = true;
                waitStart = lv_tick_get();
                ShowQrcodeState(QRCODE_LOADING);
                ShowWaiting(true);
                SetWaitingPos(40, 20);
                lv_timer_t *timer = lv_timer_create(StopWaiting, 15000, NULL);
                lv_timer_set_repeat_count(timer, 1);
            }
        }
    } else if (code == LV_EVENT_READY) {
        if (isRegionListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL)
            return;
        isRegionListStyled++;
        lv_obj_set_style_text_color(list, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(list, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(list, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(list, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(list, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(list, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(list, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x17CC5F), LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x17CC5F), LV_PART_SELECTED | LV_STATE_CHECKED);
    }
}

static void ui_event_buttonRegionHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (labelRegionHint != NULL && lv_obj_is_visible(labelRegionHint)) {
            ShowRegionHint(0);
        } else {
            ShowRegionHint(1);
        }
    }
}

static void ui_event_panelBind(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ShowRegionHint(0);
}

static void ui_event_buttonRefreshQrcode(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowMsgbox(textYourConsentToThePrivacyPolicy[language], NULL, 1000, lv_scr_act());
            SetMsgboxClosed(OpenGeneralTab);
            return;
        }
        GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "p");
        isWaiting = true;
        waitStart = lv_tick_get();
        ShowQrcodeState(QRCODE_LOADING);
        ShowWaiting(true);
        SetWaitingPos(40, 20);
        lv_timer_t *timer = lv_timer_create(StopWaiting, 15000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        if (buttonRefreshQrcode != NULL)
            lv_obj_add_flag(buttonRefreshQrcode, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_rowExportLog(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2739",
                     "exportlog page:machine state is print %d,don't start the print", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        ChangePage(PAGE_EXPORT_LOG);
    }
}

static void ui_event_rowFactoryReset(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2754",
                     "resetmachine page:machine state is print %d,don't start the print", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        ChangePage(PAGE_RESET_MACHINE);
    }
}

static void ui_event_rowAboutPrinter(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_ABOUT_DEVICE);
}

static void ui_event_rowSelfCheck(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
}

static void ui_event_rowRootAccount(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_ROOT_ACCOUNT_INFO);
}

static void ui_event_rowPrivacy(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        EnterPrivacyPage();
}

static void ui_event_rowChamberLight(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_SMART_LIGHT);
}

static void ui_event_switchNightUpdate(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        bool wasOn = lv_obj_has_state(switchNightUpdate, LV_STATE_CHECKED);
        if (wasOn) {
            lv_obj_clear_state(switchNightUpdate, LV_STATE_CHECKED);
        } else {
            lv_obj_add_state(switchNightUpdate, LV_STATE_CHECKED);
        }
        CmdSetDarkUpgrade(wasOn);
    }
}

static void ui_event_buttonNightHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (lv_obj_has_flag(panelNightHint, LV_OBJ_FLAG_HIDDEN)) {
            lv_obj_clear_flag(panelNightHint, LV_OBJ_FLAG_HIDDEN);
            if (imageNightHintArrow != NULL && buttonNightHelp != NULL)
                lv_obj_align_to(imageNightHintArrow, buttonNightHelp, LV_ALIGN_OUT_TOP_MID, 0, -4);
            if (labelNightHint != NULL && rowNightUpdate != NULL)
                lv_obj_align_to(labelNightHint, rowNightUpdate, LV_ALIGN_OUT_TOP_MID, 0, -13);
        } else {
            lv_obj_add_flag(panelNightHint, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ui_event_rowExpertMode(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_EXPERT_MODE);
}

static void ui_event_rowVersion(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_UPDATE_VERSION);
}

static void ui_event_imageCloseWifi(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        HideKeyboard();
        if (lv_layer_top() != NULL)
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
}

void SettingsLoad(void)
{
    LoadScreen(ui_Screen_Settings, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
}

static void ui_event_buttonConnect(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    WifiNetwork *network = lv_event_get_user_data(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        PlayTouchTone(1);
        if (network->state == 2) {
            char request[256] = {0};
            snprintf(request, sizeof(request), "2\t%s", lv_label_get_text(network->nameLabel));
            SetPrinterItem(UI_SET_WIFI_OPERATE, strlen(request), request);
            ShowWaiting(true);
            CmdGetNetworks();
        } else if (network->state == 1) {
            char request[256] = {0};
            snprintf(request, sizeof(request), "1\t%s", lv_label_get_text(network->nameLabel));
            SetPrinterItem(UI_SET_WIFI_OPERATE, strlen(request), request);
            ShowWaiting(true);
            CmdGetNetworks();
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2955", "hidden the msgbox,%p", shadeWifiDialog);
        lv_obj_add_flag(shadeWifiDialog, LV_OBJ_FLAG_HIDDEN);
        if (lv_layer_top() != NULL)
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        break;
    default:
        break;
    }
}

static void ui_event_buttonForget(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    WifiNetwork *network = lv_event_get_user_data(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        PlayTouchTone(1);
        if (network->state == 1 || network->state == 2) {
            char request[256] = {0};
            snprintf(request, sizeof(request), "3\t%s", lv_label_get_text(network->nameLabel));
            SetPrinterItem(UI_SET_WIFI_OPERATE, strlen(request), request);
            ShowWaiting(true);
            CmdGetNetworks();
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:2984", "hidden the msgbox,%p", shadeWifiDialog);
        lv_obj_add_flag(shadeWifiDialog, LV_OBJ_FLAG_HIDDEN);
        if (lv_layer_top() != NULL)
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        break;
    default:
        break;
    }
}

static void ui_event_shadeWifiDialog(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        PlayTouchTone(1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3003", "hidden the msgbox,%p", shadeWifiDialog);
        lv_obj_add_flag(shadeWifiDialog, LV_OBJ_FLAG_HIDDEN);
        if (lv_layer_top() != NULL)
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        break;
    default:
        break;
    }
}

void ShowWifiDialog(unsigned char known, lv_obj_t *line, WifiNetwork *network)
{
    unsigned char language = GetLanguage();
    if (shadeWifiDialog == NULL) {
        shadeWifiDialog = lv_obj_create(lv_layer_top());
        if (lv_layer_top() != NULL)
            lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(shadeWifiDialog, 800, 480);
        lv_obj_add_style(shadeWifiDialog, &style_box, LV_PART_MAIN | LV_STATE_DEFAULT);
        panelWifiDialog = lv_obj_create(shadeWifiDialog);
        lv_obj_set_size(panelWifiDialog, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_clear_flag(panelWifiDialog, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panelWifiDialog, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panelWifiDialog, lv_color_hex(0x3C3E42), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelWifiDialog, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panelWifiDialog, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panelWifiDialog, lv_color_hex(0x494949), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panelWifiDialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_layout(panelWifiDialog, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(panelWifiDialog, LV_FLEX_FLOW_COLUMN);
        buttonConnect = lv_btn_create(panelWifiDialog);
        lv_obj_set_size(buttonConnect, 96, 60);
        lv_obj_add_style(buttonConnect, &style_text26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(buttonConnect, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonConnect, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelConnect = lv_label_create(buttonConnect);
        if (!known) {
            lv_label_set_text(labelConnect, textDisconnect[language]);
        } else {
            lv_label_set_text(labelConnect, textConnect[language]);
        }
        lv_obj_set_style_text_color(labelConnect, lv_color_make(255, 255, 255), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelConnect, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(buttonConnect, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelConnect, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(labelConnect, LV_ALIGN_CENTER, 0, 0);
        FitLabel(labelConnect, lv_font24.font, 0, 0, 240, 0);
        lv_obj_update_layout(labelConnect);
        FitButton(buttonConnect, labelConnect, 5, 0, 96, 60);
        buttonForget = lv_btn_create(panelWifiDialog);
        lv_obj_set_size(buttonForget, 96, 60);
        lv_obj_add_style(buttonForget, &style_text26, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(buttonForget, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_shadow_width(buttonForget, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(buttonForget, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelForget = lv_label_create(buttonForget);
        lv_label_set_text(labelForget, textForget_1[language]);
        lv_obj_set_style_text_color(labelForget, lv_color_make(255, 255, 255), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelForget, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelForget, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(labelForget, LV_ALIGN_CENTER, 0, 0);
        FitLabel(labelForget, lv_font24.font, 0, 0, 240, 0);
        lv_obj_update_layout(labelForget);
        FitButton(buttonForget, labelForget, 5, 0, 96, 60);
        lv_obj_align_to(panelWifiDialog, line, LV_ALIGN_OUT_BOTTOM_RIGHT, -140, 0);
        lv_obj_add_event_cb(buttonConnect, ui_event_buttonConnect, LV_EVENT_ALL, network);
        lv_obj_add_event_cb(buttonForget, ui_event_buttonForget, LV_EVENT_ALL, network);
        lv_obj_add_event_cb(shadeWifiDialog, ui_event_shadeWifiDialog, LV_EVENT_ALL, NULL);
        dialogNetwork = network;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3089", "cur wifi ptr %p", network);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3094", "cur wifi ptr %p, last wifi ptr %p", network,
                 dialogNetwork);
        lv_obj_remove_event_cb_with_user_data(buttonConnect, ui_event_buttonConnect, dialogNetwork);
        lv_obj_remove_event_cb_with_user_data(buttonForget, ui_event_buttonForget, dialogNetwork);
        lv_obj_add_event_cb(buttonConnect, ui_event_buttonConnect, LV_EVENT_ALL, network);
        lv_obj_add_event_cb(buttonForget, ui_event_buttonForget, LV_EVENT_ALL, network);
        dialogNetwork = network;
    }
    if (lv_obj_has_flag(shadeWifiDialog, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_clear_flag(shadeWifiDialog, LV_OBJ_FLAG_HIDDEN);
        if (lv_layer_top() != NULL)
            lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        if (!known) {
            lv_label_set_text(labelConnect, textDisconnect[language]);
        } else {
            lv_label_set_text(labelConnect, textConnect[language]);
        }
        FitLabel(labelConnect, lv_font24.font, 0, 0, 240, 0);
        lv_obj_update_layout(labelConnect);
        FitButton(buttonConnect, labelConnect, 5, 0, 96, 60);
        lv_label_set_text(labelForget, textForget_1[language]);
        FitLabel(labelForget, lv_font24.font, 0, 0, 240, 0);
        lv_obj_update_layout(labelForget);
        FitButton(buttonForget, labelForget, 5, 0, 96, 60);
        lv_coord_t width = lv_obj_get_width(buttonConnect) > lv_obj_get_width(buttonForget)
                               ? lv_obj_get_width(buttonConnect)
                               : lv_obj_get_width(buttonForget);
        lv_obj_set_width(buttonConnect, width);
        lv_obj_set_width(buttonForget, width);
        if (panelWifiDialog != NULL && line != NULL)
            lv_obj_align_to(panelWifiDialog, line, LV_ALIGN_OUT_BOTTOM_RIGHT, -140, 0);
    }
}

static void ui_event_keyboard(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        int id = lv_btnmatrix_get_selected_btn(target);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3136", "keyboard input id: %d", id);
        const char *key = lv_btnmatrix_get_btn_text(target, lv_btnmatrix_get_selected_btn(target));
        if (key == NULL)
            return;
        if (strcmp(key, "abc") == 0) {
            lv_btnmatrix_set_map(target, keyMaps[1]);
        } else if (strcmp(key, "ABC") == 0) {
            lv_btnmatrix_set_map(target, keyMaps[0]);
        } else if (strcmp(key, "1#") == 0) {
            lv_btnmatrix_set_map(target, keyMaps[2]);
        } else if (strcmp(key, LV_SYMBOL_LEFT) == 0) {
            lv_textarea_cursor_left(lv_keyboard_get_textarea(target));
        } else if (strcmp(key, LV_SYMBOL_RIGHT) == 0) {
            lv_textarea_cursor_right(lv_keyboard_get_textarea(target));
        } else if (strcmp(key, LV_SYMBOL_BACKSPACE) == 0) {
            lv_textarea_del_char(lv_keyboard_get_textarea(target));
        } else if (strcmp(key, LV_SYMBOL_NEW_LINE) == 0) {
            if (lv_keyboard_get_textarea(target) == ui_Screen_SettingsPassword) {
                char request[104] = {0};
                strcat(request, "0\t");
                strcat(request, lv_textarea_get_text(ui_Screen_SettingsSsid));
                strcat(request, "\t");
                const char *password = lv_textarea_get_text(ui_Screen_SettingsPassword);
                if (password != NULL) {
                    if (*password == '\0') {
                        ShowMsgbox(textYourPasswordLengthMustBeBetween[GetLanguage()], NULL, 1000, lv_scr_act());
                        HideKeyboard();
                        return;
                    }
                    if (strlen(password) <= 7 && *password != '\0') {
                        ShowMsgbox(textPasswordLengthTooShort[GetLanguage()], NULL, 1000, lv_scr_act());
                        HideKeyboard();
                        return;
                    }
                    if (strlen(password) > 63) {
                        ShowMsgbox(textYourPasswordLengthMustBeBetween[GetLanguage()], NULL, 1000, lv_scr_act());
                        HideKeyboard();
                        return;
                    }
                    strcat(request, password);
                    SetPrinterItem(UI_SET_WIFI_OPERATE, strlen(request), request);
                    ShowWaiting(true);
                    CmdGetNetworks();
                } else {
                    ShowMsgbox(textYourPasswordLengthMustBeBetween[GetLanguage()], NULL, 1000, lv_scr_act());
                }
                HideKeyboard();
            }
        } else {
            const char *character = lv_btnmatrix_get_btn_text(target, id);
            lv_textarea_add_text(lv_keyboard_get_textarea(target), character);
        }
    }
}

static void ui_event_imageShowPassword(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        char picture[256] = {0};
        if (lv_textarea_get_password_mode(ui_Screen_SettingsPassword)) {
            lv_textarea_set_password_mode(ui_Screen_SettingsPassword, 0);
            snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "Visible.png");
            lv_img_set_src(imageShowPassword, picture);
        } else {
            lv_textarea_set_password_mode(ui_Screen_SettingsPassword, 1);
            snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "NotVisible.png");
            lv_img_set_src(imageShowPassword, picture);
        }
    }
}

static void ui_event_network(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    char unused __attribute__((unused)) = 0;
    if (code == LV_EVENT_CLICKED) {
        WifiNetwork *network = lv_event_get_user_data(e);
        pressedState = network->state;
        char *name = lv_label_get_text(network->nameLabel);
        if (name == NULL)
            return;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3252", "wifi name : %s, wifi type : %d", name, pressedState);
        switch (pressedState) {
        case 0:
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3258", "create the new network connect");
            ShowWifiConnect(lv_scr_act(), name, 0);
            break;
        case 1:
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3264", "create the wifidialog1");
            ShowWifiDialog(1, target, network);
            break;
        case 2:
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3270", "create the wifidialog2");
            ShowWifiDialog(0, target, network);
            break;
        case 3:
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3276", "create the hidden network connect");
            ShowWifiConnect(lv_scr_act(), "", 1);
            break;
        case 4: {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3282", "connect the open network");
            char request[256] = {0};
            snprintf(request, sizeof(request), "0\t%s\t%s", name, "");
            SetPrinterItem(UI_SET_WIFI_OPERATE, strlen(request), request);
            ShowWaiting(true);
            CmdGetNetworks();
            break;
        }
        default:
            logcImpl(3, "k1_horizontal_ui/ui_Screen_Settings.c:3291", "don't have suitable type");
            break;
        }
        return;
    } else {
        return;
    }
}

unsigned char WifiLevelToBars(short level) /* after calculateSignalLevel of Android 9, LICENSE.Apache-2.0 */
{
    int bars = 0;
    if (level <= -100) {
        bars = 0;
    } else if (level >= -55) {
        bars = 3;
    } else {
        float levels = 45.0f;
        float steps = 3.0f;
        bars = (int)((float)(level - -100) * steps / levels);
    }
    return (unsigned char)bars;
}

void SetWifiPicture(char *path, int bars)
{
    char picture[256] = {0};
    switch (bars) {
    case 0:
        snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "wifi_state_1.png");
        break;
    case 1:
        snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "wifi_state_2.png");
        break;
    case 2:
        snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "wifi_state_3.png");
        break;
    case 3:
        snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "wifi_state_4.png");
        break;
    default:
        snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "wifi_state_4.png");
        break;
    }
    strcpy(path, picture);
}

void SettingsShowNetworks(char *list, int length)
{
    LV_UNUSED(length);
    if (!isShown || listWifi == NULL)
        return;
    char name[60];
    char state[10] = {0};
    char level[10] = {0};
    char encryption[256] = {0};
    char unused1 __attribute__((unused)) = 0;
    unsigned char count = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3344", "get data : %s", list);
    char *line = strtok(list, "\t");
    lv_obj_clean(listWifi);
    memset(settingsNetworks, 0, sizeof(settingsNetworks));
    count = 0;
    while (line != NULL) {
        char unused2 __attribute__((unused)) = 0;
        int found = sscanf(line, "%[^\013]\013%[^\013]\013%[^\013]\013%[^\013]", name, state, level, encryption);
        if (found <= 2) {
            logcImpl(3, "k1_horizontal_ui/ui_Screen_Settings.c:3356", "explain the wifi data error,result count:%d",
                     found);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3360",
                 "wifi name : %s, type: %s, dis: %s, encryption_type: %s", name, state, level, encryption);
        if (count > 99)
            return;
        settingsNetworks[count] = MakeNetworkRow(listWifi, LV_ALIGN_TOP_LEFT, 0, 0);
        char picture[256] = {0};
        SetWifiPicture(picture, WifiLevelToBars(atoi(level)));
        switch (state[0]) {
        case '2': {
            lv_obj_align(settingsNetworks[count].nameLabel, LV_ALIGN_TOP_LEFT, 0, 0);
            lv_obj_align_to(settingsNetworks[count].ipLabel, settingsNetworks[count].nameLabel,
                            LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
            lv_label_set_text(settingsNetworks[count].nameLabel, name);
            lv_label_set_text_fmt(settingsNetworks[count].ipLabel, "IP:%s", wifiIp);
            lv_obj_set_style_text_color(settingsNetworks[count].nameLabel, lv_color_hex(0x17CC5F),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(settingsNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(settingsNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
            char tick[256] = {0};
            snprintf(tick, sizeof(tick), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
            lv_img_set_src(settingsNetworks[count].stateImage, tick);
            lv_img_set_src(settingsNetworks[count].levelImage, picture);
            settingsNetworks[count].state = 2;
            lv_obj_add_event_cb(settingsNetworks[count].button, ui_event_network, LV_EVENT_CLICKED,
                                &settingsNetworks[count]);
            count++;
            break;
        }
        case '1':
            lv_label_set_text(settingsNetworks[count].nameLabel, name);
            lv_obj_set_style_text_color(settingsNetworks[count].nameLabel, lv_color_hex(0xFFFFFF),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_add_flag(settingsNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
            lv_img_set_src(settingsNetworks[count].levelImage, picture);
            lv_obj_add_flag(settingsNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
            settingsNetworks[count].state = 1;
            lv_obj_add_event_cb(settingsNetworks[count].button, ui_event_network, LV_EVENT_CLICKED,
                                &settingsNetworks[count]);
            count++;
            break;
        case '0':
            lv_label_set_text(settingsNetworks[count].nameLabel, name);
            lv_obj_set_style_text_color(settingsNetworks[count].nameLabel, lv_color_hex(0xFFFFFF),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_img_set_src(settingsNetworks[count].levelImage, picture);
            lv_obj_add_flag(settingsNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
            if (strcmp(encryption, "[ESS]") == 0) {
                settingsNetworks[count].state = 4;
                lv_obj_add_flag(settingsNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
            } else {
                settingsNetworks[count].state = 0;
                lv_obj_clear_flag(settingsNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
                snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "lock.png");
                lv_img_set_src(settingsNetworks[count].stateImage, picture);
            }
            lv_obj_add_event_cb(settingsNetworks[count].button, ui_event_network, LV_EVENT_CLICKED,
                                &settingsNetworks[count]);
            count++;
            break;
        }
        line = strtok(NULL, "\t");
    }
    settingsNetworks[count] = MakeNetworkRow(listWifi, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_label_set_text(settingsNetworks[count].nameLabel, textOtherNetworks[GetLanguage()]);
    lv_obj_set_style_text_color(settingsNetworks[count].nameLabel, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(settingsNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(settingsNetworks[count].levelImage, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(settingsNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
    settingsNetworks[count].state = 3;
    lv_obj_add_event_cb(settingsNetworks[count].button, ui_event_network, LV_EVENT_CLICKED, &settingsNetworks[count]);
}

static void OpenGeneralTab(void)
{
    lv_event_send(buttonGeneral, LV_EVENT_CLICKED, "0");
}

void SettingsEmpty(int unused)
{
    LV_UNUSED(unused);
}

static WifiNetwork MakeNetworkRow(lv_obj_t *parent, lv_align_t align, lv_coord_t x, lv_coord_t y)
{
    WifiNetwork row = {0};
    lv_obj_t *button = lv_obj_create(parent);
    lv_obj_set_width(button, 670);
    lv_obj_set_height(button, 60);
    lv_obj_align(button, align, x, y);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    row.button = button;
    lv_obj_t *name = lv_label_create(button);
    lv_obj_set_width(name, LV_SIZE_CONTENT);
    lv_obj_set_height(name, LV_SIZE_CONTENT);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
    lv_label_set_text(name, "");
    lv_obj_set_style_text_color(name, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(name, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(name, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    row.nameLabel = name;
    lv_obj_t *ip = lv_label_create(button);
    lv_obj_set_width(ip, LV_SIZE_CONTENT);
    lv_obj_set_height(ip, LV_SIZE_CONTENT);
    lv_obj_align_to(ip, name, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
    lv_obj_add_flag(ip, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(ip, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(ip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_text_color(ip, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(ip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(ip, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(ip, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    row.ipLabel = ip;
    char picture[256] = {0};
    lv_obj_t *level = lv_img_create(button);
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "wifi_state_4.png");
    lv_img_set_src(level, &ui_img_shared_30x30_2);
    lv_obj_set_width(level, LV_SIZE_CONTENT);
    lv_obj_set_height(level, LV_SIZE_CONTENT);
    lv_obj_add_flag(level, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(level, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(level, LV_ALIGN_RIGHT_MID, -28, 0);
    row.levelImage = level;
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    lv_obj_t *state = lv_img_create(button);
    lv_obj_set_width(state, LV_SIZE_CONTENT);
    lv_obj_set_height(state, LV_SIZE_CONTENT);
    lv_obj_add_flag(state, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(state, LV_OBJ_FLAG_SCROLLABLE);
    lv_img_set_src(state, picture);
    lv_obj_align_to(state, level, LV_ALIGN_OUT_LEFT_MID, -28, 0);
    row.stateImage = state;
    return row;
}

static void ui_event_rowWired(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_NETWORK_INFO);
}

static void ui_event_wifiText(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_FOCUSED || code == LV_EVENT_CLICKED) {
        if (target == ui_Screen_SettingsSsid) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3632", "set the keyboard textarea to name");
            lv_obj_add_state(ui_Screen_SettingsSsid, LV_STATE_FOCUSED);
            lv_obj_clear_state(ui_Screen_SettingsPassword, LV_STATE_FOCUSED);
        } else if (target == ui_Screen_SettingsPassword) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3638", "set the keyboard textarea to password");
            lv_obj_clear_state(ui_Screen_SettingsSsid, LV_STATE_FOCUSED);
            lv_obj_add_state(ui_Screen_SettingsPassword, LV_STATE_FOCUSED);
        }
        lv_keyboard_set_textarea(ui_Screen_SettingsKeyboard, target);
    }
}

void SettingsSelectLanguage(int language)
{
    if (language < 0 || language > 10)
        return;
    const char *name = ChangelanguageGetName(language);
    if (name != NULL) {
        lv_dropdown_set_text(dropdownLanguage, name);
    } else {
        lv_dropdown_set_text(dropdownLanguage, "");
    }
}

void SettingsShowLanguage(void)
{
    ShowOwnLanguage();
    ChangelanguageShowLanguage();
    CameraListShowLanguage();
    CameraSettingsShowLanguage();
    AboutDeviceShowLanguage();
    ResetMachineShowLanguage();
    DevicebindingShowLanguage();
    UpdateversionShowLanguage();
    ExportlogShowLanguage();
    NetworkInfoShowLanguage();
    VersionCheckShowLanguage();
    RootAccountInfoShowLanguage();
    RootPolicyShowLanguage();
    SmartLightShowLanguage();
}

static void ShowOwnLanguage(void)
{
    unsigned char language = GetLanguage();
    char options[150] = {0};
    if (labelGeneral != NULL)
        lv_label_set_text(labelGeneral, textGeneral[language]);
    if (labelNetwork != NULL)
        lv_label_set_text(labelNetwork, textNetwork_1[language]);
    if (labelSystem != NULL)
        lv_label_set_text(labelSystem, textSystem[language]);
    if (labelAccount != NULL)
        lv_label_set_text(labelAccount, textAccount_2[language]);
    if (labelBrightness != NULL)
        lv_label_set_text(labelBrightness, textBrightness[language]);
    if (labelSleep != NULL)
        lv_label_set_text(labelSleep, textSleep[language]);
    if (dropdownSleep != NULL) {
        memset(options, 0, sizeof(options));
        sprintf(options, "3%s\n5%s\n120%s", textMinutes[language], textMinutes[language], textMinutes[language]);
        char selected = lv_dropdown_get_selected(dropdownSleep);
        lv_dropdown_clear_options(dropdownSleep);
        lv_dropdown_set_options(dropdownSleep, options);
        lv_dropdown_set_selected(dropdownSleep, selected);
    }
    if (labelLanguage != NULL)
        lv_label_set_text(labelLanguage, textLanguage[language]);
    if (labelTimeZone != NULL)
        lv_label_set_text(labelTimeZone, textTimeZone_2[language]);
    if (labelCloudLogin != NULL)
        lv_label_set_text(labelCloudLogin, textCrealityCloudLogin[language]);
    if (labelExportLog != NULL)
        lv_label_set_text(labelExportLog, textExportTheLog[language]);
    if (labelVersionTitle != NULL)
        lv_label_set_text(labelVersionTitle, textVersionChecking[language]);
    if (labelVersion != NULL) {
        memset(options, 0, sizeof(options));
        sprintf(options, "%s", firmwareVersion);
        lv_label_set_text(labelVersion, options);
    }
    if (labelTimeZone != NULL)
        lv_label_set_text(labelTimeZone, textTimeZone_2[language]);
    if (labelFactoryReset != NULL)
        lv_label_set_text(labelFactoryReset, textFactoryReset[language]);
    if (settingsLabelExpertMode != NULL)
        lv_label_set_text(settingsLabelExpertMode, textExpertMode[language]);
    if (labelAboutPrinter != NULL)
        lv_label_set_text(labelAboutPrinter, textAboutThisPrinter_1[language]);
    if (settingsLabelSelfCheck != NULL)
        lv_label_set_text(settingsLabelSelfCheck, textSelfCheck_1[language]);
    if (settingsLabelSelfCheck != NULL)
        lv_label_set_text(labelRootAccount, textRootAccount[language]);
    if (labelUpdateReminder != NULL)
        lv_label_set_text(labelUpdateReminder, textUpdateReminder[language]);
    if (settingsLabelWired != NULL)
        lv_label_set_text(settingsLabelWired, textLocalAreaConnection[language]);
    if (settingsLabelWiredState != NULL)
        lv_label_set_text(settingsLabelWiredState, textNotConnected[language]);
    if (ui_Screen_SettingsSsid != NULL)
        lv_textarea_set_placeholder_text(ui_Screen_SettingsSsid, textWiFiName[language]);
    if (ui_Screen_SettingsPassword != NULL)
        lv_textarea_set_placeholder_text(ui_Screen_SettingsPassword, textPleaseEnterYourPassword[language]);
    if (labelWifiTitle != NULL)
        lv_label_set_text(labelWifiTitle, textNetworkConnections[language]);
    if (labelCamera != NULL)
        lv_label_set_text(labelCamera, textCamera[language]);
    if (labelForget != NULL)
        lv_label_set_text(labelForget, textForget_1[language]);
    if (labelPrivacy != NULL)
        lv_label_set_text(labelPrivacy, textPrivacyPolicy[language]);
    if (settingsLabelSound != NULL)
        lv_label_set_text(settingsLabelSound, textPromptSoundEffect[language]);
    if (labelLogout != NULL) {
        lv_label_set_text(labelLogout, textLogout[language]);
        if (strlen(textLogout[language]) > 7) {
            lv_obj_set_width(buttonLogout, 186);
        } else {
            lv_obj_set_width(buttonLogout, 116);
        }
    }
    if (labelUserName != NULL)
        lv_label_set_text(labelUserName, "");
    if (labelRegion != NULL)
        lv_label_set_text(labelRegion, textRegion[language]);
    if (dropdownRegion != NULL) {
        memset(options, 0, sizeof(options));
        if (GetConfig().serverOpt == 2) {
            sprintf(options, "%s",
                    GetConfig().serverLocal == 1 ? textChinasMainland[language] : textInternational[language]);
        } else {
            snprintf(options, sizeof(options), "%s\n%s", textChinasMainland[language], textInternational[language]);
        }
        char selected = lv_dropdown_get_selected(dropdownRegion);
        lv_dropdown_clear_options(dropdownRegion);
        lv_dropdown_set_options(dropdownRegion, options);
        lv_dropdown_set_selected(dropdownRegion, GetConfig().serverOpt != 2 ? (unsigned short)selected : 0);
    }
    SetBindHint(textUseTheCrealityCloudAppTo_3[language]);
    if (labelNoInternet != NULL)
        lv_label_set_text(labelNoInternet, textPleaseCheckYourInternetConnection[language]);
    if (labelRegionHint != NULL)
        lv_label_set_text(labelRegionHint, textYourPrintersRegionMustMatchYour[language]);
    if (labelChamberLight != NULL)
        lv_label_set_text(labelChamberLight, textChamberLight[language]);
    if (labelNightUpdate != NULL) {
        lv_label_set_text(labelNightUpdate, textNighttimeAutomaticUpgrade[language]);
        if (buttonNightHelp != NULL)
            lv_obj_align_to(buttonNightHelp, labelNightUpdate, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
    if (labelNightHint != NULL)
        lv_label_set_text(labelNightHint, textWhenEnabledTheSystemAutoUpdates[language]);
}

static void ui_event_shadeAddress(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_add_flag(shadeAddress, LV_OBJ_FLAG_HIDDEN);
        if (lv_layer_top() != NULL)
            lv_obj_clear_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
}

static void ShowAddresses(const lv_obj_t *line)
{
    unsigned char language = GetLanguage();
    LV_UNUSED(language);
    if (shadeAddress == NULL) {
        shadeAddress = lv_obj_create(lv_layer_top());
        if (lv_layer_top() != NULL)
            lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(shadeAddress, 800, 480);
        lv_obj_add_style(shadeAddress, &style_box, LV_PART_MAIN | LV_STATE_DEFAULT);
        settingsLabelAddress = lv_label_create(shadeAddress);
        lv_obj_set_size(settingsLabelAddress, 308, 86);
        lv_obj_align_to(settingsLabelAddress, line, LV_ALIGN_OUT_LEFT_BOTTOM, 0, 108);
        lv_label_set_text(settingsLabelAddress, "");
        lv_obj_set_style_bg_color(settingsLabelAddress, lv_color_hex(0x3C3E42), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(settingsLabelAddress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(settingsLabelAddress, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelIp = lv_label_create(settingsLabelAddress);
        lv_obj_set_width(labelIp, LV_SIZE_CONTENT);
        lv_obj_set_height(labelIp, LV_SIZE_CONTENT);
        lv_obj_set_style_text_color(labelIp, lv_color_make(255, 255, 255), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelIp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(labelIp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(labelIp, LV_ALIGN_TOP_MID, 0, 8);
        lv_label_set_text(labelIp, "IP:");
        settingsLabelMac = lv_label_create(settingsLabelAddress);
        lv_obj_set_width(settingsLabelMac, LV_SIZE_CONTENT);
        lv_obj_set_height(settingsLabelMac, LV_SIZE_CONTENT);
        lv_label_set_text(settingsLabelMac, "MAC:");
        lv_obj_set_style_text_color(settingsLabelMac, lv_color_make(255, 255, 255), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(settingsLabelMac, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(settingsLabelMac, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align(settingsLabelMac, LV_ALIGN_BOTTOM_MID, 0, -8);
        lv_obj_add_event_cb(shadeAddress, ui_event_shadeAddress, LV_EVENT_ALL, NULL);
    }
    if (lv_obj_has_flag(shadeAddress, LV_OBJ_FLAG_HIDDEN)) {
        lv_obj_clear_flag(shadeAddress, LV_OBJ_FLAG_HIDDEN);
        if (lv_layer_top() != NULL)
            lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
}

void ui_event_addresses(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        ShowAddresses(target);
        CmdGetWifiState();
    }
}

void SettingsShowIp(const char *ip, int unused)
{
    LV_UNUSED(unused);
    if (ip != NULL) {
        for (int i = 0; i <= 99; i++) {
            if (settingsNetworks[i].state == 2) {
                lv_label_set_text_fmt(settingsNetworks[i].ipLabel, "IP:%s", ip);
                break;
            }
        }
        for (int i = 0; i <= 99; i++) {
            if (selftestNetworks[i].state == 2) {
                lv_label_set_text_fmt(selftestNetworks[i].ipLabel, "IP:%s", ip);
                break;
            }
        }
    }
}

void SettingsShowVersion(const char *version)
{
    if (version != NULL)
        lv_label_set_text(labelVersion, version);
}

void SettingsShowBrightness(int percent)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:3974", "refresh lightvalue is %d", percent);
    if (percent <= 9) {
        percent = 10;
        char text[5] = {0};
        snprintf(text, sizeof(text), "e%d", percent);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, strlen(text), text);
    }
    if (percent == 10)
        lv_obj_set_style_bg_img_src(buttonDarker, &ui_img_Settings_151x52_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (percent > 100) {
        percent = 100;
        char text[5] = {0};
        snprintf(text, sizeof(text), "e%d", percent);
        SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, strlen(text), text);
    }
    if (percent == 100)
        lv_obj_set_style_bg_img_src(buttonBrighter, &ui_img_Settings_151x52_3, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (percent <= 99 && percent > 10) {
        lv_obj_set_style_bg_img_src(buttonBrighter, &ui_img_Settings_151x52_4, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_img_src(buttonDarker, &ui_img_Settings_151x52_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

void SettingsShowScreensaver(int minutes)
{
    if (dropdownSleep != NULL) {
        switch (minutes) {
        case 3:
            lv_dropdown_set_selected(dropdownSleep, 0);
            break;
        case 5:
            lv_dropdown_set_selected(dropdownSleep, 1);
            break;
        case 120:
            lv_dropdown_set_selected(dropdownSleep, 2);
            break;
        default:
            lv_dropdown_set_selected(dropdownSleep, 0);
            break;
        }
    }
}

void SettingsShowNewVersion(bool there)
{
    settingsVersionFlag--;
    if (settingsVersionFlag < 0)
        settingsVersionFlag = 0;
    if (there) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4026", "find new version");
        lv_obj_clear_flag(labelNewVersion, LV_OBJ_FLAG_HIDDEN);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4031", "don't find new version");
        lv_obj_add_flag(labelNewVersion, LV_OBJ_FLAG_HIDDEN);
    }
    VersionCheckShowNew(there);
}

void SettingsShowWired(bool connected)
{
    if (connected) {
        lv_label_set_text(settingsLabelWiredState, textConnected[GetLanguage()]);
    } else {
        lv_label_set_text(settingsLabelWiredState, textNotConnected[GetLanguage()]);
    }
}

void SettingsShowUpgradeRemind(int on)
{
    if (on != 0) {
        if (!lv_obj_has_state(switchUpdateReminder, LV_STATE_CHECKED))
            lv_obj_add_state(switchUpdateReminder, LV_STATE_CHECKED);
    } else if (lv_obj_has_state(switchUpdateReminder, LV_STATE_CHECKED)) {
        lv_obj_clear_state(switchUpdateReminder, LV_STATE_CHECKED);
    }
}

void SettingsShowSound(int on)
{
    if (settingsSwitchSound == NULL)
        return;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4067", "Voiceflag state:%d", on);
    if (on != 0) {
        if (!lv_obj_has_state(settingsSwitchSound, LV_STATE_CHECKED))
            lv_obj_add_state(settingsSwitchSound, LV_STATE_CHECKED);
    } else if (lv_obj_has_state(settingsSwitchSound, LV_STATE_CHECKED)) {
        lv_obj_clear_state(settingsSwitchSound, LV_STATE_CHECKED);
    }
}

void SettingsShowDarkUpgrade(bool on)
{
    if (switchNightUpdate == NULL)
        return;
    if (on) {
        if (!lv_obj_has_state(switchNightUpdate, LV_STATE_CHECKED))
            lv_obj_add_state(switchNightUpdate, LV_STATE_CHECKED);
    } else if (lv_obj_has_state(switchNightUpdate, LV_STATE_CHECKED)) {
        lv_obj_clear_state(switchNightUpdate, LV_STATE_CHECKED);
    }
}

void StartDropbear(void)
{
    if (access(FileManagerGetUserAgreeRootPath(), F_OK) == 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4100", "has rootagree file, start the S50dropbear server");
        system("/etc/init.d/dropbear restart");
    }
}

static void ShowRegionHint(char on)
{
    if (on != 0) {
        if (imageRegionHintArrow != NULL)
            lv_obj_clear_flag(imageRegionHintArrow, LV_OBJ_FLAG_HIDDEN);
        if (labelRegionHint != NULL)
            lv_obj_clear_flag(labelRegionHint, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (imageRegionHintArrow != NULL)
            lv_obj_add_flag(imageRegionHintArrow, LV_OBJ_FLAG_HIDDEN);
        if (labelRegionHint != NULL)
            lv_obj_add_flag(labelRegionHint, LV_OBJ_FLAG_HIDDEN);
    }
}

void SettingsShowUser(bool result, CloudUser user)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4129", "setting get user info reslut: %d", result);
    if (!result) {
        ShowUserPanel(0);
        SettingsShowQrcode();
        SettingsForgetUser();
        return;
    }
    hasUser = true;
    if (isWaiting) {
        ShowWaiting(false);
        isWaiting = false;
    }
    ShowUserPanel(1);
    if (labelUserName != NULL)
        lv_label_set_text_fmt(labelUserName, "%s", user.name);
    if (labelUserId != NULL)
        lv_label_set_text_fmt(labelUserId, "ID:%s", user.id);
    if (imagePortrait != NULL) {
        char picture[256] = {0};
        snprintf(picture, sizeof(picture), "%s:%s", "S", user.picture);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4161", "UserImg path: %s", picture);
        lv_obj_clear_flag(imagePortrait, LV_OBJ_FLAG_HIDDEN);
        lv_img_set_src(imagePortrait, picture);
        lv_obj_update_layout(imagePortrait);
        lv_coord_t width = lv_obj_get_width(imagePortrait);
        lv_coord_t height = lv_obj_get_height(imagePortrait);
        if (width > 0 && height > 0) {
            int scale = 32512 / width;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4170", "Img width: %d,height:%d, scale:%d", width,
                     height, scale);
            lv_img_set_zoom(imagePortrait, scale);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4175", "Img width: %d,height:%d", width, height);
        lv_obj_add_flag(imagePortrait, LV_OBJ_FLAG_HIDDEN);
    }
}

void SettingsShowServerOption(int option)
{
    char options[150] = {0};
    unsigned char language = GetLanguage();
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4186", "setting Change Server Option:%d", option);
    if (GetConfig().serverOpt == 2) {
        sprintf(options, "%s",
                GetConfig().serverLocal == 1 ? textChinasMainland[language] : textInternational[language]);
    } else {
        snprintf(options, sizeof(options), "%s\n%s", textChinasMainland[language], textInternational[language]);
    }
    if (dropdownRegion != NULL) {
        lv_dropdown_clear_options(dropdownRegion);
        lv_dropdown_set_options(dropdownRegion, options);
        lv_dropdown_set_selected(dropdownRegion,
                                 GetConfig().serverOpt != 2 ? (unsigned short)((unsigned short)option - 1) : 0);
    }
}

void SettingsShowQrcode(void)
{
    ShowUserPanel(0);
    if (systemState.mqttState != 0) {
        if (isWaiting) {
            ShowWaiting(false);
            isWaiting = false;
        }
        SystemConfig config1 = GetConfig();
        SystemConfig config2 = GetConfig();
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4213", "setting device qrcode info:%s %s", config1.dn,
                 config2.deviceMac);
        char url[80] = {0};
        SystemConfig config3 = GetConfig();
        snprintf(url, sizeof(url), "https://qr.creality.com/scan-code?n=%s&e=%d", config3.dn, GetLoginSite());
        if (qrcodeBind != NULL) {
            lv_qrcode_update(qrcodeBind, url, strlen(url));
            lv_obj_clear_flag(qrcodeBind, LV_OBJ_FLAG_HIDDEN);
        }
        ShowQrcodeState(QRCODE_SHOWN);
    } else {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_Settings.c:4229", "setting device qrcode not exist");
        if (!isOnAccountTab)
            return;
        if (isWaiting)
            return;
        ShowQrcodeState(QRCODE_FAILED);
    }
}

static void StopWaiting(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    int waited = lv_tick_get() - waitStart;
    if (isWaiting && waited > 13999) {
        ShowWaiting(false);
        isWaiting = false;
        SettingsShowQrcode();
    }
}

static void ShowQrcodeLoading(void)
{
    ShowQrcodeState(QRCODE_LOADING);
}

void SettingsSetNetwork(bool wifi, bool wired)
{
    if (wired) {
        networkBits = networkBits | NETWORK_WIRED;
    } else {
        unsigned char wiredBit = NETWORK_WIRED;
        networkBits = networkBits & ~wiredBit;
    }
    if (wifi) {
        networkBits = networkBits | NETWORK_WIFI;
    } else {
        unsigned char wifiBit = NETWORK_WIFI;
        networkBits = networkBits & ~wifiBit;
    }
}

bool HasNetwork(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4278", "network state bits %0x",
             networkBits & (NETWORK_WIRED | NETWORK_WIFI));
    return (networkBits & (NETWORK_WIRED | NETWORK_WIFI)) > 0;
}

void SettingsSearchNetworks(bool search)
{
    if (IsPrintIdle() && search)
        CmdGetNetworks();
}

static void SetBindHint(const char *text)
{
    if (text == NULL || labelBindHint == NULL)
        return;
    lv_label_set_text(labelBindHint, text);
    lv_obj_update_layout(labelBindHint);
    if (panelNoInternet != NULL)
        lv_obj_align_to(panelNoInternet, labelBindHint, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
}

static void ShowQrcodeState(int state)
{
    ShowUserPanel(0);
    const char *hint = "";
    unsigned char language = GetLanguage();
    switch (state) {
    case QRCODE_LOADING:
        hint = textLoadingPleaseWait[language];
        if (panelNoInternet != NULL)
            lv_obj_clear_flag(panelNoInternet, LV_OBJ_FLAG_HIDDEN);
        if (labelBindHint != NULL)
            lv_obj_clear_flag(labelBindHint, LV_OBJ_FLAG_HIDDEN);
        if (imageNoQrcode != NULL)
            lv_obj_clear_flag(imageNoQrcode, LV_OBJ_FLAG_HIDDEN);
        if (buttonRefreshQrcode != NULL)
            lv_obj_add_flag(buttonRefreshQrcode, LV_OBJ_FLAG_HIDDEN);
        if (qrcodeBind != NULL)
            lv_obj_add_flag(qrcodeBind, LV_OBJ_FLAG_HIDDEN);
        break;
    case QRCODE_SHOWN:
        if (panelNoInternet != NULL)
            lv_obj_add_flag(panelNoInternet, LV_OBJ_FLAG_HIDDEN);
        if (imageNoQrcode != NULL)
            lv_obj_add_flag(imageNoQrcode, LV_OBJ_FLAG_HIDDEN);
        if (qrcodeBind != NULL)
            lv_obj_clear_flag(qrcodeBind, LV_OBJ_FLAG_HIDDEN);
        if (buttonRefreshQrcode != NULL)
            lv_obj_add_flag(buttonRefreshQrcode, LV_OBJ_FLAG_HIDDEN);
        hint = textUseTheCrealityCloudAppTo_3[language];
        break;
    default:
        hint = textOppsWeCouldntRefreshTheQR[language];
        if (panelNoInternet != NULL)
            lv_obj_clear_flag(panelNoInternet, LV_OBJ_FLAG_HIDDEN);
        if (labelBindHint != NULL)
            lv_obj_clear_flag(labelBindHint, LV_OBJ_FLAG_HIDDEN);
        if (imageNoQrcode != NULL)
            lv_obj_clear_flag(imageNoQrcode, LV_OBJ_FLAG_HIDDEN);
        if (buttonRefreshQrcode != NULL)
            lv_obj_clear_flag(buttonRefreshQrcode, LV_OBJ_FLAG_HIDDEN);
        if (qrcodeBind != NULL)
            lv_obj_add_flag(qrcodeBind, LV_OBJ_FLAG_HIDDEN);
        break;
    }
    SetBindHint(hint);
}

void SettingsShowKeyboard(void)
{
    if (ui_Screen_SettingsWifiPanel != NULL) {
        lv_obj_clear_flag(ui_Screen_SettingsWifiPanel, LV_OBJ_FLAG_HIDDEN);
        if (ui_Screen_SettingsKeyboard != NULL)
            lv_btnmatrix_set_map(ui_Screen_SettingsKeyboard, keyMaps[1]);
        BlockSideBarBySettings();
        HideSideBar();
    }
}

static void HideKeyboard(void)
{
    if (ui_Screen_SettingsWifiPanel != NULL) {
        lv_obj_add_flag(ui_Screen_SettingsWifiPanel, LV_OBJ_FLAG_HIDDEN);
        FreeSideBarFromSettings();
        ShowSideBar();
    }
}

void SettingsOpenAccount(void)
{
    if (buttonAccount != NULL)
        lv_event_send(buttonAccount, LV_EVENT_CLICKED, "3");
}

int GetLoginSite(void)
{
    int site;
    switch (GetConfig().deploySetting) {
    case 0:
        site = 1;
        break;
    case 1:
        site = 2;
        break;
    case 2:
        site = 3;
        break;
    case 3:
        site = 4;
        break;
    case 4:
        site = 5;
        break;
    case 5:
        site = 1;
        break;
    case 6:
        site = 1;
        break;
    default:
        site = 2;
        break;
    }
    return site;
}

static void OpenAccountTab(void)
{
    isOnAccountTab = true;
    if (uiStart.agreePrivacy == 0) {
        int language = GetLanguage();
        ShowMsgbox(textYourConsentToThePrivacyPolicy[language], NULL, 1000, lv_scr_act());
        SetMsgboxClosed(OpenGeneralTab);
        return;
    }
    if (!HasNetwork()) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_Settings.c:4460", "network disconnected");
        ShowQrcodeState(QRCODE_FAILED);
    } else if (systemState.mqttState != 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4469", "tab account mqtt connected");
        isWaiting = true;
        waitStart = lv_tick_get();
        if (!SettingsHasUser()) {
            if (hasAskedForAccount) {
                ShowQrcodeState(QRCODE_SHOWN);
            } else {
                hasAskedForAccount = true;
                ShowQrcodeState(QRCODE_LOADING);
                ShowWaiting(true);
                SetWaitingPos(40, 20);
                lv_timer_t *timer = lv_timer_create(StopWaiting, 15000, NULL);
                lv_timer_set_repeat_count(timer, 1);
            }
        }
    } else {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_Settings.c:4490", "tab account mqtt disconnected");
        ShowQrcodeState(QRCODE_FAILED);
    }
    lv_timer_t *timer = lv_timer_create(AskForAccount, 100, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

static void AskForNetworks(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Settings.c:4501", "wait wifi refresh");
    CmdGetWifiState();
    CmdGetNetworks();
    ShowWaiting(true);
}

static void LeaveAccountTab(void)
{
    isOnAccountTab = false;
}

static void ShowTab(int tab)
{
    lv_obj_t *panel = NULL;
    lv_obj_t *button = NULL;
    lv_obj_t *label = NULL;
    HideNightHint();
    switch (tab) {
    case TAB_NETWORK:
        panel = panelNetwork;
        button = buttonNetwork;
        label = labelNetwork;
        break;
    case TAB_SYSTEM:
        panel = panelSystem;
        button = buttonSystem;
        label = labelSystem;
        break;
    case TAB_ACCOUNT:
        panel = panelAccount;
        button = buttonAccount;
        label = labelAccount;
        break;
    default:
        panel = panelGeneral;
        button = buttonGeneral;
        label = labelGeneral;
        break;
    }
    if (panel == shownPanel)
        return;
    if (shownPanel != NULL && panel != shownPanel)
        lv_obj_add_flag(shownPanel, LV_OBJ_FLAG_HIDDEN);
    if (panel != shownPanel)
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_HIDDEN);
    if (shownButton != NULL && button != shownButton)
        lv_obj_set_style_bg_img_opa(shownButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (button != shownButton)
        lv_obj_set_style_bg_img_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (shownLabel != NULL && label != shownLabel)
        lv_obj_set_style_text_color(shownLabel, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (label != shownLabel)
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    shownPanel = panel;
    chosenTab = tab;
    shownLabel = label;
    shownButton = button;
}

static void AskForSettings(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 1, "a");
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 1, "9");
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 1, "e");
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 1, "b");
    GetPrinterItem(UI_GET_DEVICE_ALL_INFO, 1, "\0");
    CmdGetWifiState();
    CmdGetSmartLight();
}

static void AskForNetworksLater(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    AskForNetworks();
}

static void AskForAccount(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "p");
    if (systemState.mqttState != 0)
        GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "6");
}

static void ShowUserPanel(char on)
{
    if (on != 0) {
        if (panelUser != NULL)
            lv_obj_clear_flag(panelUser, LV_OBJ_FLAG_HIDDEN);
        if (panelBind != NULL)
            lv_obj_add_flag(panelBind, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (panelUser != NULL)
            lv_obj_add_flag(panelUser, LV_OBJ_FLAG_HIDDEN);
        if (panelBind != NULL)
            lv_obj_clear_flag(panelBind, LV_OBJ_FLAG_HIDDEN);
    }
}

bool SettingsHasUser(void)
{
    return hasUser;
}

void SettingsForgetUser(void)
{
    hasUser = false;
}

int HasDeviceName(void)
{
    char isThere = 0;
    SystemConfig config = GetConfig();
    if (strlen(config.dn) != 0)
        isThere = 1;
    return isThere;
}

static void HideNightHint(void)
{
    if (panelNightHint != NULL && !lv_obj_has_flag(panelNightHint, LV_OBJ_FLAG_HIDDEN))
        lv_obj_add_flag(panelNightHint, LV_OBJ_FLAG_HIDDEN);
}
