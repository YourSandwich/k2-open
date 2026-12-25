/* First start, page 3: the privacy policy; also opened from the settings.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestPrivacyPolicy.c (0xe0068-0xe2130), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestPrivacyPolicy.h"

#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_OFF.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_Screen_SelftestPrivacyPolicy;
static lv_obj_t *panelAsk;
lv_obj_t *labelPolicy;
lv_obj_t *selftestPrivacyPolicyPanelBody;
lv_obj_t *selftestPrivacyPolicyLabelPrev;
lv_obj_t *selftestPrivacyPolicyButtonPrev;
lv_obj_t *checkboxAgree;
lv_obj_t *selftestPrivacyPolicyLabelNext;
lv_obj_t *imageFoot;
lv_obj_t *selftestPrivacyPolicyButtonNext;
lv_obj_t *labelPrivacyPolicy;
lv_obj_t *selftestPrivacyPolicyPanelContent;
lv_obj_t *imageCorner;
lv_obj_t *labelPreface;

static void ui_event_buttonNext(lv_event_t *e);
static void ui_event_buttonPrev(lv_event_t *e);
static void ui_event_checkboxAgree(lv_event_t *e);
static void ui_event_Screen_SelftestPrivacyPolicy(lv_event_t *e);
static void ui_event_imageCorner(lv_event_t *e);
static void AskToAgree(void);

void ui_Screen_SelftestPrivacyPolicy_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_SelftestPrivacyPolicy = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestPrivacyPolicy, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_SelftestPrivacyPolicy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_SelftestPrivacyPolicy, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestPrivacyPolicy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestPrivacyPolicyPanelBody = lv_obj_create(ui_Screen_SelftestPrivacyPolicy);
    lv_obj_set_width(selftestPrivacyPolicyPanelBody, 800);
    lv_obj_set_height(selftestPrivacyPolicyPanelBody, 480);
    lv_obj_set_align(selftestPrivacyPolicyPanelBody, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(selftestPrivacyPolicyPanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestPrivacyPolicyPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestPrivacyPolicyPanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestPrivacyPolicyPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestPrivacyPolicyPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(selftestPrivacyPolicyPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(selftestPrivacyPolicyPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(selftestPrivacyPolicyPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(selftestPrivacyPolicyPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrivacyPolicy = lv_label_create(selftestPrivacyPolicyPanelBody);
    lv_obj_set_width(labelPrivacyPolicy, 600);
    lv_obj_set_height(labelPrivacyPolicy, 34);
    lv_obj_set_x(labelPrivacyPolicy, 0);
    lv_obj_set_y(labelPrivacyPolicy, 20);
    lv_obj_set_align(labelPrivacyPolicy, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelPrivacyPolicy, textPrivacyPolicy[language]);
    lv_obj_set_style_text_color(labelPrivacyPolicy, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPrivacyPolicy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPrivacyPolicy, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrivacyPolicy, lv_font32.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestPrivacyPolicyButtonNext = lv_btn_create(selftestPrivacyPolicyPanelBody);
    lv_obj_set_width(selftestPrivacyPolicyButtonNext, 146);
    lv_obj_set_height(selftestPrivacyPolicyButtonNext, 60);
    lv_obj_set_x(selftestPrivacyPolicyButtonNext, -200);
    lv_obj_set_y(selftestPrivacyPolicyButtonNext, 400);
    lv_obj_set_align(selftestPrivacyPolicyButtonNext, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(selftestPrivacyPolicyButtonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestPrivacyPolicyButtonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestPrivacyPolicyButtonNext, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestPrivacyPolicyButtonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestPrivacyPolicyButtonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestPrivacyPolicyButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestPrivacyPolicyButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestPrivacyPolicyLabelNext = lv_label_create(selftestPrivacyPolicyButtonNext);
    lv_obj_set_width(selftestPrivacyPolicyLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestPrivacyPolicyLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestPrivacyPolicyLabelNext, LV_ALIGN_CENTER);
    lv_label_set_text(selftestPrivacyPolicyLabelNext, textNext[language]);
    lv_obj_set_style_text_color(selftestPrivacyPolicyLabelNext, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestPrivacyPolicyLabelNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestPrivacyPolicyLabelNext, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPreface = lv_label_create(selftestPrivacyPolicyPanelBody);
    lv_obj_set_width(labelPreface, 600);
    lv_obj_set_height(labelPreface, 28);
    lv_obj_set_x(labelPreface, 45);
    lv_obj_set_y(labelPreface, 57);
    lv_label_set_text(labelPreface, textPreface[language]);
    lv_obj_set_style_text_color(labelPreface, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPreface, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPreface, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPreface, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestPrivacyPolicyButtonPrev = lv_btn_create(selftestPrivacyPolicyPanelBody);
    lv_obj_set_width(selftestPrivacyPolicyButtonPrev, 146);
    lv_obj_set_height(selftestPrivacyPolicyButtonPrev, 60);
    lv_obj_align(selftestPrivacyPolicyButtonPrev, LV_ALIGN_TOP_LEFT, 200, 400);
    lv_obj_add_flag(selftestPrivacyPolicyButtonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestPrivacyPolicyButtonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestPrivacyPolicyButtonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestPrivacyPolicyButtonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestPrivacyPolicyButtonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestPrivacyPolicyButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestPrivacyPolicyButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestPrivacyPolicyLabelPrev = lv_label_create(selftestPrivacyPolicyButtonPrev);
    lv_obj_set_width(selftestPrivacyPolicyLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestPrivacyPolicyLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestPrivacyPolicyLabelPrev, LV_ALIGN_CENTER);
    lv_label_set_text(selftestPrivacyPolicyLabelPrev, textPrev[language]);
    lv_obj_set_style_text_color(selftestPrivacyPolicyLabelPrev, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestPrivacyPolicyLabelPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestPrivacyPolicyLabelPrev, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestPrivacyPolicyPanelContent = lv_obj_create(selftestPrivacyPolicyPanelBody);
    lv_obj_set_width(selftestPrivacyPolicyPanelContent, 687);
    lv_obj_set_height(selftestPrivacyPolicyPanelContent, 289);
    lv_obj_set_x(selftestPrivacyPolicyPanelContent, 0);
    lv_obj_set_y(selftestPrivacyPolicyPanelContent, 96);
    lv_obj_set_align(selftestPrivacyPolicyPanelContent, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(selftestPrivacyPolicyPanelContent, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(selftestPrivacyPolicyPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestPrivacyPolicyPanelContent, lv_color_hex(0x000000),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestPrivacyPolicyPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestPrivacyPolicyPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(selftestPrivacyPolicyPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPolicy = lv_label_create(selftestPrivacyPolicyPanelContent);
    lv_obj_add_flag(labelPolicy, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_width(labelPolicy, 687);
    lv_obj_set_height(labelPolicy, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelPolicy, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelPolicy, "");
    lv_obj_set_style_text_color(labelPolicy, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPolicy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPolicy, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPolicy, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelPolicy, 1);
    imageFoot = lv_img_create(selftestPrivacyPolicyPanelBody);
    lv_img_set_src(imageFoot, &ui_img_shared_800x126);
    lv_obj_set_width(imageFoot, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFoot, LV_SIZE_CONTENT);
    lv_obj_set_x(imageFoot, 0);
    lv_obj_set_y(imageFoot, 270);
    lv_obj_set_align(imageFoot, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(imageFoot, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFoot, LV_OBJ_FLAG_SCROLLABLE);
    checkboxAgree = lv_checkbox_create(imageFoot);
    lv_checkbox_set_text(checkboxAgree, textIHaveReadAndAgreeTo[language]);
    lv_obj_set_width(checkboxAgree, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxAgree, LV_SIZE_CONTENT);
    lv_obj_align(checkboxAgree, LV_ALIGN_BOTTOM_MID, 0, -15);
    lv_obj_add_flag(checkboxAgree, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxAgree, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxAgree, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxAgree, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxAgree, 6, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxAgree, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxAgree, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxAgree, 6, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxAgree, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxAgree, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxAgree, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(checkboxAgree, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_state(checkboxAgree, LV_STATE_CHECKED);
    imageCorner = lv_img_create(ui_Screen_SelftestPrivacyPolicy);
    lv_obj_set_width(imageCorner, 23);
    lv_obj_set_height(imageCorner, 23);
    lv_obj_align(imageCorner, LV_ALIGN_TOP_RIGHT, -26, 26);
    lv_obj_add_flag(imageCorner, LV_OBJ_FLAG_CLICKABLE);
    lv_img_set_src(imageCorner, &ui_img_shared_23x23);
    lv_obj_set_ext_click_area(imageCorner, 40);
    lv_obj_add_flag(imageCorner, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(checkboxAgree, ui_event_checkboxAgree, LV_EVENT_ALL, selftestPrivacyPolicyButtonNext);
    lv_obj_add_event_cb(selftestPrivacyPolicyButtonNext, ui_event_buttonNext, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestPrivacyPolicyButtonPrev, ui_event_buttonPrev, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_SelftestPrivacyPolicy, ui_event_Screen_SelftestPrivacyPolicy, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageCorner, ui_event_imageCorner, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (!isFirstStart) {
            if (lv_obj_has_state(checkboxAgree, LV_STATE_CHECKED)) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestPrivacyPolicy.c:213", "agree the PrivacyPolicy.");
                CmdSetAgreePrivacy(1);
                CmdSetDataCollect(1);
                ChangePage(PAGE_SETTINGS);
            } else {
                AskToAgree();
            }
        } else {
            if (lv_obj_has_state(checkboxAgree, LV_STATE_CHECKED)) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestPrivacyPolicy.c:227", "agree the PrivacyPolicy.");
                CmdSetAgreePrivacy(1);
                CmdSetDataCollect(1);
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestPrivacyPolicy.c:233", "disagree the PrivacyPolicy.");
                CmdSetAgreePrivacy(0);
                CmdSetDataCollect(0);
                SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 3, "61");
            }
            ChangePage(PAGE_SELFTEST_NETWORK);
        }
    }
}

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (!isFirstStart) {
            if (HasNewPrivacyPolicy() != 0) {
                ChangePage(PAGE_PRINT_HOME);
                ShowPrivacyUpdate();
            } else {
                ChangePage(PAGE_SETTINGS);
            }
        } else if (HasNewPrivacyPolicy() != 0) {
            ChangePage(PAGE_CHANGE_LANGUAGE);
            ShowPrivacyUpdate();
        } else {
            ChangePage(PAGE_SELFTEST_CLEAR_AREA);
        }
    }
}

static void ui_event_checkboxAgree(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *button = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (button == NULL) {
            return;
        }
        if (isFirstStart) {
            return;
        }
    }
}

static void ClearText(lv_timer_t *timer)
{
    (void)timer;
    if (labelPolicy != NULL) {
        lv_label_set_text(labelPolicy, "");
    }
    if (selftestPrivacyPolicyPanelContent != NULL) {
        lv_obj_scroll_to(selftestPrivacyPolicyPanelContent, 0, 0, LV_ANIM_OFF);
    }
    if (checkboxAgree != NULL) {
        lv_obj_clear_flag(checkboxAgree, LV_OBJ_FLAG_HIDDEN);
    }
    if (selftestPrivacyPolicyButtonNext != NULL) {
        lv_obj_clear_flag(selftestPrivacyPolicyButtonNext, LV_OBJ_FLAG_HIDDEN);
    }
    if (selftestPrivacyPolicyButtonPrev != NULL) {
        lv_obj_align(selftestPrivacyPolicyButtonPrev, LV_ALIGN_TOP_LEFT, 200, 400);
    }
    if (GetSystemConfig().agreePrivacy != 0) {
        lv_obj_add_state(checkboxAgree, LV_STATE_CHECKED);
    } else {
        lv_obj_clear_state(checkboxAgree, LV_STATE_CHECKED);
    }
}

static void FillText(lv_timer_t *timer)
{
    (void)timer;
    if (labelPolicy != NULL) {
        lv_label_set_text(labelPolicy, textShenzhenCreality3DTechnologyCoLtd[GetLanguage()]);
    }
}

static void ui_event_Screen_SelftestPrivacyPolicy(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    unsigned char language = GetLanguage();
    if (code == LV_EVENT_SCREEN_LOADED) {
        char text[640] = {0};
        memcpy(text, textShenzhenCreality3DTechnologyCoLtd[language], 639);
        if (!isFirstStart) {
            if (selftestPrivacyPolicyLabelPrev != NULL) {
                lv_label_set_text(selftestPrivacyPolicyLabelPrev, textBack[language]);
            }
            if (selftestPrivacyPolicyLabelNext != NULL) {
                lv_label_set_text(selftestPrivacyPolicyLabelNext, textOK_2[language]);
            }
            if (selftestPrivacyPolicyButtonNext != NULL) {
                lv_obj_clear_state(selftestPrivacyPolicyButtonNext, LV_STATE_DISABLED);
            }
        } else {
            if (selftestPrivacyPolicyLabelPrev != NULL) {
                lv_label_set_text(selftestPrivacyPolicyLabelPrev, textPrev[language]);
            }
            if (selftestPrivacyPolicyLabelNext != NULL) {
                lv_label_set_text(selftestPrivacyPolicyLabelNext, textNext[language]);
            }
        }
        if (HasNewPrivacyPolicy() != 0) {
            if (selftestPrivacyPolicyButtonPrev != NULL) {
                lv_obj_align(selftestPrivacyPolicyButtonPrev, LV_ALIGN_TOP_MID, 0, 400);
            }
            if (selftestPrivacyPolicyButtonNext != NULL) {
                lv_obj_add_flag(selftestPrivacyPolicyButtonNext, LV_OBJ_FLAG_HIDDEN);
            }
            if (checkboxAgree != NULL) {
                lv_obj_add_flag(checkboxAgree, LV_OBJ_FLAG_HIDDEN);
            }
            if (selftestPrivacyPolicyLabelPrev != NULL) {
                lv_label_set_text(selftestPrivacyPolicyLabelPrev, textBack[language]);
            }
        }
        if (labelPolicy != NULL) {
            lv_label_set_text(labelPolicy, text);
        }
        lv_timer_t *timer = lv_timer_create(FillText, 60, NULL);
        lv_timer_set_repeat_count(timer, 1);
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        lv_timer_t *timer = lv_timer_create(ClearText, 400, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

static void ui_event_imageCorner(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    LV_UNUSED(code);
}

void SelftestPrivacyPolicyShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelPrivacyPolicy != NULL) {
        lv_label_set_text(labelPrivacyPolicy, textPrivacyPolicy[language]);
    }
    if (labelPreface != NULL) {
        lv_label_set_text(labelPreface, textPreface[language]);
    }
    if (checkboxAgree != NULL) {
        lv_checkbox_set_text(checkboxAgree, textIHaveReadAndAgreeTo[language]);
    }
}

static void CloseAsk(void)
{
    if (panelAsk != NULL) {
        lv_obj_del(panelAsk);
        panelAsk = NULL;
    }
}

static void AskAnswered(lv_event_t *e)
{
    char *answer = lv_event_get_user_data(e);
    if (answer == NULL) {
        return;
    }
    if (atoi(answer) == 2) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestPrivacyPolicy.c:445", "disagree the PrivacyPolicy.");
        CmdSetAgreePrivacy(0);
        CmdSetDataCollect(0);
        SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 3, "61");
    }
    BlockSideBarByDialog(0);
    CloseAsk();
    ChangePage(PAGE_SETTINGS);
}

static void AskToAgree(void)
{
    if (IsScreenOff()) {
        CloseScreenOff();
    }
    unsigned char language = GetLanguage();
    panelAsk = lv_obj_create(lv_layer_top());
    lv_obj_set_width(panelAsk, 800);
    lv_obj_set_height(panelAsk, 480);
    lv_obj_clear_flag(panelAsk, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelAsk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelAsk, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelAsk, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelAsk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelAsk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(panelAsk);
    lv_obj_set_width(panel, 418);
    lv_obj_set_height(panel, 300);
    lv_obj_set_align(panel, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_y(label, 20);
    lv_obj_set_align(label, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL);
    lv_label_set_text(label, textTips[language]);
    lv_obj_set_style_text_color(label, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelIfYouDontAgree = lv_label_create(panel);
    lv_obj_set_width(labelIfYouDontAgree, 400);
    lv_obj_set_height(labelIfYouDontAgree, 172);
    lv_obj_align_to(labelIfYouDontAgree, label, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    lv_label_set_long_mode(labelIfYouDontAgree, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelIfYouDontAgree, textIfYouDontAgreeToThe[language]);
    lv_obj_add_flag(labelIfYouDontAgree, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_text_color(labelIfYouDontAgree, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelIfYouDontAgree, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelIfYouDontAgree, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelIfYouDontAgree, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    int top = 146;
    lv_obj_t *buttonCancel = lv_btn_create(panel);
    lv_obj_set_width(buttonCancel, top);
    lv_obj_set_height(buttonCancel, 60);
    lv_obj_align(buttonCancel, LV_ALIGN_TOP_LEFT, 28, 220);
    lv_obj_add_flag(buttonCancel, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonCancel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonCancel, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonCancel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCancel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonCancel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonCancel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelCancel = lv_label_create(buttonCancel);
    lv_obj_set_width(labelCancel, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCancel, LV_SIZE_CONTENT);
    lv_obj_set_align(labelCancel, LV_ALIGN_CENTER);
    lv_label_set_text(labelCancel, textCancel_3[language]);
    lv_obj_set_style_text_color(labelCancel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCancel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCancel, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *buttonProceed = lv_btn_create(panel);
    lv_obj_set_width(buttonProceed, top);
    lv_obj_set_height(buttonProceed, 60);
    lv_obj_align(buttonProceed, LV_ALIGN_TOP_RIGHT, -28, 220);
    lv_obj_add_flag(buttonProceed, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonProceed, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonProceed, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonProceed, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonProceed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonProceed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonProceed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelProceed = lv_label_create(buttonProceed);
    lv_obj_set_width(labelProceed, LV_SIZE_CONTENT);
    lv_obj_set_height(labelProceed, LV_SIZE_CONTENT);
    lv_obj_set_align(labelProceed, LV_ALIGN_CENTER);
    lv_label_set_text(labelProceed, textProceed[language]);
    lv_obj_set_style_text_color(labelProceed, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProceed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProceed, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonCancel, AskAnswered, LV_EVENT_CLICKED, "1");
    lv_obj_add_event_cb(buttonProceed, AskAnswered, LV_EVENT_CLICKED, "2");
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestPrivacyPolicy.c:559", "Privacy Disagree msgbox create success");
    BlockSideBarByDialog(1);
    HideSideBar();
}
