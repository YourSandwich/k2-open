/* The network's addresses: address, gateway, mask and name server, as master-server reports them.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_NetworkInfo.c (0xcbcf4-0xcdaa8), 1:1 reference. GPLv3. */
#include "ui_Screen_NetworkInfo.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"

lv_obj_t *ui_Screen_NetworkInfo;
lv_obj_t *labelMask;
lv_obj_t *networkInfoImageFiles;
lv_obj_t *labelDns;
lv_obj_t *networkInfoButtonBack;
lv_obj_t *networkInfoImageHome;
lv_obj_t *networkInfoPanelContent;
lv_obj_t *networkInfoLabelBack;
lv_obj_t *networkInfoLabelTitle;
lv_obj_t *networkInfoPanelTitle;
lv_obj_t *networkInfoImageSettings;
lv_obj_t *networkInfoLabelAddress;
lv_obj_t *networkInfoPanelNavigation;
lv_obj_t *networkInfoImageService;
lv_obj_t *labelGateway;
lv_obj_t *networkInfoPanelBody;
lv_obj_t *networkInfoImageAxisMove;

static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_Screen_NetworkInfo(lv_event_t *e);

void ui_Screen_NetworkInfo_screen_init(void)
{
    ui_Screen_NetworkInfo = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_NetworkInfo, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    networkInfoPanelNavigation = lv_obj_create(ui_Screen_NetworkInfo);
    lv_obj_set_width(networkInfoPanelNavigation, 80);
    lv_obj_set_height(networkInfoPanelNavigation, 480);
    lv_obj_clear_flag(networkInfoPanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(networkInfoPanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(networkInfoPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(networkInfoPanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(networkInfoPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(networkInfoPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(networkInfoPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(networkInfoPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(networkInfoPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoImageHome = lv_img_create(networkInfoPanelNavigation);
    lv_img_set_src(networkInfoImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(networkInfoImageHome, 80);
    lv_obj_set_height(networkInfoImageHome, 96);
    lv_obj_add_flag(networkInfoImageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(networkInfoImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoImageAxisMove = lv_img_create(networkInfoPanelNavigation);
    lv_img_set_src(networkInfoImageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(networkInfoImageAxisMove, 80);
    lv_obj_set_height(networkInfoImageAxisMove, 96);
    lv_obj_set_x(networkInfoImageAxisMove, 0);
    lv_obj_set_y(networkInfoImageAxisMove, 96);
    lv_obj_add_flag(networkInfoImageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(networkInfoImageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoImageFiles = lv_img_create(networkInfoPanelNavigation);
    lv_img_set_src(networkInfoImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(networkInfoImageFiles, 80);
    lv_obj_set_height(networkInfoImageFiles, 96);
    lv_obj_set_x(networkInfoImageFiles, 0);
    lv_obj_set_y(networkInfoImageFiles, 192);
    lv_obj_add_flag(networkInfoImageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(networkInfoImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoImageSettings = lv_img_create(networkInfoPanelNavigation);
    lv_img_set_src(networkInfoImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(networkInfoImageSettings, 80);
    lv_obj_set_height(networkInfoImageSettings, 96);
    lv_obj_set_x(networkInfoImageSettings, 0);
    lv_obj_set_y(networkInfoImageSettings, 288);
    lv_obj_add_flag(networkInfoImageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(networkInfoImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoImageService = lv_img_create(networkInfoPanelNavigation);
    lv_img_set_src(networkInfoImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(networkInfoImageService, 80);
    lv_obj_set_height(networkInfoImageService, 96);
    lv_obj_set_x(networkInfoImageService, 0);
    lv_obj_set_y(networkInfoImageService, 384);
    lv_obj_add_flag(networkInfoImageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(networkInfoImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoPanelBody = lv_obj_create(ui_Screen_NetworkInfo);
    lv_obj_set_width(networkInfoPanelBody, 720);
    lv_obj_set_height(networkInfoPanelBody, 480);
    lv_obj_set_x(networkInfoPanelBody, 80);
    lv_obj_set_y(networkInfoPanelBody, 0);
    lv_obj_clear_flag(networkInfoPanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(networkInfoPanelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(networkInfoPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(networkInfoPanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(networkInfoPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(networkInfoPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(networkInfoPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(networkInfoPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(networkInfoPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoPanelContent = lv_obj_create(networkInfoPanelBody);
    lv_obj_set_width(networkInfoPanelContent, 696);
    lv_obj_set_height(networkInfoPanelContent, 456);
    lv_obj_set_x(networkInfoPanelContent, -1);
    lv_obj_set_y(networkInfoPanelContent, 0);
    lv_obj_set_align(networkInfoPanelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(networkInfoPanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoPanelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(networkInfoPanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(networkInfoPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(networkInfoPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(networkInfoPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(networkInfoPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(networkInfoPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoPanelTitle = lv_obj_create(networkInfoPanelContent);
    lv_obj_set_width(networkInfoPanelTitle, 665);
    lv_obj_set_height(networkInfoPanelTitle, 65);
    lv_obj_set_x(networkInfoPanelTitle, 10);
    lv_obj_set_y(networkInfoPanelTitle, 0);
    lv_obj_clear_flag(networkInfoPanelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoPanelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(networkInfoPanelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(networkInfoPanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(networkInfoPanelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(networkInfoPanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(networkInfoPanelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(networkInfoPanelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(networkInfoPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(networkInfoPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(networkInfoPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(networkInfoPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoLabelTitle = lv_label_create(networkInfoPanelTitle);
    lv_obj_set_width(networkInfoLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(networkInfoLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(networkInfoLabelTitle, 15);
    lv_obj_set_y(networkInfoLabelTitle, 0);
    lv_obj_set_align(networkInfoLabelTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(networkInfoLabelTitle, textNetwork_2[language]);
    lv_obj_set_style_text_color(networkInfoLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(networkInfoLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(networkInfoLabelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoButtonBack = lv_btn_create(networkInfoPanelContent);
    lv_obj_set_width(networkInfoButtonBack, 116);
    lv_obj_set_height(networkInfoButtonBack, 60);
    lv_obj_set_x(networkInfoButtonBack, 560);
    lv_obj_set_y(networkInfoButtonBack, 381);
    lv_obj_add_flag(networkInfoButtonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(networkInfoButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(networkInfoButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(networkInfoButtonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(networkInfoButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(networkInfoButtonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(networkInfoButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(networkInfoButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(networkInfoButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(networkInfoButtonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(networkInfoButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(networkInfoButtonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(networkInfoButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(networkInfoButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(networkInfoButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(networkInfoButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoLabelBack = lv_label_create(networkInfoButtonBack);
    lv_obj_set_width(networkInfoLabelBack, lv_pct(100));
    lv_obj_set_height(networkInfoLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(networkInfoLabelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(networkInfoLabelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(networkInfoLabelBack, textBack[language]);
    lv_obj_set_style_text_align(networkInfoLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(networkInfoLabelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    networkInfoLabelAddress = lv_label_create(networkInfoPanelContent);
    lv_obj_set_width(networkInfoLabelAddress, LV_SIZE_CONTENT);
    lv_obj_set_height(networkInfoLabelAddress, LV_SIZE_CONTENT);
    lv_obj_set_x(networkInfoLabelAddress, 26);
    lv_obj_set_y(networkInfoLabelAddress, 90);
    lv_label_set_long_mode(networkInfoLabelAddress, LV_LABEL_LONG_SCROLL_CIRCULAR);
    char text[40] = {0};
    snprintf(text, sizeof(text), "%s:", textIPAddress[language]);
    lv_label_set_text(networkInfoLabelAddress, text);
    lv_obj_set_style_text_color(networkInfoLabelAddress, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(networkInfoLabelAddress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(networkInfoLabelAddress, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelGateway = lv_label_create(networkInfoPanelContent);
    lv_obj_set_width(labelGateway, LV_SIZE_CONTENT);
    lv_obj_set_height(labelGateway, LV_SIZE_CONTENT);
    lv_obj_set_x(labelGateway, 26);
    lv_obj_set_y(labelGateway, 149);
    lv_label_set_long_mode(labelGateway, LV_LABEL_LONG_SCROLL_CIRCULAR);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:", textGateway[language]);
    lv_label_set_text(labelGateway, text);
    lv_obj_set_style_text_color(labelGateway, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelGateway, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelGateway, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelMask = lv_label_create(networkInfoPanelContent);
    lv_obj_set_width(labelMask, LV_SIZE_CONTENT);
    lv_obj_set_height(labelMask, LV_SIZE_CONTENT);
    lv_obj_set_x(labelMask, 26);
    lv_obj_set_y(labelMask, 208);
    lv_label_set_long_mode(labelMask, LV_LABEL_LONG_SCROLL_CIRCULAR);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:", textSubnetMask[language]);
    lv_label_set_text(labelMask, text);
    lv_obj_set_style_text_color(labelMask, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelMask, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMask, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDns = lv_label_create(networkInfoPanelContent);
    lv_obj_set_width(labelDns, LV_SIZE_CONTENT);
    lv_obj_set_height(labelDns, LV_SIZE_CONTENT);
    lv_obj_set_x(labelDns, 26);
    lv_obj_set_y(labelDns, 268);
    lv_label_set_long_mode(labelDns, LV_LABEL_LONG_SCROLL_CIRCULAR);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:", textDNSServer[language]);
    lv_label_set_text(labelDns, text);
    lv_obj_set_style_text_color(labelDns, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDns, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDns, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(networkInfoButtonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_NetworkInfo, ui_event_Screen_NetworkInfo, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_SETTINGS);
}

static void ui_event_Screen_NetworkInfo(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_NetworkInfo.c:259", "load NetworkInfo page.");
        GetPrinterItem(UI_GET_CURRENT_WIFI_INFO, 1, "1");
    }
}

void NetworkInfoShow(void)
{
    char text[60] = {0};
    snprintf(text, sizeof(text), "%s:%s", textIPAddress[GetLanguage()], wiredIp);
    lv_label_set_text(networkInfoLabelAddress, text);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:%s", textGateway[GetLanguage()], wiredGateway);
    lv_label_set_text(labelGateway, text);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:%s", textSubnetMask[GetLanguage()], wiredSubnetMask);
    lv_label_set_text(labelMask, text);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "%s:%s", textDNSServer[GetLanguage()], wiredDns);
    lv_label_set_text(labelDns, text);
}

void NetworkInfoShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (networkInfoLabelTitle != NULL)
        lv_label_set_text(networkInfoLabelTitle, textNetwork_2[language]);
    if (networkInfoLabelBack != NULL)
        lv_label_set_text(networkInfoLabelBack, textBack[language]);
    char text[80] = {0};
    if (networkInfoLabelAddress != NULL) {
        char *address = lv_label_get_text(networkInfoLabelAddress);
        char *rest = NULL;
        if (address != NULL)
            rest = strchr(address, ':');
        if (rest != NULL) {
            snprintf(text, sizeof(text), "%s%s", textIPAddress[language], rest);
        } else {
            snprintf(text, sizeof(text), "%s:", textIPAddress[language]);
        }
        lv_label_set_text(networkInfoLabelAddress, text);
    }
    if (labelGateway != NULL) {
        char *gateway = lv_label_get_text(labelGateway);
        char *rest = NULL;
        if (gateway != NULL)
            rest = strchr(gateway, ':');
        memset(text, 0, sizeof(text));
        if (rest != NULL) {
            snprintf(text, sizeof(text), "%s%s", textGateway[language], rest);
        } else {
            snprintf(text, sizeof(text), "%s:", textGateway[language]);
        }
        lv_label_set_text(labelGateway, text);
    }
    if (labelMask != NULL) {
        char *mask = lv_label_get_text(labelMask);
        char *rest = NULL;
        if (mask != NULL)
            rest = strchr(mask, ':');
        memset(text, 0, sizeof(text));
        if (rest != NULL) {
            snprintf(text, sizeof(text), "%s%s", textSubnetMask[language], rest);
        } else {
            snprintf(text, sizeof(text), "%s:", textSubnetMask[language]);
        }
        lv_label_set_text(labelMask, text);
    }
    if (labelDns != NULL) {
        char *dns = lv_label_get_text(labelDns);
        char *rest = NULL;
        if (dns != NULL)
            rest = strchr(dns, ':');
        memset(text, 0, sizeof(text));
        if (rest != NULL) {
            snprintf(text, sizeof(text), "%s%s", textDNSServer[language], rest);
        } else {
            snprintf(text, sizeof(text), "%s:", textDNSServer[language]);
        }
        lv_label_set_text(labelDns, text);
    }
}
