/* k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c of display-server 1.1.8.0 (0x8bea4-0x8e394). GPLv3. Heats the nozzle. */
#include "ui_Screen_MachineAxisTwistPres.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_Screen_MachineTest.h"

static bool isFirst = 1;
static lv_obj_t *panelPage;
static int barWidth;
static int lineWidth;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonPass;
static lv_obj_t *labelPass;
static lv_obj_t *buttonFail;
static lv_obj_t *labelFail;
static lv_obj_t *buttonTest;
static lv_obj_t *labelTest;
static lv_obj_t *panelLine;
static lv_obj_t *labelLast;
static lv_obj_t *panelContent;
static lv_obj_t *panelValues;
static lv_obj_t *labelResult;
static lv_obj_t *labelState;
static lv_obj_t *labelValues;
static lv_obj_t *valueLabels[20];
static bool isRunning;
static int values[20];

static void StyleButton(lv_obj_t *button);
static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y);
static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous);
static void ui_event_button(lv_event_t *e);
static void ui_event_buttonPass(lv_event_t *e);
static void ui_event_buttonFail(lv_event_t *e);
static void ForgetPage(void);
static void ReadLastState(void);

void ui_machine_axiswist_pres_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:90", "ui_machine_axiswist_pres_init\n");
    isFirst = 1;
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBar = lv_obj_create(panelPage);
    lv_obj_set_size(panelBar, 800, 59);
    lv_obj_set_pos(panelBar, 0, 11);
    lv_obj_add_flag(panelBar, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelBar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBar, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBar, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelBar);
    lv_obj_set_size(buttonBack, 80, 59);
    lv_obj_align(buttonBack, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonBack, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_src(buttonBack, &ui_img_shared_13x26, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(buttonBack, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPass = lv_btn_create(panelBar);
    lv_obj_set_size(buttonPass, 130, 50);
    lv_obj_align_to(buttonPass, panelBar, LV_ALIGN_TOP_RIGHT, -20, 4);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonPass, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPass, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPass, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPass, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPass, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonPass, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonPass, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonPass, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonPass, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:162", "axiswist_press pass btn text %s",
             textTestPassed);
    labelPass = CreateTestLabel(buttonPass, textTestPassed, lv_font25.font, lv_color_white(), 9, buttonPass, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:165", "axiswist_press pass btn real text %s",
             lv_label_get_text(labelPass));
    buttonFail = lv_btn_create(panelBar);
    lv_obj_set_size(buttonFail, 130, 50);
    lv_obj_align_to(buttonFail, buttonPass, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonFail, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonFail, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonFail, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonFail, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonFail, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonFail, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonFail, lv_color_hex(0xFF1030), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonFail, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonFail, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:180", "axiswist_press fail btn text %s",
             textTestFailed);
    labelFail = CreateTestLabel(buttonFail, textTestFailed, lv_font25.font, lv_color_white(), 9, buttonFail, 0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:183", "axiswist_press fail btn real text %s",
             lv_label_get_text(labelFail));
    lv_obj_add_state(buttonFail, LV_STATE_DISABLED);
    lv_obj_add_state(buttonPass, LV_STATE_DISABLED);
    lv_obj_add_flag(buttonFail, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(buttonPass, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(buttonPass, ui_event_buttonPass, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFail, ui_event_buttonFail, LV_EVENT_ALL, NULL);
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, -23);
    buttonTest = CreateTab(panelBar, buttonBack);
    labelTest = CreateLabelAt(buttonTest, "喷头应变片波动测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER,
                              buttonTest, 0, 0);
    lv_obj_add_state(buttonTest, LV_STATE_USER_1);
    lv_obj_set_style_text_color(labelTest, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:209", "axiswist_press setting btn real text %s",
             lv_label_get_text(labelTest));
    int freeWidth = 800 - lv_obj_get_width(buttonTest) - lv_obj_get_width(buttonBack);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, freeWidth, 2);
    lv_obj_set_pos(panelLine, 796 - freeWidth + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelPage);
    lv_obj_set_width(panelContent, 798);
    lv_obj_set_height(panelContent, 410);
    lv_obj_set_align(panelContent, LV_ALIGN_BOTTOM_MID);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelValues = lv_obj_create(panelContent);
    lv_obj_set_size(panelValues, 740, 249);
    lv_obj_align_to(panelValues, panelContent, LV_ALIGN_TOP_MID, 0, 22);
    lv_obj_clear_flag(panelValues, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelValues, lv_color_hex(0x333538), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelValues, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelValues, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelValues, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelValues, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelValues, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelValues, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelValues, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    labelValues = CreateTestLabel(panelValues, "应变片波动值:", lv_font25.font, lv_color_hex(0x1BBACB), 1, panelValues,
                                  27, 20);
    lv_obj_set_size(labelValues, 160, 50);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:253", "axiswist_press value title real text %s",
             lv_label_get_text(labelValues));
    for (int i = 0; (unsigned int)i <= 19; i++) {
        valueLabels[i] = CreateTestLabel(panelValues, " ", lv_font25.font, lv_color_white(), 9, panelValues, 0, 0);
        lv_obj_set_size(valueLabels[i], 90, 50);
        lv_obj_set_style_text_align(valueLabels[i], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_align_to(valueLabels[i], labelValues, LV_ALIGN_OUT_RIGHT_BOTTOM, i % 5 * 100 + 5, i / 5 * 58);
    }
    buttonTest = lv_btn_create(panelContent);
    lv_obj_set_size(buttonTest, 140, 50);
    lv_obj_align_to(buttonTest, panelContent, LV_ALIGN_BOTTOM_MID, 0, -21);
    StyleButton(buttonTest);
    labelTest = CreateLabelAt(buttonTest, "应变片测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTest,
                              0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:270", "axiswist_press test btn real text %s",
             lv_label_get_text(labelTest));
    labelResult = CreateLabelAt(panelContent, "结果:", lv_font25.font, lv_color_white(), LV_ALIGN_OUT_BOTTOM_MID,
                                panelValues, -20, 16);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:273", "axiswist_press result label real text %s",
             lv_label_get_text(labelResult));
    labelState = CreateLabelAt(panelContent, " ", lv_font25.font, lv_color_white(), LV_ALIGN_OUT_RIGHT_MID, labelResult,
                               10, 0);
    lv_label_set_recolor(labelState, 1);
    lv_obj_add_event_cb(buttonBack, ui_event_button, LV_EVENT_ALL, (void *)1);
    lv_obj_add_event_cb(buttonTest, ui_event_button, LV_EVENT_ALL, NULL);
    ReadLastState();
}

static void StyleButton(lv_obj_t *button)
{
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_PRESSED);
}

static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(label, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(label, base, align, x, y);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    return label;
}

static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, 250, 59);
    lv_obj_align(button, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(button, previous, LV_ALIGN_OUT_RIGHT_MID, -1, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(button, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_bg_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_side(button, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT,
                                 LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_opa(button, 255, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_border_width(button, 2, LV_PART_MAIN | LV_STATE_USER_1);
    lv_obj_set_style_radius(button, 5, LV_PART_MAIN | LV_STATE_USER_1);
    return button;
}

static void ui_event_button(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    char which;
    int count;
    if (code == LV_EVENT_CLICKED) {
        which = (int)lv_event_get_user_data(e);
        switch (which) {
        case 0:
            SendGcode("TEST_PRES_AMPLITUDE\nM400");
            lv_label_set_text(labelState, " ");
            isRunning = 1;
            count = 20;
            for (int i = 0; i < count; i++) {
                if (valueLabels[i] != NULL) {
                    lv_label_set_text(valueLabels[i], " ");
                }
            }
            if (buttonTest != NULL) {
                lv_obj_add_state(buttonTest, LV_STATE_DISABLED);
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:362",
                     "----------------ui_TwistPres_btn_event_handler twistPresFlag %d", isRunning);
            if (isFirst) {
                isFirst = 0;
            } else {
                ReadLastState();
            }
            break;
        case 1:
            if (panelPage != NULL) {
                lv_obj_del(panelPage);
                panelPage = NULL;
                isFirst = 1;
                ForgetPage();
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:375",
                         "ui_machine_axiswist_pres finished\n");
            }
            break;
        default:
            break;
        }
    }
}

void MachineAxisTwistPresShowState(char state)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:387",
             "---axis twist pres state %d, state label %p, twist pres flag %d\n", state, labelState, isRunning);
    if (panelPage != NULL && labelState != NULL && isRunning) {
        if (state != 0) {
            signed char empty = 0;
            char number = 20;
            for (int i = 0; i < number; i++) {
                if (values[i] <= 0) {
                    empty++;
                }
            }
            if (empty >= number * 3 / 4) {
                return;
            }
            char text[8] = {0};
            int most = 20;
            if (most < number) {
                number = most;
            }
            for (int i = 0; i < number; i++) {
                snprintf(text, sizeof(text), "%d", values[i]);
                if (valueLabels[i] != NULL) {
                    lv_label_set_text(valueLabels[i], text);
                }
            }
            if (labelState != NULL) {
                lv_label_set_text_fmt(labelState, "#17cc5f %s #", "通过");
            }
            ShowTestResult(TEST_STRAIN_GAUGES, TEST_PASSED);
            SaveTestResult(TEST_STRAIN_GAUGES, TEST_PASSED);
        } else {
            char count = 20;
            int limit = 20;
            if (limit < count) {
                count = limit;
            }
            char text[8] = {0};
            for (int i = 0; i < count; i++) {
                snprintf(text, sizeof(text), "%d", values[i]);
                if (valueLabels[i] != NULL) {
                    lv_label_set_text(valueLabels[i], text);
                }
            }
            ShowTestResult(TEST_STRAIN_GAUGES, TEST_FAILED);
            SaveTestResult(TEST_STRAIN_GAUGES, TEST_FAILED);
            if (labelState != NULL) {
                lv_label_set_text_fmt(labelState, "#BD1F30 %s #", "未通过");
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:436",
                         "axiswist_press state label real text %s", lv_label_get_text(labelState));
            }
        }
        isRunning = 0;
        if (buttonPass != NULL) {
            lv_obj_clear_state(buttonPass, LV_STATE_DISABLED);
        }
        if (buttonFail != NULL) {
            lv_obj_clear_state(buttonFail, LV_STATE_DISABLED);
        }
        if (buttonTest != NULL) {
            lv_obj_clear_state(buttonTest, LV_STATE_DISABLED);
        }
        if (buttonBack != NULL) {
            lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
        }
    }
}

void MachineAxisTwistPresShowPressure(const char *json)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:458", "press_date : %s\n", json);
    if (json != NULL) {
        struct json_object *root = json_tokener_parse(json);
        signed char count = 0;
        memset(values, 0, 80);
        if (root != NULL && json_object_is_type(root, json_type_array)) {
            count = json_object_array_length(root);
            int most = 20;
            if (most < count) {
                count = most;
            }
            for (int i = 0; i < count; i++) {
                struct json_object *item = json_object_array_get_idx(root, i);
                values[i] = json_object_get_int(item);
            }
            json_object_put(root);
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineAxisTwistPres.c:476",
                 "----------------AxisTwistPresData twistPresFlag %d", isRunning);
        GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 1, "l");
    }
}

static void ui_event_buttonPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_STRAIN_GAUGES, TEST_PASSED);
        SaveTestResult(TEST_STRAIN_GAUGES, TEST_PASSED);
    }
}

static void ui_event_buttonFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_STRAIN_GAUGES, TEST_FAILED);
        SaveTestResult(TEST_STRAIN_GAUGES, TEST_FAILED);
    }
}

static void ForgetPage(void)
{
    panelPage = NULL;
    barWidth = 0;
    lineWidth = 0;
    panelBar = NULL;
    buttonBack = NULL;
    buttonPass = NULL;
    labelPass = NULL;
    buttonFail = NULL;
    labelFail = NULL;
    buttonTest = NULL;
    labelTest = NULL;
    panelLine = NULL;
    panelContent = NULL;
    panelValues = NULL;
    labelResult = NULL;
    labelState = NULL;
    labelValues = NULL;
    int count = 20;
    for (signed char i = 0; count > i; i++) {
        valueLabels[i] = NULL;
    }
}

static void ShowLastState(TestResult state)
{
    if (panelPage == NULL || labelLast == NULL) {
        return;
    }
    if (state == TEST_PASSED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#108020 %s#", "通过");
    } else if (state == TEST_FAILED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#FF1030 %s#", "不通过");
    } else {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#FFD15B %s#", "待测试");
    }
    if (labelLast != NULL) {
        lv_obj_clear_flag(labelLast, LV_OBJ_FLAG_HIDDEN);
    }
    return;
}

static void ReadLastState(void)
{
    if (access(FileManagerGetMachineTestInfoPath(), F_OK) != 0) {
        ShowLastState(TEST_OPEN);
        return;
    }
    struct json_object *root = json_object_from_file(FileManagerGetMachineTestInfoPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        struct json_object *strainGauge = json_object_object_get(root, "StrainGauge");
        if (strainGauge != NULL && json_object_is_type(strainGauge, json_type_int)) {
            int state = json_object_get_int(strainGauge);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}
