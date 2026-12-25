/* Wi-Fi, in the first start: the networks around, one to choose, and whether the cable is in.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestNetwork.c (0xdd6d0-0xe0068), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestNetwork.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Widgets.h"

WifiNetwork selftestNetworks[100] = {0};
lv_obj_t *ui_Screen_SelftestNetwork;
static bool isShown;
static unsigned char chosenState; /* 0 needs a password, 1 known, 2 connected, 3 another one, 4 open */
lv_obj_t *selftestNetworkButtonNext;
lv_obj_t *selftestNetworkLabelNext;
lv_obj_t *selftestNetworkPanelContent;
lv_obj_t *selftestNetworkLabelWiredState;
lv_obj_t *selftestNetworkLabelPrev;
lv_obj_t *selftestNetworkLabelTitle;
lv_obj_t *panelWired;
lv_obj_t *imageWiredArrow;
lv_obj_t *selftestNetworkLabelSkip;
lv_obj_t *selftestNetworkButtonPrev;
lv_obj_t *panelNetworks;
lv_obj_t *selftestNetworkImageWired;
lv_obj_t *selftestNetworkButtonSkip;
lv_obj_t *selftestNetworkLabelWired;
void *selftestNetworkUnused3;

static void ui_event_buttonNext(lv_event_t *e);
static void ui_event_buttonPrev(lv_event_t *e);
static void ui_event_buttonSkip(lv_event_t *e);
static void ui_event_Screen_SelftestNetwork(lv_event_t *e);
static WifiNetwork CreateNetwork(lv_obj_t *parent, lv_align_t align, lv_coord_t x, lv_coord_t y);
static void ShowLanguage(void);

void ui_Screen_SelftestNetwork_screen_init(void)
{
    ui_Screen_SelftestNetwork = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestNetwork, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SelftestNetwork, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SelftestNetwork, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestNetwork, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char language = GetLanguage();
    selftestNetworkPanelContent = lv_obj_create(ui_Screen_SelftestNetwork);
    lv_obj_set_width(selftestNetworkPanelContent, 800);
    lv_obj_set_height(selftestNetworkPanelContent, 480);
    lv_obj_set_align(selftestNetworkPanelContent, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(selftestNetworkPanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestNetworkPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestNetworkPanelContent, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestNetworkPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestNetworkPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(selftestNetworkPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(selftestNetworkPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(selftestNetworkPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(selftestNetworkPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkLabelTitle = lv_label_create(selftestNetworkPanelContent);
    lv_obj_set_width(selftestNetworkLabelTitle, 600);
    lv_obj_set_height(selftestNetworkLabelTitle, 34);
    lv_obj_set_x(selftestNetworkLabelTitle, 0);
    lv_obj_set_y(selftestNetworkLabelTitle, 20);
    lv_obj_set_align(selftestNetworkLabelTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(selftestNetworkLabelTitle, textLetsGetConnected[language]);
    lv_obj_set_style_text_color(selftestNetworkLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestNetworkLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestNetworkLabelTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestNetworkLabelTitle, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkButtonNext = lv_btn_create(selftestNetworkPanelContent);
    lv_obj_set_width(selftestNetworkButtonNext, 146);
    lv_obj_set_height(selftestNetworkButtonNext, 60);
    lv_obj_set_x(selftestNetworkButtonNext, -200);
    lv_obj_set_y(selftestNetworkButtonNext, 400);
    lv_obj_set_align(selftestNetworkButtonNext, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(selftestNetworkButtonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestNetworkButtonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestNetworkButtonNext, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestNetworkButtonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestNetworkButtonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestNetworkButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestNetworkButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkLabelNext = lv_label_create(selftestNetworkButtonNext);
    lv_obj_set_width(selftestNetworkLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestNetworkLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestNetworkLabelNext, LV_ALIGN_CENTER);
    lv_label_set_text(selftestNetworkLabelNext, textNext[language]);
    lv_obj_set_style_text_color(selftestNetworkLabelNext, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestNetworkLabelNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestNetworkLabelNext, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkButtonPrev = lv_btn_create(selftestNetworkPanelContent);
    lv_obj_set_width(selftestNetworkButtonPrev, 146);
    lv_obj_set_height(selftestNetworkButtonPrev, 60);
    lv_obj_set_x(selftestNetworkButtonPrev, 200);
    lv_obj_set_y(selftestNetworkButtonPrev, 400);
    lv_obj_set_align(selftestNetworkButtonPrev, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(selftestNetworkButtonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestNetworkButtonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestNetworkButtonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestNetworkButtonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestNetworkButtonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestNetworkButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestNetworkButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkLabelPrev = lv_label_create(selftestNetworkButtonPrev);
    lv_obj_set_width(selftestNetworkLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestNetworkLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestNetworkLabelPrev, LV_ALIGN_CENTER);
    lv_label_set_text(selftestNetworkLabelPrev, textPrev[language]);
    lv_obj_set_style_text_color(selftestNetworkLabelPrev, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestNetworkLabelPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestNetworkLabelPrev, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelWired = lv_obj_create(selftestNetworkPanelContent);
    lv_obj_set_width(panelWired, 780);
    lv_obj_set_height(panelWired, 50);
    lv_obj_set_x(panelWired, 10);
    lv_obj_set_y(panelWired, 90);
    lv_obj_clear_flag(panelWired, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelWired, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelWired, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelWired, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelWired, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelWired, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelWired, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkImageWired = lv_img_create(panelWired);
    lv_img_set_src(selftestNetworkImageWired, &ui_img_shared_29x29);
    lv_obj_set_width(selftestNetworkImageWired, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestNetworkImageWired, LV_SIZE_CONTENT);
    lv_obj_set_x(selftestNetworkImageWired, 17);
    lv_obj_set_y(selftestNetworkImageWired, 5);
    lv_obj_add_flag(selftestNetworkImageWired, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(selftestNetworkImageWired, LV_OBJ_FLAG_SCROLLABLE);
    selftestNetworkLabelWired = lv_label_create(panelWired);
    lv_obj_set_width(selftestNetworkLabelWired, 300);
    lv_obj_set_height(selftestNetworkLabelWired, 28);
    lv_obj_set_x(selftestNetworkLabelWired, 58);
    lv_obj_set_y(selftestNetworkLabelWired, 5);
    lv_label_set_text(selftestNetworkLabelWired, textLocalAreaConnection[language]);
    lv_obj_set_style_text_color(selftestNetworkLabelWired, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestNetworkLabelWired, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestNetworkLabelWired, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestNetworkLabelWired, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkLabelWiredState = lv_label_create(panelWired);
    lv_obj_set_height(selftestNetworkLabelWiredState, 28);
    lv_obj_set_width(selftestNetworkLabelWiredState, LV_SIZE_CONTENT);
    lv_obj_set_x(selftestNetworkLabelWiredState, -39);
    lv_obj_set_y(selftestNetworkLabelWiredState, 5);
    lv_obj_set_align(selftestNetworkLabelWiredState, LV_ALIGN_TOP_RIGHT);
    lv_label_set_text(selftestNetworkLabelWiredState, textNotConnected[language]);
    lv_obj_set_style_text_color(selftestNetworkLabelWiredState, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestNetworkLabelWiredState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestNetworkLabelWiredState, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestNetworkLabelWiredState, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageWiredArrow = lv_img_create(panelWired);
    lv_img_set_src(imageWiredArrow, &ui_img_shared_14x28);
    lv_obj_set_width(imageWiredArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageWiredArrow, LV_SIZE_CONTENT);
    lv_obj_set_x(imageWiredArrow, -15);
    lv_obj_set_y(imageWiredArrow, 5);
    lv_obj_set_align(imageWiredArrow, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(imageWiredArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageWiredArrow, LV_OBJ_FLAG_SCROLLABLE);
    panelNetworks = lv_obj_create(selftestNetworkPanelContent);
    lv_obj_set_width(panelNetworks, 760);
    lv_obj_set_height(panelNetworks, 232);
    lv_obj_set_x(panelNetworks, 20);
    lv_obj_set_y(panelNetworks, 156);
    lv_obj_set_style_radius(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNetworks, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelNetworks, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(panelNetworks, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(panelNetworks, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestNetworkButtonSkip = lv_btn_create(selftestNetworkPanelContent);
    lv_obj_set_width(selftestNetworkButtonSkip, 120);
    lv_obj_set_height(selftestNetworkButtonSkip, 50);
    lv_obj_align(selftestNetworkButtonSkip, LV_ALIGN_TOP_RIGHT, -14, 13);
    lv_obj_add_flag(selftestNetworkButtonSkip, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestNetworkButtonSkip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestNetworkButtonSkip, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestNetworkButtonSkip, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestNetworkButtonSkip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestNetworkButtonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestNetworkButtonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(selftestNetworkButtonSkip, LV_OBJ_FLAG_HIDDEN);
    selftestNetworkLabelSkip = lv_label_create(selftestNetworkButtonSkip);
    lv_obj_set_width(selftestNetworkLabelSkip, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestNetworkLabelSkip, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestNetworkLabelSkip, LV_ALIGN_CENTER);
    lv_label_set_text(selftestNetworkLabelSkip, textSkip[language]);
    lv_obj_set_style_text_color(selftestNetworkLabelSkip, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestNetworkLabelSkip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestNetworkLabelSkip, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(selftestNetworkButtonNext, ui_event_buttonNext, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestNetworkButtonPrev, ui_event_buttonPrev, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestNetworkButtonSkip, ui_event_buttonSkip, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SelftestNetwork, ui_event_Screen_SelftestNetwork, LV_EVENT_ALL, NULL);
    switch (deviceModel - 1000) {
    case 3:
        lv_obj_add_flag(panelWired, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(panelNetworks, 20);
        lv_obj_set_y(panelNetworks, 100);
        break;
    case 4:
        lv_obj_clear_flag(panelWired, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(panelNetworks, 20);
        lv_obj_set_y(panelNetworks, 156);
        break;
    case 13:
    case 16:
    case 18:
        lv_obj_clear_flag(panelWired, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(panelNetworks, 20);
        lv_obj_set_y(panelNetworks, 156);
        break;
    case 15:
    case 17:
        lv_obj_add_flag(panelWired, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_height(panelNetworks, 290);
        lv_obj_set_x(panelNetworks, 20);
        lv_obj_set_y(panelNetworks, 90);
        break;
    case 14:
        lv_obj_clear_flag(panelWired, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_x(panelNetworks, 20);
        lv_obj_set_y(panelNetworks, 156);
        break;
    default:
        break;
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_TIMEZONE);
    }
}

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_SELFTEST_PRIVACY_POLICY);
    }
}

static void ui_event_buttonSkip(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_TIMEZONE);
    }
}

static void ui_event_Screen_SelftestNetwork(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestNetwork.c:296", "load the selftest network connect page");
        ShowLanguage();
        isShown = 1;
        CmdGetWifiState();
        CmdGetNetworks();
        ShowWaiting(1);
    }
    if (code == LV_EVENT_SCREEN_UNLOADED) {
        isShown = 0;
    }
}

static void ui_event_network(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    char unused = 0;
    LV_UNUSED(unused);
    switch (code) {
    case LV_EVENT_CLICKED: {
        WifiNetwork *network = lv_event_get_user_data(e);
        chosenState = network->state;
        char *name = lv_label_get_text(network->nameLabel);
        if (name == NULL) {
            return;
        }
        switch (chosenState) {
        case 3:
            ShowWifiConnect(lv_scr_act(), "", 1);
            break;
        case 2:
            ShowWifiDialog(0, target, network);
            break;
        case 1:
            ShowWifiDialog(1, target, network);
            break;
        case 0:
            ShowWifiConnect(lv_scr_act(), name, 0);
            break;
        default:
            break;
        }
        break;
    }
    default:
        break;
    }
}

void SelftestNetworkShowNetworks(char *list, int length)
{
    (void)length;
    if (!isShown || ui_Screen_SelftestNetwork == NULL || panelNetworks == NULL) {
        return;
    }
    char name[60];
    char type[10] = {0};
    char level[10] = {0};
    char encryption[256] = {0};
    char unused = 0;
    char unused2 = 0;
    LV_UNUSED(unused);
    LV_UNUSED(unused2);
    unsigned char count = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestNetwork.c:369", "get data : %s", list);
    char *line = strtok(list, "\t");
    lv_obj_clean(panelNetworks);
    memset(selftestNetworks, 0, sizeof(selftestNetworks));
    count = 0;
    while (line != NULL) {
        int found = sscanf(line, "%[^\013]\013%[^\013]\013%[^\013]\013%[^\013]", name, type, level, encryption);
        if (found < 3) {
            logcImpl(3, "k1_horizontal_ui/ui_Screen_SelftestNetwork.c:381",
                     "explain the wifi data error,result count:%d", found);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestNetwork.c:385",
                 "wifi name : %s, type : %s, dis : %s, encryption_type : %s", name, type, level, encryption);
        if (count > 99) {
            return;
        }
        selftestNetworks[count] = CreateNetwork(panelNetworks, LV_ALIGN_TOP_LEFT, 0, 0);
        char path[256] = {0};
        SetWifiPicture(path, WifiLevelToBars(atoi(level)));
        switch (type[0]) {
        case '2': {
            lv_obj_align(selftestNetworks[count].nameLabel, LV_ALIGN_TOP_LEFT, 0, 0);
            lv_obj_align_to(selftestNetworks[count].ipLabel, selftestNetworks[count].nameLabel,
                            LV_ALIGN_OUT_BOTTOM_LEFT, 0, 0);
            lv_label_set_text(selftestNetworks[count].nameLabel, name);
            lv_label_set_text_fmt(selftestNetworks[count].ipLabel, "IP:%s", wifiIp);
            lv_obj_set_style_text_color(selftestNetworks[count].nameLabel, lv_color_hex(0x17CC5F),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(selftestNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(selftestNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
            char statePath[256] = {0};
            snprintf(statePath, sizeof(statePath), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "state_normal.png");
            lv_img_set_src(selftestNetworks[count].stateImage, statePath);
            lv_img_set_src(selftestNetworks[count].levelImage, path);
            selftestNetworks[count].state = 2;
            lv_obj_add_event_cb(selftestNetworks[count].button, ui_event_network, LV_EVENT_CLICKED,
                                &selftestNetworks[count]);
            count++;
            break;
        }
        case '1':
            lv_label_set_text(selftestNetworks[count].nameLabel, name);
            lv_obj_set_style_text_color(selftestNetworks[count].nameLabel, lv_color_hex(0xFFFFFF),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_add_flag(selftestNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
            lv_img_set_src(selftestNetworks[count].levelImage, path);
            lv_obj_add_flag(selftestNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
            selftestNetworks[count].state = 1;
            lv_obj_add_event_cb(selftestNetworks[count].button, ui_event_network, LV_EVENT_CLICKED,
                                &selftestNetworks[count]);
            count++;
            break;
        case '0':
            lv_label_set_text(selftestNetworks[count].nameLabel, name);
            lv_obj_set_style_text_color(selftestNetworks[count].nameLabel, lv_color_hex(0xFFFFFF),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_img_set_src(selftestNetworks[count].levelImage, path);
            lv_obj_add_flag(selftestNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
            if (strcmp(encryption, "[ESS]") == 0) {
                selftestNetworks[count].state = 4;
                lv_obj_add_flag(selftestNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
            } else {
                selftestNetworks[count].state = 0;
                lv_obj_clear_flag(selftestNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
                snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "lock.png");
                lv_img_set_src(selftestNetworks[count].stateImage, path);
            }
            lv_obj_add_event_cb(selftestNetworks[count].button, ui_event_network, LV_EVENT_CLICKED,
                                &selftestNetworks[count]);
            count++;
            break;
        }
        line = strtok(NULL, "\t");
    }
    selftestNetworks[count] = CreateNetwork(panelNetworks, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_label_set_text(selftestNetworks[count].nameLabel, textOtherNetworks[GetLanguage()]);
    lv_obj_set_style_text_color(selftestNetworks[count].nameLabel, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(selftestNetworks[count].stateImage, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(selftestNetworks[count].levelImage, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(selftestNetworks[count].ipLabel, LV_OBJ_FLAG_HIDDEN);
    selftestNetworks[count].state = 3;
    lv_obj_add_event_cb(selftestNetworks[count].button, ui_event_network, LV_EVENT_CLICKED, &selftestNetworks[count]);
}

static WifiNetwork CreateNetwork(lv_obj_t *parent, lv_align_t align, lv_coord_t x, lv_coord_t y)
{
    WifiNetwork network = {0};
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, 760);
    lv_obj_set_height(panel, 60);
    lv_obj_align(panel, align, x, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    network.button = panel;
    lv_obj_t *name = lv_label_create(panel);
    lv_obj_set_width(name, LV_SIZE_CONTENT);
    lv_obj_set_height(name, LV_SIZE_CONTENT);
    lv_obj_align(name, LV_ALIGN_LEFT_MID, 0, 0);
    lv_label_set_text(name, "");
    lv_obj_set_style_text_color(name, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(name, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(name, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    network.nameLabel = name;
    lv_obj_t *ip = lv_label_create(panel);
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
    network.ipLabel = ip;
    lv_obj_t *level = lv_img_create(panel);
    lv_img_set_src(level, &ui_img_shared_30x30_2);
    lv_obj_set_width(level, LV_SIZE_CONTENT);
    lv_obj_set_height(level, LV_SIZE_CONTENT);
    lv_obj_align(level, LV_ALIGN_RIGHT_MID, -20, 0);
    lv_obj_add_flag(level, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(level, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(level, LV_ALIGN_RIGHT_MID, -20, 0);
    network.levelImage = level;
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    lv_obj_t *state = lv_img_create(panel);
    lv_obj_set_width(state, LV_SIZE_CONTENT);
    lv_obj_set_height(state, LV_SIZE_CONTENT);
    lv_obj_add_flag(state, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(state, LV_OBJ_FLAG_SCROLLABLE);
    lv_img_set_src(state, path);
    lv_obj_align_to(state, level, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    network.stateImage = state;
    return network;
}

static void ShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (selftestNetworkLabelTitle != NULL) {
        lv_label_set_text(selftestNetworkLabelTitle, textLetsGetConnected[language]);
        if (language == 2) {
            lv_obj_set_style_text_align(selftestNetworkLabelTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_align(selftestNetworkLabelTitle, LV_TEXT_ALIGN_CENTER,
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    if (selftestNetworkLabelNext != NULL) {
        lv_label_set_text(selftestNetworkLabelNext, textNext[language]);
    }
    if (selftestNetworkLabelPrev != NULL) {
        lv_label_set_text(selftestNetworkLabelPrev, textPrev[language]);
    }
    if (selftestNetworkLabelWired != NULL) {
        lv_label_set_text(selftestNetworkLabelWired, textLocalAreaConnection[language]);
    }
    if (selftestNetworkLabelWiredState != NULL) {
        lv_label_set_text(selftestNetworkLabelWiredState, textNotConnected[language]);
    }
    if (selftestNetworkLabelSkip != NULL) {
        lv_label_set_text(selftestNetworkLabelSkip, textSkip[language]);
        FitLabel(selftestNetworkLabelSkip, lv_font24.font, 0, 0, 220, 0);
        lv_obj_update_layout(selftestNetworkButtonSkip);
        FitButton(selftestNetworkButtonSkip, selftestNetworkLabelSkip, 10, 0, 120, 50);
    }
}

void SelftestNetworkShowWired(bool connected)
{
    if (ui_Screen_SelftestNetwork == NULL) {
        return;
    }
    if (connected) {
        lv_label_set_text(selftestNetworkLabelWiredState, textConnected[GetLanguage()]);
    } else {
        lv_label_set_text(selftestNetworkLabelWiredState, textNotConnected[GetLanguage()]);
    }
}
