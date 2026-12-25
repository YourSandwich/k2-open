/* First start: what the self-check needs and how long it takes. Start opens the page that moves and heats the printer.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestTips.c (0xe2130-0xe3da8), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestTips.h"

#include <stdio.h>
#include <string.h>

#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_Screen_SelftestTips;
lv_obj_t *selftestTipsLabelSelfCheck;
lv_obj_t *selftestTipsButtonPrev;
lv_obj_t *selftestTipsLabelSkip;
lv_obj_t *selftestTipsPanelContent;
lv_obj_t *selftestTipsButtonSkip;
lv_obj_t *selftestTipsPanelBody;
lv_obj_t *labelWelcomeToTheSelfCheck;
lv_obj_t *labelTipBed;
lv_obj_t *selftestTipsLabelStart;
lv_obj_t *labelTipTime;
lv_obj_t *selftestTipsImageMachine;
lv_obj_t *selftestTipsLabelPrev;
lv_obj_t *panelTips;
lv_obj_t *selftestTipsButtonStart;

static void ui_event_buttonStart(lv_event_t *e);
static void ui_event_buttonPrev(lv_event_t *e);
static void ui_event_buttonSkip(lv_event_t *e);
static void ui_event_Screen_SelftestTips(lv_event_t *e);
static void ShowLanguage(void);

void ui_Screen_SelftestTips_screen_init(void)
{
    ui_Screen_SelftestTips = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestTips, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SelftestTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SelftestTips, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestTips, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsPanelBody = lv_obj_create(ui_Screen_SelftestTips);
    lv_obj_set_width(selftestTipsPanelBody, 800);
    lv_obj_set_height(selftestTipsPanelBody, 480);
    lv_obj_set_align(selftestTipsPanelBody, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(selftestTipsPanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestTipsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestTipsPanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestTipsPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestTipsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(selftestTipsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(selftestTipsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(selftestTipsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(selftestTipsPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char language = GetLanguage();
    selftestTipsLabelSelfCheck = lv_label_create(selftestTipsPanelBody);
    lv_obj_set_width(selftestTipsLabelSelfCheck, 600);
    lv_obj_set_height(selftestTipsLabelSelfCheck, 34);
    lv_obj_set_x(selftestTipsLabelSelfCheck, 0);
    lv_obj_set_y(selftestTipsLabelSelfCheck, 20);
    lv_obj_set_align(selftestTipsLabelSelfCheck, LV_ALIGN_TOP_MID);
    lv_label_set_text(selftestTipsLabelSelfCheck, textSelfCheck_2[language]);
    lv_obj_set_style_text_color(selftestTipsLabelSelfCheck, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestTipsLabelSelfCheck, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestTipsLabelSelfCheck, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestTipsLabelSelfCheck, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsButtonStart = lv_btn_create(selftestTipsPanelBody);
    lv_obj_set_width(selftestTipsButtonStart, 146);
    lv_obj_set_height(selftestTipsButtonStart, 60);
    lv_obj_set_x(selftestTipsButtonStart, 459);
    lv_obj_set_y(selftestTipsButtonStart, 400);
    lv_obj_add_flag(selftestTipsButtonStart, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestTipsButtonStart, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestTipsButtonStart, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestTipsButtonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestTipsButtonStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestTipsButtonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestTipsButtonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsLabelStart = lv_label_create(selftestTipsButtonStart);
    lv_obj_set_width(selftestTipsLabelStart, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestTipsLabelStart, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestTipsLabelStart, LV_ALIGN_CENTER);
    lv_label_set_text(selftestTipsLabelStart, textStart_3[language]);
    lv_obj_set_style_text_color(selftestTipsLabelStart, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestTipsLabelStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestTipsLabelStart, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsButtonPrev = lv_btn_create(selftestTipsPanelBody);
    lv_obj_set_width(selftestTipsButtonPrev, 146);
    lv_obj_set_height(selftestTipsButtonPrev, 60);
    lv_obj_set_x(selftestTipsButtonPrev, 200);
    lv_obj_set_y(selftestTipsButtonPrev, 400);
    lv_obj_set_align(selftestTipsButtonPrev, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(selftestTipsButtonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestTipsButtonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestTipsButtonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestTipsButtonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestTipsButtonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestTipsButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestTipsButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsLabelPrev = lv_label_create(selftestTipsButtonPrev);
    lv_obj_set_width(selftestTipsLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestTipsLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestTipsLabelPrev, LV_ALIGN_CENTER);
    lv_label_set_text(selftestTipsLabelPrev, textPrev[language]);
    lv_obj_set_style_text_color(selftestTipsLabelPrev, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestTipsLabelPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestTipsLabelPrev, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsButtonSkip = lv_btn_create(selftestTipsPanelBody);
    lv_obj_set_width(selftestTipsButtonSkip, 120);
    lv_obj_set_height(selftestTipsButtonSkip, 50);
    lv_obj_set_x(selftestTipsButtonSkip, 660);
    lv_obj_set_y(selftestTipsButtonSkip, 14);
    lv_obj_add_flag(selftestTipsButtonSkip, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestTipsButtonSkip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestTipsButtonSkip, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestTipsButtonSkip, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestTipsButtonSkip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestTipsButtonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestTipsButtonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(selftestTipsButtonSkip, LV_OBJ_FLAG_HIDDEN);
    selftestTipsLabelSkip = lv_label_create(selftestTipsButtonSkip);
    lv_obj_set_width(selftestTipsLabelSkip, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestTipsLabelSkip, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestTipsLabelSkip, LV_ALIGN_CENTER);
    lv_label_set_text(selftestTipsLabelSkip, textSkip[language]);
    lv_obj_set_style_text_color(selftestTipsLabelSkip, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestTipsLabelSkip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestTipsLabelSkip, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsPanelContent = lv_obj_create(selftestTipsPanelBody);
    lv_obj_set_width(selftestTipsPanelContent, 243);
    lv_obj_set_height(selftestTipsPanelContent, 294);
    lv_obj_set_x(selftestTipsPanelContent, 20);
    lv_obj_set_y(selftestTipsPanelContent, 74);
    lv_obj_clear_flag(selftestTipsPanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestTipsPanelContent, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestTipsPanelContent, lv_color_hex(0x1C1C1D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestTipsPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(selftestTipsPanelContent, lv_color_hex(0x080809), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(selftestTipsPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(selftestTipsPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(selftestTipsPanelContent, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestTipsPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(selftestTipsPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(selftestTipsPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(selftestTipsPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(selftestTipsPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestTipsImageMachine = lv_img_create(selftestTipsPanelContent);
    lv_img_set_src(selftestTipsImageMachine, &ui_img_shared_244x244);
    lv_obj_set_width(selftestTipsImageMachine, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestTipsImageMachine, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestTipsImageMachine, LV_ALIGN_CENTER);
    lv_obj_add_flag(selftestTipsImageMachine, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(selftestTipsImageMachine, LV_OBJ_FLAG_SCROLLABLE);
    panelTips = lv_obj_create(selftestTipsPanelBody);
    lv_obj_set_width(panelTips, 505);
    lv_obj_set_height(panelTips, 294);
    lv_obj_set_x(panelTips, 275);
    lv_obj_set_y(panelTips, 74);
    lv_obj_clear_flag(panelTips, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTips, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTips, lv_color_hex(0x1C1C1E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTips, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_color(panelTips, lv_color_hex(0x080808), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_main_stop(panelTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_stop(panelTips, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_grad_dir(panelTips, LV_GRAD_DIR_VER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelTips, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelWelcomeToTheSelfCheck = lv_label_create(panelTips);
    lv_obj_set_width(labelWelcomeToTheSelfCheck, 460);
    lv_obj_set_height(labelWelcomeToTheSelfCheck, LV_SIZE_CONTENT);
    lv_obj_set_x(labelWelcomeToTheSelfCheck, 27);
    lv_obj_set_y(labelWelcomeToTheSelfCheck, 20);
    lv_label_set_text(labelWelcomeToTheSelfCheck, textWelcomeToTheSelfCheck[language]);
    lv_obj_set_style_text_letter_space(labelWelcomeToTheSelfCheck, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelWelcomeToTheSelfCheck, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelWelcomeToTheSelfCheck, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelWelcomeToTheSelfCheck, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelWelcomeToTheSelfCheck, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTipBed = lv_label_create(panelTips);
    lv_obj_set_width(labelTipBed, 460);
    lv_obj_set_height(labelTipBed, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelTipBed, LV_LABEL_LONG_WRAP);
    lv_obj_set_x(labelTipBed, 27);
    lv_obj_set_y(labelTipBed, 62);
    lv_label_set_text(labelTipBed, text1PleaseEnsureThatThePrint[language]);
    lv_obj_set_style_text_color(labelTipBed, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTipBed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTipBed, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTipBed, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTipTime = lv_label_create(panelTips);
    lv_label_set_long_mode(labelTipTime, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(labelTipTime, 460);
    lv_obj_set_height(labelTipTime, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTipTime, 27);
    lv_obj_set_y(labelTipTime, 105);
    lv_obj_set_style_text_color(labelTipTime, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTipTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTipTime, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTipTime, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(selftestTipsButtonStart, ui_event_buttonStart, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestTipsButtonPrev, ui_event_buttonPrev, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestTipsButtonSkip, ui_event_buttonSkip, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SelftestTips, ui_event_Screen_SelftestTips, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ChangePage(PAGE_SELFTEST_ALL);
    }
}

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (uiStart.agreePrivacy == 0 || !HasNetwork()) {
            ChangePage(PAGE_SELFTEST_DEVICE_BINDING);
        } else {
            ChangePage(PAGE_SELFTEST_VERSION_CHECK);
        }
    }
}

static void ui_event_buttonSkip(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
}

static void ui_event_Screen_SelftestTips(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        char text[256] = {0};
        switch (deviceModel - 1000) {
        case 2:
            lv_img_set_src(selftestTipsImageMachine, &ui_img_shared_244x244);
            break;
        case 3:
            if (isModel1007) {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "K1C_Machine.png");
            } else {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "K1_Machine.png");
            }
            lv_img_set_src(selftestTipsImageMachine, text);
            break;
        case 13:
        case 16:
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_test_tip_k2plus_machine.png");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestTips.c:283", "--------------tip machine %s", text);
            lv_img_set_src(selftestTipsImageMachine, text);
            break;
        case 18:
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_test_tip_f028_machine.png");
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestTips.c:289", "--------------tip machine %s", text);
            lv_img_set_src(selftestTipsImageMachine, text);
            break;
        case 15:
            if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                         "img_test_tip_Z2_machine.png");
            } else {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                         "img_test_tip_k2_machine.png");
            }
            lv_img_set_src(selftestTipsImageMachine, text);
            break;
        case 14:
            if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                         "img_test_tip_GS04_machine.png");
            } else {
                snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                         "img_test_tip_k2pro_machine.png");
            }
            lv_img_set_src(selftestTipsImageMachine, text);
            break;
        case 17:
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_test_tip_k2_s1_mchine.png");
            lv_img_set_src(selftestTipsImageMachine, text);
            break;
        case 4:
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(), "K1MAX_Machine.png");
            lv_img_set_src(selftestTipsImageMachine, text);
            break;
        }
        ShowLanguage();
    }
}

static void ShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (selftestTipsLabelSelfCheck != NULL) {
        lv_label_set_text(selftestTipsLabelSelfCheck, textSelfCheck_2[language]);
    }
    if (selftestTipsLabelStart != NULL) {
        lv_label_set_text(selftestTipsLabelStart, textStart_3[language]);
        FitLabel(selftestTipsLabelStart, lv_font24.font, 0, 0, 220, 0);
        lv_obj_update_layout(selftestTipsButtonStart);
        FitButton(selftestTipsButtonStart, selftestTipsLabelStart, 10, 0, 146, 60);
    }
    if (selftestTipsLabelPrev != NULL) {
        lv_label_set_text(selftestTipsLabelPrev, textPrev[language]);
    }
    if (selftestTipsLabelSkip != NULL) {
        lv_label_set_text(selftestTipsLabelSkip, textSkip[language]);
    }
    if (labelWelcomeToTheSelfCheck != NULL) {
        lv_label_set_text(labelWelcomeToTheSelfCheck, textWelcomeToTheSelfCheck[language]);
    }
    if (labelTipBed != NULL) {
        lv_label_set_text(labelTipBed, text1PleaseEnsureThatThePrint[language]);
    }
    if (labelTipTime != NULL) {
        lv_label_set_text(labelTipTime, text2TheSelfCheckTakesAbout[language]);
    }
    if (labelTipBed != NULL && labelWelcomeToTheSelfCheck != NULL) {
        lv_obj_align_to(labelTipBed, labelWelcomeToTheSelfCheck, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 15);
    }
    if (labelTipTime != NULL && labelTipBed != NULL) {
        lv_obj_align_to(labelTipTime, labelTipBed, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    }
}
