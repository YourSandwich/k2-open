/* The versions of printer and CFS; a touch on a row asks for a newer one and leads to the update.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_VersionCheck.c (0x105a2c-0x108be8), 1:1 reference. GPLv3. */
#include "ui_Screen_VersionCheck.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Updateversion.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_Screen_VersionCheck;
static lv_obj_t *panelNavigation;
static lv_obj_t *imageHome;
static lv_obj_t *imageAxisMove;
static lv_obj_t *imageFiles;
static lv_obj_t *imageSettings;
static lv_obj_t *imageService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *labelTitle;
static lv_obj_t *panelLine;
static lv_obj_t *labelMore;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static VersionRow *printerRow;
static VersionRow *boxRows[4];
static lv_obj_t *panelMoreInfo;
static lv_obj_t *panelCode;
static lv_obj_t *imageCloseCode;
static lv_obj_t *qrcode;
static lv_obj_t *labelMoreInfo;

static void ShowBoxVersion(unsigned char number, char *version, unsigned char index);

static void ForgetBoxes(void)
{
    for (int i = 0; i <= 3; i++) {
        ShowBoxVersion(i + 1, "", i);
        if (boxRows[i] != NULL && boxRows[i]->panel != NULL)
            lv_obj_add_flag(boxRows[i]->panel, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowBoxes(void)
{
    int row = 0;
    for (int i = 0; i <= 3; i++) {
        CfsBox *box = GetCfsBox(i);
        if (box == NULL || box->present == 0)
            continue;
        ShowBoxVersion(box->number, box->version, row);
        row++;
    }
}

static void HideMoreInfo(char hidden)
{
    if (hidden != 0) {
        lv_obj_add_flag(panelMoreInfo, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_clear_flag(panelMoreInfo, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int page = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (page) {
        case 0:
            ChangePage(PAGE_PRINT_HOME);
            break;
        case 1:
            ChangePage(PAGE_AXIS_MOVE);
            break;
        case 2:
            ChangePage(PAGE_FILE_MANAGE);
            break;
        case 3:
            ChangePage(PAGE_SETTINGS);
            break;
        case 4:
            ChangePage(PAGE_CUSTOMER_SERVICE);
            break;
        default:
            break;
        }
    }
}

static void ui_event_Screen_VersionCheck(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *data __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        ForgetBoxes();
        ShowBoxes();
        settingsVersionFlag++;
        if (settingsVersionFlag <= 0)
            settingsVersionFlag = 1;
        EnterUpdatePage(1);
        if (CountCfsBoxes() != 0) {
            checkCfsVersionFlag++;
            if (checkCfsVersionFlag <= 0)
                checkCfsVersionFlag = 1;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_VersionCheck.c:132", "-------------enter upgrade");
            EnterUpdatePage(5);
        }
    }
}

static void ui_event_privacyForPrinter(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *button = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED && target == button)
        ChangePage(PAGE_SETTINGS);
}

static void ui_event_privacyForBox(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *button = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED && target == button)
        ChangePage(PAGE_SETTINGS);
}

static void ui_event_printerRow(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowPrivacyMsgbox(textYourConsentToThePrivacyPolicy[language], textReconsider[language],
                              textAgree[language], ui_event_privacyForPrinter, ui_event_privacyForPrinter);
            return;
        }
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_VersionCheck.c:197",
                     "updateversion page:machine state is print %d,don't start the print", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        ShowWaiting(true);
        EnterUpdatePage(1);
    }
}

static void ui_event_boxRow(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowPrivacyMsgbox(textYourConsentToThePrivacyPolicy[language], textReconsider[language],
                              textAgree[language], ui_event_privacyForBox, ui_event_privacyForBox);
            return;
        }
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_VersionCheck.c:221",
                     "updateversion page:machine state is print %d,don't start the print", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        VersionRow *row = lv_event_get_user_data(e);
        if (row == NULL || row->nameLabel == NULL) {
            ShowMsgbox("CFS不存在", NULL, 1000, lv_scr_act());
            return;
        }
        char *name = lv_label_get_text(row->nameLabel);
        if (name == NULL) {
            ShowMsgbox("错误的CFS", NULL, 1000, lv_scr_act());
            return;
        }
        int box = FindBoxText(name);
        if (box < 0 || box > 3) {
            ShowMsgbox("无效的CFS", NULL, 1000, lv_scr_act());
            return;
        }
        ShowWaiting(true);
        char mask = 1 << box;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_VersionCheck.c:247", "-------------ota upgrade %0x, cfs index %d", mask,
                 box);
        UpdateversionSetFromCheck(box + 1);
        CmdGetBoxUpgradeOnline(mask);
    }
}

static void ui_event_labelMoreVersionInfo(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    void *data __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED)
        HideMoreInfo(0);
}

static void ui_event_panel13(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    void *data __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED)
        HideMoreInfo(1);
}

static VersionRow *CreateRow(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, const char *name,
                             void (*callback)(lv_event_t *), void *data)
{
    VersionRow *row = malloc(sizeof(VersionRow));
    if (row == NULL)
        return NULL;
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, 318);
    lv_obj_set_height(panel, 90);
    lv_obj_set_align(panel, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(panel, x);
    lv_obj_set_y(panel, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x454850), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (data == NULL)
        data = row;
    lv_obj_add_event_cb(panel, callback, LV_EVENT_CLICKED, data);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *nameLabel = lv_label_create(panel);
    lv_obj_set_width(nameLabel, 260);
    lv_obj_set_height(nameLabel, LV_SIZE_CONTENT);
    lv_obj_set_x(nameLabel, 16);
    lv_obj_set_y(nameLabel, 10);
    lv_label_set_text(nameLabel, name);
    lv_obj_set_style_text_color(nameLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(nameLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(nameLabel, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(nameLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *versionLabel = lv_label_create(panel);
    lv_obj_set_width(versionLabel, 260);
    lv_obj_set_height(versionLabel, LV_SIZE_CONTENT);
    lv_obj_set_x(versionLabel, 16);
    lv_obj_set_y(versionLabel, 51);
    lv_label_set_text(versionLabel, "固件：");
    lv_obj_set_style_text_color(versionLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(versionLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(versionLabel, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(versionLabel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *newDot = lv_obj_create(panel);
    lv_obj_set_width(newDot, 9);
    lv_obj_set_height(newDot, 9);
    lv_obj_set_align(newDot, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(newDot, -10);
    lv_obj_set_y(newDot, 15);
    lv_obj_clear_flag(newDot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(newDot, lv_color_hex(0xF55254), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(newDot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(newDot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(newDot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(newDot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(newDot, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(newDot, LV_OBJ_FLAG_HIDDEN);
    row->panel = panel;
    row->nameLabel = nameLabel;
    row->versionLabel = versionLabel;
    row->newDot = newDot;
    return row;
}

bool VersionRowSetPressed(VersionRow *row, void (*callback)(lv_event_t *), void *data)
{
    if (row == NULL || row->panel == NULL || callback == NULL)
        return false;
    lv_obj_add_event_cb(row->panel, callback, LV_EVENT_CLICKED, data);
    return true;
}

void ui_Screen_VersionCheck_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_VersionCheck = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_VersionCheck, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(ui_Screen_VersionCheck, ui_event_Screen_VersionCheck, LV_EVENT_ALL, NULL);
    panelBody = lv_obj_create(ui_Screen_VersionCheck);
    lv_obj_set_size(panelBody, 720, 480);
    lv_obj_align(panelBody, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNavigation = lv_obj_create(ui_Screen_VersionCheck);
    lv_obj_set_size(panelNavigation, 80, 480);
    lv_obj_align(panelNavigation, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelNavigation, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelNavigation, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panelNavigation, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHome = lv_img_create(panelNavigation);
    lv_img_set_src(imageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(imageHome, 80);
    lv_obj_set_height(imageHome, 96);
    lv_obj_add_flag(imageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageAxisMove = lv_img_create(panelNavigation);
    lv_img_set_src(imageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(imageAxisMove, 80);
    lv_obj_set_height(imageAxisMove, 96);
    lv_obj_add_flag(imageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSettings = lv_img_create(panelNavigation);
    lv_img_set_src(imageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(imageSettings, 80);
    lv_obj_set_height(imageSettings, 96);
    lv_obj_add_flag(imageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageService = lv_img_create(panelNavigation);
    lv_img_set_src(imageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(imageService, 80);
    lv_obj_set_height(imageService, 96);
    lv_obj_add_flag(imageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(imageHome, ui_event_navigation, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(imageAxisMove, ui_event_navigation, LV_EVENT_CLICKED, (void *)1);
    lv_obj_add_event_cb(imageFiles, ui_event_navigation, LV_EVENT_CLICKED, (void *)2);
    lv_obj_add_event_cb(imageSettings, ui_event_navigation, LV_EVENT_CLICKED, (void *)3);
    lv_obj_add_event_cb(imageService, ui_event_navigation, LV_EVENT_CLICKED, (void *)4);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_size(panelContent, 696, 456);
    lv_obj_align(panelContent, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelContent, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(panelContent);
    lv_label_set_text(labelTitle, textVersionChecking[language]);
    lv_obj_set_size(labelTitle, LV_SIZE_CONTENT, 110);
    lv_obj_set_style_text_align(labelTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelTitle, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_set_style_text_color(labelTitle, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelLine = lv_obj_create(panelContent);
    lv_obj_set_size(panelLine, 660, 1);
    lv_obj_align(panelLine, LV_ALIGN_TOP_MID, 0, 65);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel == 1015) {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
            printerRow = CreateRow(panelContent, 20, 82, "Z2", ui_event_printerRow, "Z2");
        } else {
            printerRow = CreateRow(panelContent, 20, 82, "K2", ui_event_printerRow, "K2");
        }
    } else if (deviceModel == 1014) {
        if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            printerRow = CreateRow(panelContent, 20, 82, "GS-04", ui_event_printerRow, "GS-04");
        } else {
            printerRow = CreateRow(panelContent, 20, 82, "K2 Pro", ui_event_printerRow, "K2 Pro");
        }
    } else if (deviceModel == 1017) {
        printerRow = CreateRow(panelContent, 20, 82, "M300", ui_event_printerRow, "M300");
    } else if (deviceModel == 1018) {
        printerRow = CreateRow(panelContent, 20, 82, "M350", ui_event_printerRow, "M350");
    } else {
        printerRow = CreateRow(panelContent, 20, 82, "K2 Plus", ui_event_printerRow, "K2 Plus");
    }
    int i = 0;
    int x = 358;
    int y = 82;
    for (i = 0; i <= 3; i++) {
        char text[8] = {0};
        snprintf(text, sizeof(text), "CFS%d", i + 1);
        if ((i & 1) != 0) {
            x = 20;
            y += 107;
        } else {
            x = 358;
        }
        boxRows[i] = CreateRow(panelContent, x, y, text, ui_event_boxRow, NULL);
        if (boxRows[i] != NULL && boxRows[i]->panel != NULL)
            lv_obj_add_flag(boxRows[i]->panel, LV_OBJ_FLAG_HIDDEN);
    }
    labelMore = lv_label_create(panelContent);
    lv_label_set_text(labelMore, textMoreVersionInfo[language]);
    lv_obj_set_size(labelMore, 530, 60);
    lv_obj_set_style_text_align(labelMore, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelMore, LV_LABEL_LONG_WRAP);
    lv_obj_align_to(labelMore, panelContent, LV_ALIGN_BOTTOM_LEFT, 32, 0);
    lv_obj_set_style_text_color(labelMore, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMore, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_decor(labelMore, LV_TEXT_DECOR_UNDERLINE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(labelMore, ui_event_labelMoreVersionInfo, LV_EVENT_ALL, NULL);
    lv_obj_add_flag(labelMore, LV_OBJ_FLAG_HIDDEN);
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_size(buttonBack, 116, 60);
    lv_obj_set_style_pad_all(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_FLOATING);
    lv_obj_align(buttonBack, LV_ALIGN_BOTTOM_RIGHT, -18, -10);
    lv_obj_add_event_cb(buttonBack, ui_event_navigation, LV_EVENT_CLICKED, (void *)3);
    labelBack = lv_label_create(buttonBack);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_size(labelBack, 110, 60);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelBack, LV_LABEL_LONG_DOT);
    lv_obj_align_to(labelBack, buttonBack, LV_ALIGN_CENTER, 0, 15);
    lv_obj_set_style_text_color(labelBack, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelMoreInfo = lv_obj_create(ui_Screen_VersionCheck);
    lv_obj_set_size(panelMoreInfo, 800, 480);
    lv_obj_align(panelMoreInfo, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(panelMoreInfo, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelMoreInfo, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelMoreInfo, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMoreInfo, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelMoreInfo, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelMoreInfo, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelMoreInfo, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelMoreInfo, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelCode = lv_obj_create(panelMoreInfo);
    lv_obj_set_size(panelCode, 384, LV_SIZE_CONTENT);
    lv_obj_align(panelCode, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelCode, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelCode, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelCode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelCode, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelCode, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageCloseCode = lv_img_create(panelCode);
    lv_img_set_src(imageCloseCode, &ui_img_shared_23x23);
    lv_obj_set_width(imageCloseCode, LV_SIZE_CONTENT);
    lv_obj_set_height(imageCloseCode, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageCloseCode, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(imageCloseCode, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageCloseCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(imageCloseCode, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(imageCloseCode, LV_ALIGN_TOP_RIGHT, -10, 10);
    lv_obj_set_ext_click_area(imageCloseCode, 40);
    qrcode = lv_qrcode_create(panelCode, 166, lv_color_hex(0xFFFFFF), lv_color_hex(0x2D2E31));
    lv_obj_set_width(qrcode, 166);
    lv_obj_set_height(qrcode, 166);
    lv_obj_align(qrcode, LV_ALIGN_TOP_MID, 0, 44);
    lv_obj_add_flag(qrcode, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(qrcode, LV_OBJ_FLAG_SCROLLABLE);
    char text[256] = {0};
    switch (deviceModel) {
    case 1003:
        if (isModel1007) {
            if (GetLanguage() == 0) {
                snprintf(text, sizeof(text),
                         "https://www.crealitycloud.cn/product/details/K1C-657a6a0390363532a53a1c68");
            } else {
                snprintf(text, sizeof(text),
                         "https://www.crealitycloud.com/product/details/K1C-657a6b06dab2ad10abe7f4ff");
            }
        } else if (GetLanguage() == 0) {
            snprintf(text, sizeof(text), "https://www.crealitycloud.cn/product/details/644a32275abbb0be0651c9ed");
        } else {
            snprintf(text, sizeof(text), "https://www.crealitycloud.com/product/details/644a3313b508e0e6e4f5d884");
        }
        break;
    case 1004:
    case 1013:
    case 1014:
    case 1015:
    case 1016:
    case 1017:
    case 1018:
        snprintf(text, sizeof(text), "https://www.crealitycloud.com/product");
        break;
    }
    lv_qrcode_update(qrcode, text, strlen(text));
    labelMoreInfo = lv_label_create(panelCode);
    lv_label_set_text(labelMoreInfo, textUseTheCrealityCloudAppTo_4[language]);
    lv_obj_set_size(labelMoreInfo, 340, LV_SIZE_CONTENT);
    lv_obj_set_style_text_align(labelMoreInfo, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(labelMoreInfo, LV_ALIGN_TOP_MID, 0, 226);
    lv_obj_set_style_text_color(labelMoreInfo, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMoreInfo, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelMoreInfo, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panelMoreInfo, ui_event_panel13, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageCloseCode, ui_event_panel13, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelCode, ui_event_panel13, LV_EVENT_ALL, NULL);
    HideMoreInfo(1);
}

void VersionCheckShowLanguage(void)
{
    unsigned char language = GetLanguage();
    lv_label_set_text(labelTitle, textVersionChecking[language]);
    lv_label_set_text(labelBack, textBack[language]);
    lv_label_set_text(labelMore, textMoreVersionInfo[language]);
    lv_label_set_text(labelMoreInfo, textUseTheCrealityCloudAppTo_4[language]);
    if (printerRow != NULL && printerRow->versionLabel != NULL)
        LabelSetName(printerRow->versionLabel, textFirmware[language]);
    for (int i = 0; i <= 3; i++) {
        if (boxRows[i] != NULL && boxRows[i]->versionLabel != NULL)
            LabelSetName(boxRows[i]->versionLabel, textFirmware[language]);
    }
}

void VersionCheckShowVersion(const char *version)
{
    if (version == NULL || printerRow == NULL || printerRow->versionLabel == NULL)
        return;
    char text[20] = {0};
    snprintf(text, sizeof(text), "%s", version);
    LabelSetValue(printerRow->versionLabel, text);
    if (deviceModel == 1016) {
        if (printerRow != NULL && printerRow->nameLabel != NULL)
            lv_label_set_text(printerRow->nameLabel, "GS-03");
    } else if (deviceModel == 1013) {
        if (printerRow != NULL && printerRow->nameLabel != NULL)
            lv_label_set_text(printerRow->nameLabel, "K2 Plus");
    } else if (deviceModel == 1018) {
        if (printerRow != NULL && printerRow->nameLabel != NULL)
            lv_label_set_text(printerRow->nameLabel, "M350");
    } else if (deviceModel == 1015) {
        if (printerRow != NULL && printerRow->nameLabel != NULL) {
            if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
                lv_label_set_text(printerRow->nameLabel, "Z2");
            } else {
                lv_label_set_text(printerRow->nameLabel, "K2");
            }
        }
    } else if (deviceModel == 1014) {
        if (printerRow != NULL && printerRow->nameLabel != NULL) {
            if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
                lv_label_set_text(printerRow->nameLabel, "GS-04");
            } else {
                lv_label_set_text(printerRow->nameLabel, "K2 Pro");
            }
        }
    } else if (deviceModel == 1017 && printerRow != NULL && printerRow->nameLabel != NULL) {
        lv_label_set_text(printerRow->nameLabel, "M300");
    }
}

static void ShowBoxVersion(unsigned char number, char *version, unsigned char index)
{
    if (number > 4 || version == NULL || index > 3)
        return;
    char text[20] = {0};
    snprintf(text, sizeof(text), "%s", version);
    if (boxRows[index] != NULL && boxRows[index]->versionLabel != NULL)
        LabelSetValue(boxRows[index]->versionLabel, version);
    if (boxRows[index] != NULL && boxRows[index]->nameLabel != NULL) {
        const char *name = GetBoxText(number - 1);
        if (name != NULL) {
            lv_label_set_text(boxRows[index]->nameLabel, name);
        } else {
            lv_label_set_text(boxRows[index]->nameLabel, "");
        }
    }
    if (boxRows[index] != NULL && boxRows[index]->panel != NULL)
        lv_obj_clear_flag(boxRows[index]->panel, LV_OBJ_FLAG_HIDDEN);
    return;
}

void VersionCheckShowNew(bool there)
{
    if (printerRow != NULL && printerRow->newDot != NULL) {
        if (there) {
            lv_obj_clear_flag(printerRow->newDot, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(printerRow->newDot, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void VersionCheckShowNewBoxes(unsigned char boxes, bool there)
{
    (void)there;
    if (boxes == 0 || boxes > 15)
        return;
    signed char count = 0;
    for (int i = 0; i <= 3; i++) {
        CfsBox *box = GetCfsBox(i);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_VersionCheck.c:770", "-----------box info %p", box);
        if (box == NULL || box->present == 0)
            continue;
        count++;
        char mask = 1 << (box->number - 1);
        if ((mask & 15) == 0)
            continue;
        if ((mask & boxes) == 0)
            continue;
        if (boxRows[count - 1] != NULL && boxRows[count - 1]->newDot != NULL)
            lv_obj_clear_flag(boxRows[count - 1]->newDot, LV_OBJ_FLAG_HIDDEN);
    }
}

void VersionCheckHideNewBoxes(void)
{
    signed char count = 4;
    for (int i = 0; i < count; i++) {
        if (boxRows[i] != NULL && boxRows[i]->newDot != NULL)
            lv_obj_add_flag(boxRows[i]->newDot, LV_OBJ_FLAG_HIDDEN);
    }
}

bool IsVersionCheckShown(void)
{
    if (lv_scr_act() == ui_Screen_VersionCheck)
        return true;
    return false;
}
