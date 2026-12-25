/* What the printer is: model, versions, serial numbers, storage. A hidden panel starts the factory tests, which move and heat.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_AboutDevice.c (0x5036c-0x5a0f8), 1:1 reference. GPLv3. */
#include "ui_Screen_AboutDevice.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

#pragma GCC diagnostic ignored "-Wformat-truncation"

lv_obj_t *ui_Screen_AboutDevice;
static unsigned char isServerListStyled;
static unsigned char isTypeListStyled;
static __time_t lastTap;
static int taps;
static int cornerTaps;
static __time_t lastCornerTap;
lv_obj_t *buttonSaveAi;
lv_obj_t *labelLevelData;
lv_obj_t *labelFirmwareValue;
lv_obj_t *labelBox4;
lv_obj_t *aboutDeviceImageService;
lv_obj_t *panelFirstBox;
lv_obj_t *labelBox2;
lv_obj_t *labelSN;
lv_obj_t *aboutDevicePanelBody;
lv_obj_t *keyboard;
lv_obj_t *buttonCorner1;
lv_obj_t *labelSaveAi;
lv_obj_t *labelPrintTimeValue;
lv_obj_t *labelBoxSn1;
lv_obj_t *aboutDeviceImageMachine;
lv_obj_t *labelBox1;
lv_obj_t *labelFirstBox;
lv_obj_t *labelFirmwareVersion;
lv_obj_t *aboutDevicePanelContent;
lv_obj_t *labelSnValue;
lv_obj_t *inputPassword;
lv_obj_t *buttonCorner2;
lv_obj_t *buttonCorner4;
lv_obj_t *labelBoardTest;
lv_obj_t *labelBuildSize;
void *aboutDeviceUnused1;
lv_obj_t *panelMachine;
lv_obj_t *buttonCorner3;
lv_obj_t *aboutDeviceButtonBack;
lv_obj_t *labelMachineTest;
lv_obj_t *labelBoxSn3;
lv_obj_t *labelBoxSn4;
lv_obj_t *labelDeviceName;
lv_obj_t *aboutDevicePanelTitle;
lv_obj_t *labelSnBubble;
lv_obj_t *labelStorageValue;
lv_obj_t *panelFactory;
lv_obj_t *aboutDeviceLabelBack;
lv_obj_t *buttonFactoryOk;
lv_obj_t *aboutDeviceImageHome;
lv_obj_t *labelBoxSn2;
lv_obj_t *panelBoxSns;
lv_obj_t *labelStorage;
lv_obj_t *tableLevel;
lv_obj_t *panelFacts;
lv_obj_t *imageBoxArrow;
lv_obj_t *buttonBoardTest;
lv_obj_t *labelFactoryOk;
lv_obj_t *dropdownServer;
lv_obj_t *panelSnBack;
lv_obj_t *labelNameValue;
lv_obj_t *aboutDeviceImageAxisMove;
lv_obj_t *labelModel;
lv_obj_t *panelSnBubble;
lv_obj_t *labelBox3;
lv_obj_t *buttonMachineTest;
lv_obj_t *dropdownTestType;
lv_obj_t *aboutDeviceImageFiles;
lv_obj_t *aboutDeviceLabelTitle;
lv_obj_t *labelFirstBoxSn;
lv_obj_t *aboutDeviceLabelMac;
lv_obj_t *labelMacValue;
lv_obj_t *buttonLevelData;
lv_obj_t *labelNameBubble;
lv_obj_t *panelSnShade;
lv_obj_t *panelNameBubble;
lv_obj_t *aboutDeviceImageSettings;
lv_obj_t *labelSnTitle;
lv_obj_t *labelPrintTime;
lv_obj_t *aboutDevicePanelNavigation;

static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_buttonFactoryOk(lv_event_t *e);
static void ui_event_buttonBoardTest(lv_event_t *e);
static void ui_event_buttonMachineTest(lv_event_t *e);
static void ui_event_buttonLevelData(lv_event_t *e);
static void ui_event_buttonSaveAi(lv_event_t *e);
static void ui_event_dropdownServer(lv_event_t *e);
static void ui_event_dropdownTestType(lv_event_t *e);
static void ui_event_labelNameValue(lv_event_t *e);
static void ui_event_labelSnValue(lv_event_t *e);
static void ui_event_corner(lv_event_t *e);
static void ui_event_panelFirstBox(lv_event_t *e);
static void ui_event_panelSnShade(lv_event_t *e);
static void ui_event_imageHome(lv_event_t *e);
static void ui_event_imageAxisMove(lv_event_t *e);
static void ui_event_imageFiles(lv_event_t *e);
static void ui_event_imageSettings(lv_event_t *e);
static void ui_event_imageService(lv_event_t *e);
static void ui_event_inputPassword(lv_event_t *e);
static void ui_event_keyboard(lv_event_t *e);
static void ui_event_Screen_AboutDevice(lv_event_t *e);
static void ShowBoxSns(void);
static void ShowBoxSn(const char *sn, char index);
static void PlaceFacts(char withBoxes);
static void OpenFactoryPanelFromUsb(void);

/* A file of this name on the USB stick opens the hidden panel. */
static const char *GetFactoryPanelMark(void)
{
    return "debugmode_privacypage";
}

static int CreateBubble(lv_obj_t *target, lv_obj_t *parent, lv_obj_t **panelOut, lv_obj_t **labelOut)
{
    if (parent == NULL || target == NULL || labelOut == NULL || panelOut == NULL)
        return -1;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:133", "create create_show_panel");
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, LV_SIZE_CONTENT);
    lv_obj_set_height(panel, 65);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    *panelOut = panel;
    lv_obj_t *image = lv_img_create(panel);
    lv_obj_set_width(image, LV_SIZE_CONTENT);
    lv_obj_set_height(image, LV_SIZE_CONTENT);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_dir_up.png");
    lv_img_set_src(image, path);
    lv_obj_set_align(image, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(image, 0);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    lv_obj_set_height(label, 50);
    lv_obj_set_style_pad_all(label, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(label, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(label, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(label, LV_ALIGN_BOTTOM_RIGHT);
    lv_obj_set_x(image, -15);
    *labelOut = label;
    return 0;
}

void ui_Screen_AboutDevice_screen_init(void)
{
    ui_Screen_AboutDevice = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_AboutDevice, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    aboutDevicePanelNavigation = lv_obj_create(ui_Screen_AboutDevice);
    lv_obj_set_width(aboutDevicePanelNavigation, 80);
    lv_obj_set_height(aboutDevicePanelNavigation, 480);
    lv_obj_clear_flag(aboutDevicePanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDevicePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(aboutDevicePanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(aboutDevicePanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(aboutDevicePanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(aboutDevicePanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDevicePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(aboutDevicePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(aboutDevicePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(aboutDevicePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(aboutDevicePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceImageHome = lv_img_create(aboutDevicePanelNavigation);
    lv_img_set_src(aboutDeviceImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(aboutDeviceImageHome, 80);
    lv_obj_set_height(aboutDeviceImageHome, 96);
    lv_obj_add_flag(aboutDeviceImageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(aboutDeviceImageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(aboutDeviceImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDeviceImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceImageAxisMove = lv_img_create(aboutDevicePanelNavigation);
    lv_img_set_src(aboutDeviceImageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(aboutDeviceImageAxisMove, 80);
    lv_obj_set_height(aboutDeviceImageAxisMove, 96);
    lv_obj_set_x(aboutDeviceImageAxisMove, 0);
    lv_obj_set_y(aboutDeviceImageAxisMove, 96);
    lv_obj_add_flag(aboutDeviceImageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(aboutDeviceImageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(aboutDeviceImageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDeviceImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDeviceImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceImageFiles = lv_img_create(aboutDevicePanelNavigation);
    lv_img_set_src(aboutDeviceImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(aboutDeviceImageFiles, 80);
    lv_obj_set_height(aboutDeviceImageFiles, 96);
    lv_obj_set_x(aboutDeviceImageFiles, 0);
    lv_obj_set_y(aboutDeviceImageFiles, 192);
    lv_obj_add_flag(aboutDeviceImageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(aboutDeviceImageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(aboutDeviceImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDeviceImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDeviceImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceImageSettings = lv_img_create(aboutDevicePanelNavigation);
    lv_img_set_src(aboutDeviceImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(aboutDeviceImageSettings, 80);
    lv_obj_set_height(aboutDeviceImageSettings, 96);
    lv_obj_set_x(aboutDeviceImageSettings, 0);
    lv_obj_set_y(aboutDeviceImageSettings, 288);
    lv_obj_add_flag(aboutDeviceImageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(aboutDeviceImageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(aboutDeviceImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDeviceImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDeviceImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceImageService = lv_img_create(aboutDevicePanelNavigation);
    lv_img_set_src(aboutDeviceImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(aboutDeviceImageService, 80);
    lv_obj_set_height(aboutDeviceImageService, 96);
    lv_obj_set_x(aboutDeviceImageService, 0);
    lv_obj_set_y(aboutDeviceImageService, 384);
    lv_obj_add_flag(aboutDeviceImageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(aboutDeviceImageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(aboutDeviceImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDeviceImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDeviceImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDevicePanelBody = lv_obj_create(ui_Screen_AboutDevice);
    lv_obj_set_width(aboutDevicePanelBody, 720);
    lv_obj_set_height(aboutDevicePanelBody, 480);
    lv_obj_set_x(aboutDevicePanelBody, 80);
    lv_obj_set_y(aboutDevicePanelBody, 0);
    lv_obj_clear_flag(aboutDevicePanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDevicePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(aboutDevicePanelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(aboutDevicePanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(aboutDevicePanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(aboutDevicePanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDevicePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(aboutDevicePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(aboutDevicePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(aboutDevicePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(aboutDevicePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDevicePanelContent = lv_obj_create(aboutDevicePanelBody);
    lv_obj_set_width(aboutDevicePanelContent, 696);
    lv_obj_set_height(aboutDevicePanelContent, 456);
    lv_obj_set_align(aboutDevicePanelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(aboutDevicePanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDevicePanelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(aboutDevicePanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(aboutDevicePanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDevicePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(aboutDevicePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(aboutDevicePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(aboutDevicePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(aboutDevicePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDevicePanelTitle = lv_obj_create(aboutDevicePanelContent);
    lv_obj_set_width(aboutDevicePanelTitle, 275);
    lv_obj_set_height(aboutDevicePanelTitle, 38);
    lv_obj_set_x(aboutDevicePanelTitle, 391);
    lv_obj_set_y(aboutDevicePanelTitle, 17);
    lv_obj_clear_flag(aboutDevicePanelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDevicePanelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(aboutDevicePanelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(aboutDevicePanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(aboutDevicePanelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(aboutDevicePanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(aboutDevicePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(aboutDevicePanelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(aboutDevicePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(aboutDevicePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(aboutDevicePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(aboutDevicePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceLabelTitle = lv_label_create(aboutDevicePanelTitle);
    lv_obj_set_width(aboutDeviceLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(aboutDeviceLabelTitle, 28);
    lv_obj_align(aboutDeviceLabelTitle, LV_ALIGN_LEFT_MID, 1, -3);
    lv_label_set_text(aboutDeviceLabelTitle, textAboutThisPrinter_2[language]);
    lv_obj_set_style_text_color(aboutDeviceLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(aboutDeviceLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(aboutDeviceLabelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceButtonBack = lv_btn_create(aboutDevicePanelContent);
    lv_obj_set_width(aboutDeviceButtonBack, 116);
    lv_obj_set_height(aboutDeviceButtonBack, 60);
    lv_obj_set_x(aboutDeviceButtonBack, 560);
    lv_obj_set_y(aboutDeviceButtonBack, 381);
    lv_obj_add_flag(aboutDeviceButtonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(aboutDeviceButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(aboutDeviceButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(aboutDeviceButtonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(aboutDeviceButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(aboutDeviceButtonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(aboutDeviceButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(aboutDeviceButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(aboutDeviceButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(aboutDeviceButtonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(aboutDeviceButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(aboutDeviceButtonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(aboutDeviceButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(aboutDeviceButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(aboutDeviceButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(aboutDeviceButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceLabelBack = lv_label_create(aboutDeviceButtonBack);
    lv_obj_set_width(aboutDeviceLabelBack, lv_pct(100));
    lv_obj_set_height(aboutDeviceLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(aboutDeviceLabelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(aboutDeviceLabelBack, LV_LABEL_LONG_WRAP);
    lv_label_set_text(aboutDeviceLabelBack, textBack[language]);
    lv_obj_set_style_text_align(aboutDeviceLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(aboutDeviceLabelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelMachine = lv_obj_create(aboutDevicePanelContent);
    lv_obj_set_width(panelMachine, 362);
    lv_obj_set_height(panelMachine, 426);
    lv_obj_set_x(panelMachine, 15);
    lv_obj_set_y(panelMachine, 15);
    lv_obj_clear_flag(panelMachine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelMachine, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelMachine, lv_color_hex(0x18181B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMachine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelMachine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelMachine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelMachine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelMachine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelMachine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonCorner1 = lv_btn_create(panelMachine);
    lv_obj_set_width(buttonCorner1, 116);
    lv_obj_set_height(buttonCorner1, 60);
    lv_obj_align(buttonCorner1, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_set_style_bg_color(buttonCorner1, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonCorner1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonCorner2 = lv_btn_create(panelMachine);
    lv_obj_set_width(buttonCorner2, 116);
    lv_obj_set_height(buttonCorner2, 60);
    lv_obj_align(buttonCorner2, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_bg_color(buttonCorner2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonCorner2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonCorner3 = lv_btn_create(panelMachine);
    lv_obj_set_width(buttonCorner3, 116);
    lv_obj_set_height(buttonCorner3, 60);
    lv_obj_align(buttonCorner3, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_set_style_bg_color(buttonCorner3, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonCorner3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonCorner4 = lv_btn_create(panelMachine);
    lv_obj_set_width(buttonCorner4, 116);
    lv_obj_set_height(buttonCorner4, 60);
    lv_obj_align(buttonCorner4, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    lv_obj_set_style_bg_color(buttonCorner4, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCorner4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonCorner4, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceImageMachine = lv_img_create(panelMachine);
    char path[256] = {0};
    if (deviceModel == 1015) {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_Z2_machine.png");
        } else {
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2_machine.png");
        }
        lv_img_set_src(aboutDeviceImageMachine, path);
    } else if (deviceModel == 1014) {
        if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_GS04_machine.png");
        } else {
            snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2pro_machine.png");
        }
        lv_img_set_src(aboutDeviceImageMachine, path);
    }
    if (deviceModel == 1017) {
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2_s1_machine.png");
        lv_img_set_src(aboutDeviceImageMachine, path);
    } else {
        lv_img_set_src(aboutDeviceImageMachine, &ui_img_shared_244x244);
    }
    lv_obj_set_width(aboutDeviceImageMachine, 244);
    lv_obj_set_height(aboutDeviceImageMachine, 244);
    lv_obj_set_x(aboutDeviceImageMachine, 0);
    lv_obj_set_y(aboutDeviceImageMachine, 41);
    lv_obj_set_align(aboutDeviceImageMachine, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(aboutDeviceImageMachine, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(aboutDeviceImageMachine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(aboutDeviceImageMachine, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(buttonCorner1, ui_event_corner, LV_EVENT_CLICKED, "1");
    lv_obj_add_event_cb(buttonCorner2, ui_event_corner, LV_EVENT_CLICKED, "2");
    lv_obj_add_event_cb(buttonCorner3, ui_event_corner, LV_EVENT_CLICKED, "3");
    lv_obj_add_event_cb(buttonCorner4, ui_event_corner, LV_EVENT_CLICKED, "4");
    lv_obj_add_event_cb(aboutDeviceImageMachine, ui_event_corner, LV_EVENT_CLICKED, "5");
    labelModel = lv_label_create(panelMachine);
    lv_obj_set_width(labelModel, 300);
    lv_obj_set_height(labelModel, 30);
    lv_obj_set_x(labelModel, 0);
    lv_obj_set_y(labelModel, 319);
    lv_obj_set_align(labelModel, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(labelModel, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelModel, "CR K1");
    lv_obj_set_style_text_color(labelModel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelModel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelModel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelModel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBuildSize = lv_label_create(panelMachine);
    lv_obj_set_width(labelBuildSize, 300);
    lv_obj_set_height(labelBuildSize, 30);
    lv_obj_set_x(labelBuildSize, 0);
    lv_obj_set_y(labelBuildSize, 351);
    lv_obj_set_align(labelBuildSize, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(labelBuildSize, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBuildSize, "220x220x250mm");
    lv_obj_set_style_text_color(labelBuildSize, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBuildSize, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBuildSize, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBuildSize, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFacts = lv_obj_create(aboutDevicePanelContent);
    lv_obj_set_width(panelFacts, 300);
    lv_obj_set_height(panelFacts, 312);
    lv_obj_set_x(panelFacts, 387);
    lv_obj_set_y(panelFacts, 58);
    lv_obj_clear_flag(panelFacts, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFacts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFacts, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFacts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelFacts, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelFacts, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelFacts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFacts, LV_BORDER_SIDE_BOTTOM | LV_BORDER_SIDE_TOP,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDeviceName = lv_label_create(panelFacts);
    lv_obj_set_width(labelDeviceName, 150);
    lv_obj_set_height(labelDeviceName, 28);
    lv_obj_align(labelDeviceName, LV_ALIGN_TOP_LEFT, 4, 10);
    lv_label_set_long_mode(labelDeviceName, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelDeviceName, textDeviceName[language]);
    lv_obj_set_style_text_color(labelDeviceName, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDeviceName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelDeviceName, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDeviceName, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFirmwareVersion = lv_label_create(panelFacts);
    lv_obj_set_width(labelFirmwareVersion, 220);
    lv_obj_set_height(labelFirmwareVersion, 28);
    lv_label_set_long_mode(labelFirmwareVersion, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelFirmwareVersion, textFirmwareVersion[language]);
    lv_obj_set_style_text_color(labelFirmwareVersion, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFirmwareVersion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFirmwareVersion, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFirmwareVersion, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelFirmwareVersion, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    aboutDeviceLabelMac = lv_label_create(panelFacts);
    lv_obj_set_width(aboutDeviceLabelMac, 100);
    lv_obj_set_height(aboutDeviceLabelMac, 28);
    lv_label_set_long_mode(aboutDeviceLabelMac, LV_LABEL_LONG_DOT);
    lv_label_set_text(aboutDeviceLabelMac, textMac[language]);
    lv_obj_set_style_text_color(aboutDeviceLabelMac, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(aboutDeviceLabelMac, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(aboutDeviceLabelMac, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(aboutDeviceLabelMac, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSN = lv_label_create(panelFacts);
    lv_obj_set_width(labelSN, 220);
    lv_obj_set_height(labelSN, 28);
    lv_obj_align_to(labelSN, aboutDeviceLabelMac, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 15);
    lv_label_set_long_mode(labelSN, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelSN, textSN[language]);
    lv_obj_set_style_text_color(labelSN, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSN, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSN, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSN, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrintTime = lv_label_create(panelFacts);
    lv_obj_set_width(labelPrintTime, 200);
    lv_obj_set_height(labelPrintTime, 28);
    lv_obj_align_to(labelPrintTime, labelSN, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 15);
    lv_label_set_long_mode(labelPrintTime, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(labelPrintTime, -5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelPrintTime, textPrintTime[language]);
    lv_obj_set_style_text_color(labelPrintTime, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrintTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPrintTime, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrintTime, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelPrintTime, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStorage = lv_label_create(panelFacts);
    lv_obj_set_width(labelStorage, 200);
    lv_obj_set_height(labelStorage, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelStorage, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_line_space(labelStorage, -5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(labelStorage, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(labelStorage, textStorage[language]);
    lv_obj_set_style_text_color(labelStorage, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelStorage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelStorage, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStorage, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNameValue = lv_label_create(panelFacts);
    lv_obj_set_width(labelNameValue, 150);
    lv_obj_set_height(labelNameValue, 28);
    lv_obj_align(labelNameValue, LV_ALIGN_TOP_RIGHT, 0, 10);
    lv_label_set_long_mode(labelNameValue, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelNameValue, "11111");
    lv_obj_set_style_text_color(labelNameValue, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNameValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNameValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNameValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelNameValue, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(labelNameValue, 30);
    CreateBubble(labelNameValue, aboutDevicePanelContent, &panelNameBubble, &labelNameBubble);
    if (panelNameBubble != NULL)
        lv_obj_add_flag(panelNameBubble, LV_OBJ_FLAG_HIDDEN);
    if (labelNameBubble != NULL)
        lv_label_set_text(labelNameBubble, "");
    labelFirmwareValue = lv_label_create(panelFacts);
    lv_obj_set_width(labelFirmwareValue, 300);
    lv_obj_set_height(labelFirmwareValue, 28);
    lv_obj_set_style_base_dir(labelFirmwareValue, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelFirmwareValue, LV_ALIGN_TOP_RIGHT, 0, 60);
    lv_label_set_long_mode(labelFirmwareValue, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelFirmwareValue, "");
    lv_obj_set_style_text_color(labelFirmwareValue, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFirmwareValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFirmwareValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFirmwareValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelMacValue = lv_label_create(panelFacts);
    lv_obj_set_width(labelMacValue, 300);
    lv_obj_set_height(labelMacValue, 28);
    lv_obj_set_style_base_dir(labelMacValue, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelMacValue, LV_ALIGN_TOP_RIGHT, 0, 103);
    lv_label_set_long_mode(labelMacValue, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelMacValue, "");
    lv_obj_set_style_text_color(labelMacValue, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelMacValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelMacValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMacValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSnValue = lv_label_create(panelFacts);
    lv_obj_set_width(labelSnValue, 270);
    lv_obj_set_height(labelSnValue, 28);
    lv_obj_set_style_base_dir(labelSnValue, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelSnValue, LV_ALIGN_TOP_RIGHT, 0, 146);
    lv_label_set_long_mode(labelSnValue, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelSnValue, "");
    lv_obj_set_style_text_color(labelSnValue, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSnValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSnValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSnValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelSnValue, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_ext_click_area(labelSnValue, 30);
    CreateBubble(labelSnValue, aboutDevicePanelContent, &panelSnBubble, &labelSnBubble);
    if (panelSnBubble != NULL)
        lv_obj_add_flag(panelSnBubble, LV_OBJ_FLAG_HIDDEN);
    if (labelSnBubble != NULL)
        lv_label_set_text(labelSnBubble, "");
    labelPrintTimeValue = lv_label_create(panelFacts);
    lv_obj_set_width(labelPrintTimeValue, 300);
    lv_obj_set_height(labelPrintTimeValue, 28);
    lv_obj_set_style_base_dir(labelPrintTimeValue, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelPrintTimeValue, LV_ALIGN_TOP_RIGHT, 0, 189);
    lv_label_set_long_mode(labelPrintTimeValue, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelPrintTimeValue, "");
    lv_obj_set_style_text_color(labelPrintTimeValue, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrintTimeValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPrintTimeValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrintTimeValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelStorageValue = lv_label_create(panelFacts);
    lv_obj_set_width(labelStorageValue, 300);
    lv_obj_set_height(labelStorageValue, 28);
    lv_obj_set_style_base_dir(labelStorageValue, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelStorageValue, LV_ALIGN_TOP_RIGHT, 0, 232);
    lv_label_set_long_mode(labelStorageValue, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelStorageValue, "");
    lv_obj_set_style_text_color(labelStorageValue, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelStorageValue, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelStorageValue, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelStorageValue, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFirstBox = lv_obj_create(panelFacts);
    lv_obj_set_width(panelFirstBox, 300);
    lv_obj_set_height(panelFirstBox, 33);
    lv_obj_align(panelFirstBox, LV_ALIGN_BOTTOM_LEFT, 0, -10);
    lv_obj_clear_flag(panelFirstBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFirstBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFirstBox, lv_color_hex(0x18181B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFirstBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelFirstBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelFirstBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelFirstBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelFirstBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelFirstBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFirstBox, LV_OBJ_FLAG_HIDDEN);
    labelFirstBox = lv_label_create(panelFirstBox);
    lv_obj_set_width(labelFirstBox, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFirstBox, LV_SIZE_CONTENT);
    lv_obj_set_style_base_dir(labelFirstBox, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelFirstBox, LV_ALIGN_LEFT_MID, 5, 0);
    lv_label_set_text(labelFirstBox, "CFS -1");
    lv_obj_set_style_text_color(labelFirstBox, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFirstBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFirstBox, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFirstBox, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFirstBoxSn = lv_label_create(panelFirstBox);
    lv_obj_set_width(labelFirstBoxSn, 190);
    lv_obj_set_height(labelFirstBoxSn, 28);
    lv_obj_set_style_base_dir(labelFirstBoxSn, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelFirstBoxSn, LV_ALIGN_LEFT_MID, 90, 0);
    lv_label_set_long_mode(labelFirstBoxSn, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelFirstBoxSn, "12141545465456");
    lv_obj_set_style_text_color(labelFirstBoxSn, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFirstBoxSn, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFirstBoxSn, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFirstBoxSn, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    char arrowPath[256] = {0};
    snprintf(arrowPath, 255, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_sn_vector.png");
    imageBoxArrow = lv_img_create(panelFirstBox);
    lv_img_set_src(imageBoxArrow, arrowPath);
    lv_obj_set_width(imageBoxArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageBoxArrow, LV_SIZE_CONTENT);
    lv_obj_set_x(imageBoxArrow, -2);
    lv_obj_set_align(imageBoxArrow, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageBoxArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBoxArrow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_img_recolor(imageBoxArrow, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(imageBoxArrow, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFactory = lv_obj_create(ui_Screen_AboutDevice);
    lv_obj_set_width(panelFactory, 800);
    lv_obj_set_height(panelFactory, 480);
    lv_obj_align(panelFactory, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelFactory, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelFactory, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelFactory, lv_color_hex(0x18181B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFactory, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelFactory, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelFactory, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelFactory, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelFactory, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelFactory, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFactory, LV_OBJ_FLAG_HIDDEN);
    char servers[150] = {0};
    sprintf(servers, "%s\n%s\n%s\n%s", "正式服务器", "预发布服务器", "测试服务器", "联调服务器");
    dropdownServer = lv_dropdown_create(panelFactory);
    lv_dropdown_set_options(dropdownServer, servers);
    lv_obj_set_width(dropdownServer, 300);
    lv_obj_set_height(dropdownServer, 50);
    lv_obj_align(dropdownServer, LV_ALIGN_TOP_LEFT, 10, 10);
    lv_obj_add_flag(dropdownServer, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownServer, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownServer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownServer, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownServer, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownServer, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownServer, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownServer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownServer, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownServer, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownServer, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownServer, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownServer, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownServer, lv_font24.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(dropdownServer, &ui_img_shared_21x18);
    char types[150] = {0};
    sprintf(types, "%s\n%s\n%s\n%s\n%s", "空闲", "组装测试", "FQC测试", "OQC测试", "维护测试");
    dropdownTestType = lv_dropdown_create(panelFactory);
    lv_dropdown_set_options(dropdownTestType, types);
    lv_obj_set_width(dropdownTestType, 300);
    lv_obj_set_height(dropdownTestType, 50);
    lv_obj_align_to(dropdownTestType, dropdownServer, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_add_flag(dropdownTestType, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownTestType, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownTestType, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownTestType, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownTestType, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownTestType, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownTestType, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownTestType, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownTestType, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownTestType, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownTestType, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownTestType, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownTestType, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownTestType, lv_font24.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(dropdownTestType, &ui_img_shared_21x18);
    buttonFactoryOk = lv_btn_create(panelFactory);
    lv_obj_set_width(buttonFactoryOk, 116);
    lv_obj_set_height(buttonFactoryOk, 60);
    lv_obj_align_to(buttonFactoryOk, dropdownServer, LV_ALIGN_OUT_BOTTOM_MID, 0, 200);
    lv_obj_add_flag(buttonFactoryOk, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonFactoryOk, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonFactoryOk, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonFactoryOk, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonFactoryOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonFactoryOk, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonFactoryOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonFactoryOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonFactoryOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonFactoryOk, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonFactoryOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonFactoryOk, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFactoryOk = lv_label_create(buttonFactoryOk);
    lv_obj_set_width(labelFactoryOk, lv_pct(100));
    lv_obj_set_height(labelFactoryOk, LV_SIZE_CONTENT);
    lv_obj_set_align(labelFactoryOk, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelFactoryOk, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelFactoryOk, textOK_2[language]);
    lv_obj_set_style_text_align(labelFactoryOk, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFactoryOk, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    inputPassword = lv_textarea_create(panelFactory);
    lv_obj_set_width(inputPassword, 380);
    lv_obj_set_height(inputPassword, LV_SIZE_CONTENT);
    lv_obj_align(inputPassword, LV_ALIGN_TOP_RIGHT, -10, 10);
    lv_textarea_set_placeholder_text(inputPassword, textPleaseEnterYourPassword[language]);
    lv_obj_set_style_text_font(inputPassword, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBoardTest = lv_btn_create(panelFactory);
    lv_obj_set_width(buttonBoardTest, 146);
    lv_obj_set_height(buttonBoardTest, 60);
    lv_obj_align_to(buttonBoardTest, inputPassword, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 20);
    lv_obj_add_flag(buttonBoardTest, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBoardTest, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBoardTest, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBoardTest, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBoardTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonBoardTest, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonBoardTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBoardTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBoardTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonBoardTest, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonBoardTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonBoardTest, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBoardTest = lv_label_create(buttonBoardTest);
    lv_obj_set_width(labelBoardTest, lv_pct(100));
    lv_obj_set_height(labelBoardTest, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBoardTest, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelBoardTest, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBoardTest, "裸板测试");
    lv_obj_set_style_text_align(labelBoardTest, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBoardTest, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonMachineTest = lv_btn_create(panelFactory);
    lv_obj_set_width(buttonMachineTest, 146);
    lv_obj_set_height(buttonMachineTest, 60);
    lv_obj_align_to(buttonMachineTest, inputPassword, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 20);
    lv_obj_add_flag(buttonMachineTest, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonMachineTest, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonMachineTest, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonMachineTest, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonMachineTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonMachineTest, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonMachineTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonMachineTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonMachineTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonMachineTest, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonMachineTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonMachineTest, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelMachineTest = lv_label_create(buttonMachineTest);
    lv_obj_set_width(labelMachineTest, lv_pct(100));
    lv_obj_set_height(labelMachineTest, LV_SIZE_CONTENT);
    lv_obj_set_align(labelMachineTest, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelMachineTest, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelMachineTest, "整机测试");
    lv_obj_set_style_text_align(labelMachineTest, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMachineTest, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    tableLevel = lv_table_create(panelFactory);
    lv_obj_set_width(tableLevel, LV_SIZE_CONTENT);
    lv_obj_set_height(tableLevel, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_top(tableLevel, 10, LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(tableLevel, 10, LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(tableLevel, 15, LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(tableLevel, 15, LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_table_set_row_cnt(tableLevel, 6);
    lv_table_set_col_cnt(tableLevel, 6);
    lv_table_set_col_width(tableLevel, 0, 80);
    lv_table_set_col_width(tableLevel, 1, 80);
    lv_table_set_col_width(tableLevel, 2, 80);
    lv_table_set_col_width(tableLevel, 3, 80);
    lv_table_set_col_width(tableLevel, 4, 80);
    lv_table_set_col_width(tableLevel, 5, 80);
    lv_obj_align(tableLevel, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    lv_obj_set_style_outline_width(tableLevel, 1, LV_PART_ITEMS | LV_STATE_DEFAULT);
    buttonLevelData = lv_btn_create(panelFactory);
    lv_obj_set_width(buttonLevelData, 200);
    lv_obj_set_height(buttonLevelData, 60);
    lv_obj_align_to(buttonLevelData, buttonFactoryOk, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 20);
    lv_obj_add_flag(buttonLevelData, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonLevelData, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonLevelData, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonLevelData, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonLevelData, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonLevelData, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonLevelData, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonLevelData, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonLevelData, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonLevelData, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonLevelData, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonLevelData, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLevelData = lv_label_create(buttonLevelData);
    lv_obj_set_width(labelLevelData, lv_pct(100));
    lv_obj_set_height(labelLevelData, LV_SIZE_CONTENT);
    lv_obj_set_align(labelLevelData, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelLevelData, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelLevelData, "获取调平数据");
    lv_obj_set_style_text_align(labelLevelData, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLevelData, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonSaveAi = lv_btn_create(panelFactory);
    lv_obj_set_width(buttonSaveAi, 200);
    lv_obj_set_height(buttonSaveAi, 60);
    lv_obj_align_to(buttonSaveAi, buttonLevelData, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 20);
    lv_obj_add_flag(buttonSaveAi, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSaveAi, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonSaveAi, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonSaveAi, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonSaveAi, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonSaveAi, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonSaveAi, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonSaveAi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonSaveAi, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonSaveAi, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonSaveAi, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonSaveAi, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSaveAi = lv_label_create(buttonSaveAi);
    lv_obj_set_width(labelSaveAi, lv_pct(100));
    lv_obj_set_height(labelSaveAi, LV_SIZE_CONTENT);
    lv_obj_set_align(labelSaveAi, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelSaveAi, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelSaveAi, "保存AI数据");
    lv_obj_set_style_text_align(labelSaveAi, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSaveAi, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    keyboard = lv_keyboard_create(panelFactory);
    lv_obj_set_width(keyboard, 780);
    lv_obj_set_height(keyboard, 260);
    lv_obj_set_x(keyboard, 0);
    lv_obj_set_y(keyboard, 0);
    lv_obj_set_style_text_color(keyboard, lv_color_hex(0x000000), LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(keyboard, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(keyboard, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_bg_color(keyboard, lv_color_hex(0xFFFFFF), LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(keyboard, 255, LV_PART_ITEMS | LV_STATE_DEFAULT);
    lv_keyboard_set_textarea(keyboard, inputPassword);
    panelSnShade = lv_obj_create(ui_Screen_AboutDevice);
    lv_obj_set_width(panelSnShade, 800);
    lv_obj_set_height(panelSnShade, 480);
    lv_obj_align(panelSnShade, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(panelSnShade, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_clear_flag(panelSnShade, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSnShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSnShade, lv_color_hex(0x18181B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSnShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSnShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSnShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelSnShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelSnShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelSnShade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelSnShade, LV_OBJ_FLAG_HIDDEN);
    panelSnBack = lv_obj_create(panelSnShade);
    lv_obj_set_width(panelSnBack, 502);
    lv_obj_set_height(panelSnBack, 480);
    lv_obj_align(panelSnBack, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_clear_flag(panelSnBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSnBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSnBack, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSnBack, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSnBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSnBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelSnBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelSnBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelSnBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBoxSns = lv_obj_create(panelSnBack);
    lv_obj_set_width(panelBoxSns, 420);
    lv_obj_set_height(panelBoxSns, 450);
    lv_obj_align(panelBoxSns, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelBoxSns, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBoxSns, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBoxSns, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBoxSns, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBoxSns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBoxSns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBoxSns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBoxSns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBoxSns, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSnTitle = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelSnTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSnTitle, LV_SIZE_CONTENT);
    lv_obj_align(labelSnTitle, LV_ALIGN_TOP_MID, 0, 22);
    lv_label_set_text(labelSnTitle, "SN");
    lv_obj_set_style_text_align(labelSnTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSnTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSnTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSnTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBox1 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBox1, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBox1, LV_SIZE_CONTENT);
    lv_obj_align(labelBox1, LV_ALIGN_TOP_LEFT, 20, 86);
    lv_label_set_text(labelBox1, "CFS -1");
    lv_obj_set_style_text_align(labelBox1, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBox1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBox1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBox1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBoxSn1 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBoxSn1, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBoxSn1, LV_SIZE_CONTENT);
    lv_obj_align(labelBoxSn1, LV_ALIGN_TOP_LEFT, 120, 86);
    lv_label_set_text(labelBoxSn1, "");
    lv_obj_set_style_text_align(labelBoxSn1, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBoxSn1, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBoxSn1, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBoxSn1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBox2 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBox2, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBox2, LV_SIZE_CONTENT);
    lv_obj_align(labelBox2, LV_ALIGN_TOP_LEFT, 20, 165);
    lv_label_set_text(labelBox2, "CFS -2");
    lv_obj_set_style_text_align(labelBox2, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBox2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBox2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBox2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBoxSn2 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBoxSn2, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBoxSn2, LV_SIZE_CONTENT);
    lv_obj_align(labelBoxSn2, LV_ALIGN_TOP_LEFT, 120, 165);
    lv_label_set_text(labelBoxSn2, "");
    lv_obj_set_style_text_align(labelBoxSn2, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBoxSn2, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBoxSn2, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBoxSn2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBox3 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBox3, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBox3, LV_SIZE_CONTENT);
    lv_obj_align(labelBox3, LV_ALIGN_TOP_LEFT, 20, 244);
    lv_label_set_text(labelBox3, "CFS -3");
    lv_obj_set_style_text_align(labelBox3, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBox3, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBox3, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBox3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBoxSn3 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBoxSn3, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBoxSn3, LV_SIZE_CONTENT);
    lv_obj_align(labelBoxSn3, LV_ALIGN_TOP_LEFT, 120, 244);
    lv_label_set_text(labelBoxSn3, "");
    lv_obj_set_style_text_align(labelBoxSn3, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBoxSn3, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBoxSn3, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBoxSn3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBox4 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBox4, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBox4, LV_SIZE_CONTENT);
    lv_obj_align(labelBox4, LV_ALIGN_TOP_LEFT, 20, 323);
    lv_label_set_text(labelBox4, "CFS -4");
    lv_obj_set_style_text_align(labelBox4, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBox4, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBox4, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBox4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBoxSn4 = lv_label_create(panelBoxSns);
    lv_obj_set_width(labelBoxSn4, LV_SIZE_CONTENT);
    lv_obj_set_height(labelBoxSn4, LV_SIZE_CONTENT);
    lv_obj_align(labelBoxSn4, LV_ALIGN_TOP_LEFT, 120, 323);
    lv_label_set_text(labelBoxSn4, "");
    lv_obj_set_style_text_align(labelBoxSn4, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBoxSn4, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBoxSn4, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBoxSn4, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(aboutDeviceButtonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(aboutDeviceImageHome, ui_event_imageHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(aboutDeviceImageAxisMove, ui_event_imageAxisMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(aboutDeviceImageFiles, ui_event_imageFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(aboutDeviceImageSettings, ui_event_imageSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(aboutDeviceImageService, ui_event_imageService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(labelSnValue, ui_event_labelSnValue, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(labelNameValue, ui_event_labelNameValue, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownServer, ui_event_dropdownServer, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(dropdownTestType, ui_event_dropdownTestType, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFactoryOk, ui_event_buttonFactoryOk, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBoardTest, ui_event_buttonBoardTest, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonMachineTest, ui_event_buttonMachineTest, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonLevelData, ui_event_buttonLevelData, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSaveAi, ui_event_buttonSaveAi, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(inputPassword, ui_event_inputPassword, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(keyboard, ui_event_keyboard, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_AboutDevice, ui_event_Screen_AboutDevice, LV_EVENT_SCREEN_LOADED, NULL);
    lv_obj_add_event_cb(panelSnShade, ui_event_panelSnShade, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelFirstBox, ui_event_panelFirstBox, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_SETTINGS);
    }
}

static void ui_event_buttonFactoryOk(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        unsigned short selected = lv_dropdown_get_selected(dropdownServer);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1113", "screen_save_value set %d", selected);
        switch (selected) {
        case 0:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "n1");
            break;
        case 1:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "n2");
            break;
        case 2:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "n3");
            break;
        case 3:
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, "n4");
            break;
        default:
            break;
        }
        if (dropdownTestType != NULL) {
            unsigned short selected3 = lv_dropdown_get_selected(dropdownTestType);
            char text[8] = {0};
            snprintf(text, sizeof(text), "C%d", selected3);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1126", "factory_test_type set %d", selected3);
            SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, strlen(text) + 1, text);
        }
        lv_obj_add_flag(panelFactory, LV_OBJ_FLAG_HIDDEN);
        BlockSideBar(false);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1131", "----- ui_event_AboutDeviceButton2");
        ShowSideBar();
    }
}

static void ui_event_buttonBoardTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1142", "factroy mode start");
        FactoryTestControl(0);
    }
}

static void ui_event_buttonMachineTest(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1153", "machine mode start");
        FactoryTestControl(2);
    }
}

static void ui_event_buttonLevelData(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (strcmp(lv_label_get_text(lv_obj_get_child(target, 0)), "获取调平数据") == 0) {
            PlayTouchTone(1);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1166", "get level data");
            GetPrinterItem(UI_GET_AUTO_LEVELING_DATA, 2, "7");
            lv_label_set_text(lv_obj_get_child(target, 0), "清除调平数据");
        } else {
            for (int i = 0; i < lv_table_get_row_cnt(tableLevel); i++) {
                for (int j = 0; j < lv_table_get_col_cnt(tableLevel); j++)
                    lv_table_set_cell_value(tableLevel, i, j, "");
            }
            lv_label_set_text(lv_obj_get_child(target, 0), "获取调平数据");
        }
    }
}

static void ui_event_buttonSaveAi(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ShowMsgbox("数据已保存", NULL, 500, lv_scr_act());
        KeepSideBarOff();
        SaveDataCollection(0);
        SaveDataCollection(1);
    }
}

static void ui_event_dropdownServer(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) {
        if (isServerListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(dropdownServer);
        if (list == NULL)
            return;
        isServerListStyled++;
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
        lv_obj_set_style_bg_opa(list, 255, LV_PART_SELECTED | LV_STATE_CHECKED);
    }
}

static void ui_event_dropdownTestType(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) {
        if (isTypeListStyled != 0)
            return;
        lv_obj_t *list = lv_dropdown_get_list(dropdownTestType);
        if (list == NULL)
            return;
        isTypeListStyled++;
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
        lv_obj_set_style_bg_opa(list, 255, LV_PART_SELECTED | LV_STATE_CHECKED);
    }
}

void ui_event_openFactory(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    struct timeval now;
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        gettimeofday(&now, NULL);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1276", "current time%Id", now.tv_sec);
        if (now.tv_sec - lastTap <= 1) {
            taps++;
            lastTap = now.tv_sec;
            if (taps > 5) {
                taps = 0;
                if (!IsPrintIdle()) {
                    ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                    return;
                }
                if (IsFilamentMoving()) {
                    ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
                    return;
                }
                BlockSideBar(true);
                HideSideBar();
                lv_obj_clear_flag(panelFactory, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clear_flag(buttonBoardTest, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_clear_flag(buttonMachineTest, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_style_bg_opa(buttonBoardTest, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_bg_opa(buttonMachineTest, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        } else {
            lastTap = now.tv_sec;
            taps = 0;
        }
    }
}

static void ui_event_labelNameValue(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (panelNameBubble != NULL) {
            if (labelNameBubble != NULL) {
                if (strlen(lv_label_get_text(labelNameBubble)) <= 1)
                    return;
            }
            if (lv_obj_has_flag(panelNameBubble, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_clear_flag(panelNameBubble, LV_OBJ_FLAG_HIDDEN);
                if (labelNameValue != NULL)
                    lv_obj_align_to(panelNameBubble, labelNameValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
            } else {
                lv_obj_add_flag(panelNameBubble, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void ui_event_labelSnValue(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (panelSnBubble != NULL) {
            if (labelSnBubble != NULL) {
                if (strlen(lv_label_get_text(labelSnBubble)) <= 1)
                    return;
            }
            if (lv_obj_has_flag(panelSnBubble, LV_OBJ_FLAG_HIDDEN)) {
                lv_obj_clear_flag(panelSnBubble, LV_OBJ_FLAG_HIDDEN);
                if (labelSnValue != NULL)
                    lv_obj_align_to(panelSnBubble, labelSnValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
            } else {
                lv_obj_add_flag(panelSnBubble, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void ui_event_corner(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *corner = lv_event_get_user_data(e);
    struct timeval now;
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        gettimeofday(&now, NULL);
        if (cornerTaps == 0)
            lastCornerTap = now.tv_sec;
        if (now.tv_sec - lastCornerTap <= 1) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1387", "current time%Id, lasttime:%Id, userdata:%c",
                     now.tv_sec, lastCornerTap, *corner);
            lastCornerTap = now.tv_sec;
            if (cornerTaps == 0 && *corner == '1') {
                cornerTaps++;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1392", "current time%d", cornerTaps);
            } else if (cornerTaps == 1 && *corner == '2') {
                cornerTaps++;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1397", "current time%d", cornerTaps);
            } else if (cornerTaps == 2 && *corner == '3') {
                cornerTaps++;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1402", "current time%d", cornerTaps);
            } else if (cornerTaps == 3 && *corner == '4') {
                cornerTaps++;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1407", "current time%d", cornerTaps);
            } else if (cornerTaps > 3 && *corner == '5') {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1411", "current time%d", cornerTaps);
                cornerTaps++;
                if (cornerTaps == 7) {
                    if (!IsPrintIdle()) {
                        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
                        return;
                    }
                    if (IsFilamentMoving()) {
                        ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
                        return;
                    }
                    BlockSideBar(true);
                    HideSideBar();
                    lv_obj_clear_flag(panelFactory, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_clear_flag(buttonBoardTest, LV_OBJ_FLAG_CLICKABLE);
                    lv_obj_clear_flag(buttonMachineTest, LV_OBJ_FLAG_CLICKABLE);
                    lv_obj_set_style_bg_opa(buttonBoardTest, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_bg_opa(buttonMachineTest, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
                }
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1438", "reset time count");
                lastCornerTap = now.tv_sec;
                cornerTaps = 0;
            }
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1445", "reset time count");
            lastCornerTap = now.tv_sec;
            cornerTaps = 0;
        }
    }
}

static void ui_event_panelFirstBox(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        lv_obj_clear_flag(panelSnShade, LV_OBJ_FLAG_HIDDEN);
}

static void ui_event_panelSnShade(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        lv_obj_add_flag(panelSnShade, LV_OBJ_FLAG_HIDDEN);
}

static void ui_event_imageHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_PRINT_HOME);
    }
}

static void ui_event_imageAxisMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (IsNotPrinting()) {
            ChangePage(PAGE_AXIS_MOVE);
        } else {
            ChangePage(PAGE_AXIS_MOVE);
        }
    }
}

static void ui_event_imageFiles(lv_event_t *e)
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
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_SETTINGS);
    }
}

static void ui_event_imageService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_CUSTOMER_SERVICE);
    }
}

static void ui_event_inputPassword(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_FOCUSED) {
        PlayTouchTone(1);
        lv_keyboard_set_textarea(keyboard, inputPassword);
        lv_obj_clear_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
    }
    if (code == LV_EVENT_DEFOCUSED) {
        lv_keyboard_set_textarea(keyboard, NULL);
        lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_keyboard(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        int selectedBtn = lv_btnmatrix_get_selected_btn(target);
        lv_keyboard_mode_t mode = lv_keyboard_get_mode(target);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1550", "keyboard input id: %d,mode :%d", selectedBtn,
                 mode);
        if (selectedBtn == 39) {
            const char *text = lv_textarea_get_text(inputPassword);
            if (text != NULL) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1556", "PASSWORD: %s", text);
                if (strcmp(text, FACTORY_TEST_PASSWORD) == 0) {
                    lv_obj_add_flag(buttonBoardTest, LV_OBJ_FLAG_CLICKABLE);
                    lv_obj_add_flag(buttonMachineTest, LV_OBJ_FLAG_CLICKABLE);
                    lv_obj_set_style_bg_opa(buttonBoardTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_bg_opa(buttonMachineTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_textarea_set_text(inputPassword, "");
                    lv_obj_add_flag(keyboard, LV_OBJ_FLAG_HIDDEN);
                } else {
                    ShowMsgbox("密码错误", NULL, 1000, lv_scr_act());
                }
            }
        }
    }
}

static void ui_event_Screen_AboutDevice(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1580", "load aboutdevice page.");
        GetPrinterItem(UI_GET_DEVICE_ALL_INFO, 1, "\0");
        GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "n");
        GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "C");
        if (panelNameBubble != NULL)
            lv_obj_add_flag(panelNameBubble, LV_OBJ_FLAG_HIDDEN);
        if (panelSnBubble != NULL)
            lv_obj_add_flag(panelSnBubble, LV_OBJ_FLAG_HIDDEN);
        switch (deviceModel) {
        case 1003:
            if (isModel1007) {
                lv_label_set_text(labelModel, "K1C");
                lv_img_set_src(aboutDeviceImageMachine, &ui_img_AboutDevice_244x244);
            } else {
                lv_label_set_text(labelModel, "K1");
                lv_img_set_src(aboutDeviceImageMachine, &ui_img_shared_244x244);
            }
            lv_label_set_text(labelBuildSize, "220x220x250mm");
            break;
        case 1004:
            lv_img_set_src(aboutDeviceImageMachine, &ui_img_AboutDevice_249x256);
            if (isModel1008) {
                lv_label_set_text(labelModel, "K1 Max SE");
            } else if (isModel1009) {
                lv_label_set_text(labelModel, "GS-01");
            } else {
                lv_label_set_text(labelModel, "K1 Max");
            }
            lv_label_set_text(labelBuildSize, "300x300x300mm");
            break;
        case 1013: {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1626", "----- ui_event_AboutDevice F008");
            ShowSideBar();
            lv_obj_set_pos(labelModel, 0, 348);
            lv_obj_set_pos(labelBuildSize, 0, 380);
            lv_obj_set_pos(aboutDeviceImageMachine, 0, 37);
            lv_obj_set_size(aboutDeviceImageMachine, 300, 300);
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2plus_machine.png");
            lv_img_set_src(aboutDeviceImageMachine, text);
            lv_label_set_text(labelModel, "K2 Plus");
            lv_label_set_text(labelBuildSize, "350x350x350mm");
            PlaceFacts(CountCfsBoxes() != 0);
            ShowBoxSns();
            OpenFactoryPanelFromUsb();
            break;
        }
        case 1018: {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1646", "----- ui_event_AboutDevice F028");
            ShowSideBar();
            lv_obj_set_pos(labelModel, 0, 350);
            lv_obj_set_pos(labelBuildSize, 0, 381);
            lv_obj_set_pos(aboutDeviceImageMachine, 0, 20);
            lv_obj_set_size(aboutDeviceImageMachine, LV_SIZE_CONTENT, 327);
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_f028_machine.png");
            lv_img_set_src(aboutDeviceImageMachine, text);
            lv_label_set_text(labelModel, "M350");
            lv_label_set_text(labelBuildSize, "350x350x350mm");
            PlaceFacts(CountCfsBoxes() != 0);
            ShowBoxSns();
            OpenFactoryPanelFromUsb();
            break;
        }
        case 1015: {
            lv_obj_set_pos(labelModel, 0, 348);
            lv_obj_set_pos(labelBuildSize, 0, 380);
            lv_obj_set_pos(aboutDeviceImageMachine, 0, 37);
            lv_obj_set_size(aboutDeviceImageMachine, 300, 300);
            char text[256] = {0};
            if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
                snprintf(text, 255, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_Z2_machine.png");
                lv_label_set_text(labelModel, "Z2");
            } else {
                snprintf(text, 255, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2_machine.png");
                lv_label_set_text(labelModel, "K2");
            }
            lv_img_set_src(aboutDeviceImageMachine, text);
            lv_label_set_text(labelBuildSize, "260x260x260mm");
            PlaceFacts(CountCfsBoxes() != 0);
            ShowBoxSns();
            OpenFactoryPanelFromUsb();
            break;
        }
        case 1014: {
            lv_obj_set_pos(labelModel, 0, 348);
            lv_obj_set_pos(labelBuildSize, 0, 380);
            lv_obj_set_pos(aboutDeviceImageMachine, 0, 37);
            lv_obj_set_size(aboutDeviceImageMachine, 300, 300);
            char text[256] = {0};
            if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
                snprintf(text, 255, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_GS04_machine.png");
                lv_img_set_src(aboutDeviceImageMachine, text);
                lv_label_set_text(labelModel, "GS-04");
            } else {
                snprintf(text, 255, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2pro_machine.png");
                lv_img_set_src(aboutDeviceImageMachine, text);
                lv_label_set_text(labelModel, "K2 Pro");
            }
            lv_label_set_text(labelBuildSize, "300x300x300mm");
            PlaceFacts(CountCfsBoxes() != 0);
            ShowBoxSns();
            OpenFactoryPanelFromUsb();
            break;
        }
        case 1017: {
            lv_obj_set_pos(labelModel, 0, 348);
            lv_obj_set_pos(labelBuildSize, 0, 380);
            lv_obj_set_pos(aboutDeviceImageMachine, 0, 37);
            lv_obj_set_size(aboutDeviceImageMachine, 300, 300);
            char text[256] = {0};
            snprintf(text, 255, "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2_s1_machine.png");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1724", "K2 S1 img path: %s", text);
            lv_img_set_src(aboutDeviceImageMachine, text);
            lv_label_set_text(labelModel, "M300");
            lv_label_set_text(labelBuildSize, "300x300x200mm");
            PlaceFacts(CountCfsBoxes() != 0);
            ShowBoxSns();
            OpenFactoryPanelFromUsb();
            break;
        }
        case 1016: {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1736", "----- ui_event_AboutDevice GS-03");
            ShowSideBar();
            lv_obj_set_pos(labelModel, 0, 348);
            lv_obj_set_pos(labelBuildSize, 0, 380);
            lv_obj_set_pos(aboutDeviceImageMachine, 0, 37);
            lv_obj_set_size(aboutDeviceImageMachine, 300, 300);
            char text[256] = {0};
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_k2plus_machine.png");
            lv_img_set_src(aboutDeviceImageMachine, text);
            lv_label_set_text(labelModel, "GS-03");
            lv_label_set_text(labelBuildSize, "350x350x350mm");
            PlaceFacts(CountCfsBoxes() != 0);
            ShowBoxSns();
            OpenFactoryPanelFromUsb();
            break;
        }
        }
        for (int i = 0; i < lv_table_get_row_cnt(tableLevel); i++) {
            for (int j = 0; j < lv_table_get_col_cnt(tableLevel); j++)
                lv_table_set_cell_value(tableLevel, i, j, "");
        }
    }
}

void AboutDeviceShowInfo(MachineInfo info)
{
    if (labelNameValue != NULL) {
        lv_label_set_text(labelNameValue, info.name);
        if (labelNameBubble != NULL)
            lv_label_set_text(labelNameBubble, info.name);
        if (panelNameBubble != NULL)
            lv_obj_align_to(panelNameBubble, labelNameValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
    }
    if (labelFirmwareValue != NULL)
        lv_label_set_text(labelFirmwareValue, info.screenVersion);
    if (labelMacValue != NULL)
        lv_label_set_text(labelMacValue, info.mac);
    if (labelSnValue != NULL) {
        const char *text = NULL;
        json_object *root = json_object_from_file(FileManagerGetMachineProductionInfoPath());
        if (root == NULL)
            logcImpl(2, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1783", "no production info\n");
        json_object *productionSn = json_object_object_get(root, "productionSn");
        if (productionSn != NULL && json_object_is_type(productionSn, json_type_string))
            text = json_object_get_string(productionSn);
        json_object_put(root);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1793", "production sn = %s\n", text);
        lv_label_set_text(labelSnValue, text);
        if (labelSnBubble != NULL)
            lv_label_set_text(labelSnBubble, text);
        if (panelSnBubble != NULL)
            lv_obj_align_to(panelSnBubble, labelSnValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, 0);
    }
    if (atoi(info.printTime) >= 0) {
        int unused __attribute__((unused)) = 0;
        int hours = 0;
        int minutes = 0;
        int seconds = atoi(info.printTime);
        hours = seconds / 3600;
        minutes = seconds / 60 % 60;
        if (minutes > 29)
            hours++;
        char text[40] = {0};
        snprintf(text, sizeof(text), "%dh", hours);
        if (printTimeText[0] != 0)
            lv_label_set_text(labelPrintTimeValue, text);
    }
    if (labelStorageValue != NULL) {
        float shown = 0.0f;
        float total = 0.0f;
        total = (float)atof(info.storageTotal);
        shown = (float)atof(info.storageShown);
        shown = shown / 1024.0f;
        total = total / 1024.0f;
        char text[20] = {0};
        snprintf(text, sizeof(text), "%.1f/%.1fGB", shown, total);
        lv_label_set_text(labelStorageValue, text);
    }
}

void AboutDeviceShowServer(int server)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1846", "refresh the server info,state:%d", server);
    switch (server) {
    case 1:
        lv_dropdown_set_selected(dropdownServer, 0);
        break;
    case 2:
        lv_dropdown_set_selected(dropdownServer, 1);
        break;
    case 3:
        lv_dropdown_set_selected(dropdownServer, 2);
        break;
    case 4:
        lv_dropdown_set_selected(dropdownServer, 3);
        break;
    default:
        break;
    }
}

void AboutDeviceShowFactoryTestType(int type)
{
    if (dropdownTestType == NULL)
        return;
    if (type < 0 || type > 4)
        type = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1864", "refresh the factory test type:%d", type);
    lv_dropdown_set_selected(dropdownTestType, type);
}

void AboutDeviceShowLevelData(int length, const char *data, char factory)
{
    LV_UNUSED(length);
    LV_UNUSED(factory);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1870", "refresh the factoryleveldata:%s", data);
    char text[1024] = {0};
    char copy[1024] = {0};
    if (data != NULL) {
        memcpy(text, &data[1], strlen(data));
        memcpy(copy, &data[1], strlen(data));
    }
    char *part = strtok(text, "\t");
    int count = 0;
    while (part != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1883", "single level data : %s,count: %d", part, count);
        count++;
        part = strtok(NULL, "\t");
    }
    int pointCount = 0;
    pointCount = (int)sqrt((double)count);
    lv_table_set_row_cnt(tableLevel, pointCount);
    lv_table_set_col_cnt(tableLevel, pointCount);
    logcImpl(2, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1892", "level point count:%d", pointCount);
    char *point = strtok(copy, "\t");
    float side = (float)sqrt((double)count);
    int col = 0;
    int row = (int)side;
    count = 0;
    while (point != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1901", "single level data : %s,count: %d", point, count);
        if (count - (int)side * (count / (int)side) != 0) {
            col++;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1905", "1data:%d,%d", col, row);
            lv_table_set_cell_value(tableLevel, row, col, point);
        } else {
            col = 0;
            row--;
            if (row < 0)
                break;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:1913", "2data:%d,%d", col, row);
            lv_table_set_cell_value(tableLevel, row, col, point);
            lv_table_set_col_width(tableLevel, row, 60);
        }
        count++;
        point = strtok(NULL, "\t");
    }
}

void AboutDeviceShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (aboutDeviceLabelTitle != NULL)
        lv_label_set_text(aboutDeviceLabelTitle, textAboutThisPrinter_2[language]);
    if (aboutDeviceLabelBack != NULL)
        lv_label_set_text(aboutDeviceLabelBack, textBack[language]);
    if (labelDeviceName != NULL)
        lv_label_set_text(labelDeviceName, textDeviceName[language]);
    if (labelSN != NULL)
        lv_label_set_text(labelSN, textSN[language]);
    if (labelFirmwareVersion != NULL)
        lv_label_set_text(labelFirmwareVersion, textFirmwareVersion[language]);
    if (aboutDeviceLabelMac != NULL)
        lv_label_set_text(aboutDeviceLabelMac, textMac[language]);
    if (labelPrintTime != NULL)
        lv_label_set_text(labelPrintTime, textPrintTime[language]);
    if (labelStorage != NULL)
        lv_label_set_text(labelStorage, textStorage[language]);
}

static void ClearBoxSns(void)
{
    for (int i = 0; i <= 3; i++)
        ShowBoxSn("", i);
}

static void ShowBoxSns(void)
{
    ClearBoxSns();
    int count = 0;
    if (labelFirstBoxSn != NULL)
        lv_label_set_text(labelFirstBoxSn, "");
    for (int i = 0; i <= 3; i++) {
        CfsBox *box = GetCfsBox(i);
        if (box == NULL || box->present == 0) {
            ShowBoxSn("", i);
        } else {
            if (i == 3) {
                if (labelBox4 != NULL)
                    lv_label_set_text_fmt(labelBox4, "%s-%d", box->isPro == 1 ? "CFS 2" : "CFS ", box->number);
            } else if (i == 1) {
                if (labelBox2 != NULL)
                    lv_label_set_text_fmt(labelBox2, "%s-%d", box->isPro == 1 ? "CFS 2" : "CFS ", box->number);
            } else if (i == 2) {
                if (labelBox3 != NULL)
                    lv_label_set_text_fmt(labelBox3, "%s-%d", box->isPro == 1 ? "CFS 2" : "CFS ", box->number);
            } else if (labelBox1 != NULL) {
                lv_label_set_text_fmt(labelBox1, "%s-%d", box->isPro == 1 ? "CFS 2" : "CFS ", box->number);
            }
            ShowBoxSn(box->serial, box->number - 1);
            count++;
            if (count == 1) {
                if (labelFirstBox != NULL)
                    lv_label_set_text_fmt(labelFirstBox, "%s-%d", box->isPro == 1 ? "CFS 2" : "CFS ", box->number);
                if (labelFirstBoxSn != NULL)
                    lv_label_set_text(labelFirstBoxSn, box->serial);
            }
        }
    }
}

static void ShowBoxSn(const char *sn, char index)
{
    if (index > 3)
        return;
    switch (index) {
    case 0:
        if (labelBoxSn1 != NULL)
            lv_label_set_text(labelBoxSn1, sn != NULL ? sn : "");
        if (sn == NULL || *sn == '\0') {
            if (labelBox1 != NULL)
                lv_obj_add_flag(labelBox1, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (labelBox1 != NULL)
                lv_obj_clear_flag(labelBox1, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 1:
        if (labelBoxSn2 != NULL)
            lv_label_set_text(labelBoxSn2, sn != NULL ? sn : "");
        if (sn == NULL || *sn == '\0') {
            if (labelBox2 != NULL)
                lv_obj_add_flag(labelBox2, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (labelBox2 != NULL)
                lv_obj_clear_flag(labelBox2, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 2:
        if (labelBoxSn3 != NULL)
            lv_label_set_text(labelBoxSn3, sn != NULL ? sn : "");
        if (sn == NULL || *sn == '\0') {
            if (labelBox3 != NULL)
                lv_obj_add_flag(labelBox3, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (labelBox3 != NULL)
                lv_obj_clear_flag(labelBox3, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 3:
        if (labelBoxSn4 != NULL)
            lv_label_set_text(labelBoxSn4, sn != NULL ? sn : "");
        if (sn == NULL || *sn == '\0') {
            if (labelBox4 != NULL)
                lv_obj_add_flag(labelBox4, LV_OBJ_FLAG_HIDDEN);
        } else {
            if (labelBox4 != NULL)
                lv_obj_clear_flag(labelBox4, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    default:
        break;
    }
}

static void PlaceFacts(char withBoxes)
{
    int top = 10;
    int gap = 50;
    int bottom = 10;
    lv_obj_update_layout(labelStorage);
    lv_coord_t height = lv_obj_get_height(labelStorage);
    if (height <= 27)
        height = 28;
    gap = (312 - top - bottom - height - 140) / 5;
    if (withBoxes != 0) {
        lv_coord_t boxHeight = lv_obj_get_height(panelFirstBox);
        gap = (312 - top - bottom - boxHeight - height - 140) / 6;
        lv_obj_clear_flag(panelFirstBox, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(panelFirstBox, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_align_to(labelFirmwareVersion, labelDeviceName, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    lv_obj_align_to(labelFirmwareValue, labelNameValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, gap);
    lv_obj_align_to(aboutDeviceLabelMac, labelFirmwareVersion, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    lv_obj_align_to(labelMacValue, labelFirmwareValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, gap);
    lv_obj_align_to(labelSN, aboutDeviceLabelMac, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    lv_obj_align_to(labelSnValue, labelMacValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, gap);
    lv_obj_align_to(labelPrintTime, labelSN, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    lv_obj_align_to(labelPrintTimeValue, labelSnValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, gap);
    lv_obj_align_to(labelStorage, labelPrintTime, LV_ALIGN_OUT_BOTTOM_LEFT, 0, gap);
    lv_obj_align_to(labelStorageValue, labelPrintTimeValue, LV_ALIGN_OUT_BOTTOM_RIGHT, 0, gap);
}

static void OpenFactoryPanelFromUsb(void)
{
    if (systemState.udisk) {
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (IsFilamentMoving()) {
            ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char path[256] = {0};
        DeviceState state = GetDeviceState();
        snprintf(path, sizeof(path), "%s/%s", state.udiskPath, GetFactoryPanelMark());
        logcImpl(1, "k1_horizontal_ui/ui_Screen_AboutDevice.c:2159", "the path %s", path);
        if (access(path, F_OK) == 0) {
            BlockSideBar(true);
            HideSideBar();
            lv_obj_clear_flag(panelFactory, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(buttonBoardTest, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_clear_flag(buttonMachineTest, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_set_style_bg_opa(buttonBoardTest, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_opa(buttonMachineTest, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}
