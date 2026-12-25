/* The warning before root access: 30 seconds to read, a tick, then the SSH server starts again and the account is shown.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_RootPolicy.c (0xd3744-0xd53c4), 1:1 reference. GPLv3. */
#include "ui_Screen_RootPolicy.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_RootAccountInfo.h"
#include "ui_Screen_Widgets.h"

lv_timer_t *countdown = NULL;
lv_obj_t *ui_Screen_RootPolicy = NULL;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *buttonOK;
static lv_obj_t *labelOK;
static lv_obj_t *panelText;
static lv_obj_t *labelText;
static lv_obj_t *imageFade;
static lv_obj_t *checkboxRead;
static int waited;

static void RootPolicyAccountOkEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        lv_obj_t *parent = lv_obj_get_parent(target);
        ChangePage(PAGE_ROOT_ACCOUNT_INFO);
        lv_obj_del(lv_obj_get_parent(parent));
        logcImpl(1, "k1_horizontal_ui/ui_Screen_RootPolicy.c:48", "delete the rootinfo msgbox success");
    }
}

static void RootPolicyShowAccount(const char *account, const char *password, const char *seconds)
{
    (void)seconds;
    unsigned char language = GetLanguage();
    lv_obj_t *cover = lv_obj_create(lv_scr_act());
    lv_obj_set_width(cover, 800);
    lv_obj_set_height(cover, 480);
    lv_obj_clear_flag(cover, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(cover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(cover, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(cover, 180, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(cover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(cover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *box = lv_obj_create(cover);
    lv_obj_set_width(box, 418);
    lv_obj_set_height(box, 300);
    lv_obj_set_x(box, 191);
    lv_obj_set_y(box, 79);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(box, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(box, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(box, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(box, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelAccount = lv_label_create(box);
    lv_obj_set_width(labelAccount, 349);
    lv_obj_set_height(labelAccount, 38);
    lv_obj_set_x(labelAccount, 0);
    lv_obj_set_y(labelAccount, 66);
    lv_obj_set_align(labelAccount, LV_ALIGN_TOP_MID);
    lv_label_set_long_mode(labelAccount, LV_LABEL_LONG_SCROLL);
    char text[256] = {0};
    snprintf(text, sizeof(text), "%s:%s", textAccount_1[language], account);
    lv_label_set_text(labelAccount, text);
    lv_obj_set_style_text_color(labelAccount, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelAccount, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelAccount, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAccount, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelPassword = lv_label_create(box);
    lv_obj_set_width(labelPassword, 349);
    lv_obj_set_height(labelPassword, 38);
    lv_obj_align(labelPassword, LV_ALIGN_TOP_MID, 0, 113);
    snprintf(text, sizeof(text), "%s:%s", textPassword[language], password);
    lv_label_set_text(labelPassword, text);
    lv_obj_set_style_text_color(labelPassword, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPassword, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPassword, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPassword, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *button = lv_btn_create(box);
    lv_obj_set_width(button, 146);
    lv_obj_set_height(button, 60);
    lv_obj_align(button, LV_ALIGN_TOP_MID, 0, 220);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *labelButton = lv_label_create(button);
    lv_obj_set_width(labelButton, LV_SIZE_CONTENT);
    lv_obj_set_height(labelButton, LV_SIZE_CONTENT);
    lv_obj_set_align(labelButton, LV_ALIGN_CENTER);
    lv_label_set_text(labelButton, textOK_2[language]);
    lv_obj_set_style_text_color(labelButton, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelButton, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(button, RootPolicyAccountOkEvent, LV_EVENT_ALL, NULL);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_RootPolicy.c:128", "create rootinfo msgbox success");
    HideSideBar();
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (strcmp(userData, "2") == 0) {
            if (checkboxRead == NULL)
                return;
            if (lv_obj_has_state(checkboxRead, LV_STATE_CHECKED)) {
                char text[256] = {0};
                snprintf(text, sizeof(text), "touch %s", FileManagerGetUserAgreeRootPath());
                system(text);
                system("/etc/init.d/dropbear restart");
                RootPolicyShowAccount("root", ROOT_PASSWORD, "30");
                RootAccountInfoShowAccess(1);
            } else {
                char text[256] = {0};
                snprintf(text, sizeof(text), "rm %s", FileManagerGetUserAgreeRootPath());
                system(text);
                system("/etc/init.d/dropbear restart");
                RootAccountInfoShowAccess(0);
                ChangePage(PAGE_ROOT_ACCOUNT_INFO);
            }
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_RootPolicy.c:172", "----- root_policy_event_handle");
            ShowSideBar();
            if (countdown != NULL) {
                lv_timer_del(countdown);
                countdown = NULL;
            }
            ChangePage(PAGE_ROOT_ACCOUNT_INFO);
        }
    }
}

static void RootPolicyCountdown(lv_timer_t *timer)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_RootPolicy.c:187", "timer count");
    void *label = timer->user_data;
    if (waited > 29) {
        if (countdown != NULL)
            lv_timer_del(countdown);
        countdown = NULL;
        lv_obj_clear_state(lv_obj_get_parent(label), LV_STATE_DISABLED);
        lv_obj_set_style_bg_opa(lv_obj_get_parent(label), 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(label, textOK_2[GetLanguage()]);
    } else {
        waited++;
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s(%ds)", textOK_2[GetLanguage()], 30 - waited);
        lv_label_set_text(label, text);
    }
}

static void RootPolicyClear(lv_timer_t *timer)
{
    (void)timer;
    lv_obj_clear_state(buttonOK, LV_STATE_CHECKED);
    lv_obj_add_state(buttonOK, LV_STATE_DISABLED);
    lv_obj_scroll_to(panelText, 0, 0, LV_ANIM_OFF);
    if (labelText != NULL)
        lv_label_set_text(labelText, "");
    lv_obj_clear_state(checkboxRead, LV_STATE_CHECKED);
}

static void RootPolicyShowText(lv_timer_t *timer)
{
    (void)timer;
    if (labelText != NULL)
        lv_label_set_text(labelText, textRootDisclaimerAndRiskWarningBefore[GetLanguage()]);
}

static void ui_event_Screen_RootPolicy(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        waited = 0;
        char text[40] = {0};
        snprintf(text, sizeof(text), "%s(%ds)", textOK_2[GetLanguage()], 30);
        lv_label_set_text(labelOK, text);
        countdown = lv_timer_create(RootPolicyCountdown, 1000, labelOK);
        char text2[512] = {0};
        strncpy(text2, textRootDisclaimerAndRiskWarningBefore[GetLanguage()], 511);
        if (labelText != NULL)
            lv_label_set_text(labelText, text2);
        lv_timer_t *timer = lv_timer_create(RootPolicyShowText, 60, NULL);
        lv_timer_set_repeat_count(timer, 1);
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        if (countdown != NULL) {
            lv_timer_del(countdown);
            countdown = NULL;
        }
        lv_timer_t *timer = lv_timer_create(RootPolicyClear, 400, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

static void ui_event_checkboxRead(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (userData == NULL)
            return;
        if (lv_obj_has_state(target, LV_STATE_CHECKED)) {
            lv_obj_add_state(userData, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(userData, LV_STATE_CHECKED);
        }
    }
}

void ui_Screen_RootPolicy_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_RootPolicy = lv_obj_create(NULL);
    lv_obj_set_width(ui_Screen_RootPolicy, 800);
    lv_obj_set_height(ui_Screen_RootPolicy, 480);
    lv_obj_clear_flag(ui_Screen_RootPolicy, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(ui_Screen_RootPolicy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(ui_Screen_RootPolicy, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_RootPolicy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_RootPolicy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_Screen_RootPolicy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(ui_Screen_RootPolicy);
    lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTitle, 34);
    lv_obj_set_x(labelTitle, 10);
    lv_obj_set_y(labelTitle, 20);
    lv_obj_set_align(labelTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelTitle, textRootDisclaimer[language]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(ui_Screen_RootPolicy);
    lv_obj_set_width(buttonBack, 146);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_set_x(buttonBack, 196);
    lv_obj_set_y(buttonBack, 400);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBack = lv_label_create(buttonBack);
    lv_obj_set_width(labelBack, lv_pct(100));
    lv_obj_set_height(labelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBack, LV_ALIGN_CENTER);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_style_text_color(labelBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonOK = lv_btn_create(ui_Screen_RootPolicy);
    lv_obj_set_width(buttonOK, 146);
    lv_obj_set_height(buttonOK, 60);
    lv_obj_set_x(buttonOK, 459);
    lv_obj_set_y(buttonOK, 400);
    lv_obj_add_flag(buttonOK, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonOK, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonOK, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonOK, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonOK, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonOK, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(buttonOK, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_shadow_width(buttonOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonOK, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonOK, LV_OBJ_FLAG_CLICKABLE);
    labelOK = lv_label_create(buttonOK);
    lv_obj_set_width(labelOK, LV_SIZE_CONTENT);
    lv_obj_set_height(labelOK, LV_SIZE_CONTENT);
    lv_obj_set_align(labelOK, LV_ALIGN_CENTER);
    lv_label_set_text(labelOK, textOK_2[language]);
    lv_obj_set_style_text_color(labelOK, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOK, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOK, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelText = lv_obj_create(ui_Screen_RootPolicy);
    lv_obj_set_width(panelText, 687);
    lv_obj_set_height(panelText, 289);
    lv_obj_set_x(panelText, 0);
    lv_obj_set_y(panelText, 96);
    lv_obj_set_align(panelText, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(panelText, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(panelText, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelText, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelText, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelText, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelText, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelText = lv_label_create(panelText);
    lv_obj_add_flag(labelText, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_width(labelText, 687);
    lv_obj_set_height(labelText, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelText, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelText, "");
    lv_obj_set_style_text_color(labelText, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelText, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelText, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelText, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageFade = lv_img_create(ui_Screen_RootPolicy);
    lv_img_set_src(imageFade, &ui_img_shared_800x126);
    lv_obj_set_width(imageFade, LV_SIZE_CONTENT);
    lv_obj_set_height(imageFade, LV_SIZE_CONTENT);
    lv_obj_set_x(imageFade, 0);
    lv_obj_set_y(imageFade, 270);
    lv_obj_set_align(imageFade, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(imageFade, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFade, LV_OBJ_FLAG_SCROLLABLE);
    checkboxRead = lv_checkbox_create(ui_Screen_RootPolicy);
    lv_obj_set_width(checkboxRead, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxRead, LV_SIZE_CONTENT);
    lv_checkbox_set_text(checkboxRead, textIHaveReadAndUnderstoodThe[language]);
    lv_obj_align(checkboxRead, LV_ALIGN_TOP_MID, 0, 343);
    lv_obj_add_flag(checkboxRead, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxRead, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxRead, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxRead, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxRead, 6, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxRead, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxRead, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxRead, 6, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxRead, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxRead, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxRead, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(checkboxRead, ui_event_checkboxRead, LV_EVENT_ALL, buttonOK);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(buttonOK, ui_event_buttonBack, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(ui_Screen_RootPolicy, ui_event_Screen_RootPolicy, LV_EVENT_ALL, NULL);
    lv_obj_clear_state(buttonOK, LV_STATE_CHECKED);
    lv_obj_add_state(buttonOK, LV_STATE_DISABLED);
}

void RootPolicyLoad(void)
{
    lv_disp_load_scr(ui_Screen_RootPolicy);
}

void RootPolicyShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (checkboxRead != NULL)
        lv_checkbox_set_text(checkboxRead, textIHaveReadAndUnderstoodThe[language]);
    if (labelOK != NULL)
        lv_label_set_text(labelOK, textOK_2[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textRootDisclaimer[language]);
}
