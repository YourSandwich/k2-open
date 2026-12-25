/* k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c of display-server 1.1.8.0 (0x8e394-0x8fd8c). GPLv3. */
#include "ui_Screen_MachineBeltAutoTension.h"

#include <unistd.h>
#include <json-c/json.h>

#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_MachineTest.h"

static lv_obj_t *panelPage;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *labelLast;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *panelContent;
static lv_obj_t *panelTest;
static lv_obj_t *labelState;
static lv_obj_t *buttonStart;
static lv_obj_t *labelStart;
static lv_obj_t *labelResult;
static int lineWidth[2];

static void ForgetPage(void);
static void ReadLastState(void);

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

static lv_obj_t *CreateTab(lv_obj_t *parent, lv_coord_t width, const lv_obj_t *previous)
{
    lv_obj_t *button = lv_btn_create(parent);
    lv_obj_set_size(button, width, 59);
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

static void ui_event_buttonStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    unsigned short which;
    switch (code) {
    case LV_EVENT_CLICKED:
        which = (int)lv_event_get_user_data(e);
        if (which == 48) {
            CmdStartBeltTension();
            break;
        }
        break;
    default:
        break;
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    char text[256] __attribute__((unused)) = {0};
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c:97", "return\n");
        if (panelPage != NULL) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c:99", "camera test close laser\n");
            lv_obj_del(panelPage);
            panelPage = NULL;
            ForgetPage();
        }
    }
}

void ui_machine_belt_auto_tension_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c:109", "ui_camera_flow_test_init\n");
    panelPage = lv_obj_create(lv_scr_act());
    lv_obj_set_size(panelPage, 800, 480);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x1F1F20), LV_PART_MAIN | LV_STATE_DEFAULT);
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
    buttonTab = CreateTab(panelBar, 180, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "皮带自动张紧", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0,
                             0);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c:160", "----------camera detect btn result text %s",
             lv_label_get_text(labelTab));
    lineWidth[0] = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
    lineWidth[1] = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, lineWidth[0], 2);
    lv_obj_set_pos(panelLine, 796 - lineWidth[0] + 2, 57);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_RIGHT_MID);
    lv_obj_set_x(labelLast, -23);
    panelContent = lv_obj_create(panelPage);
    lv_obj_set_width(panelContent, 800);
    lv_obj_set_height(panelContent, 410);
    lv_obj_set_align(panelContent, LV_ALIGN_BOTTOM_MID);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTest = lv_obj_create(panelContent);
    lv_obj_set_width(panelTest, 800);
    lv_obj_set_height(panelTest, 400);
    lv_obj_set_align(panelTest, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(panelTest, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(panelTest, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelTest, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTest, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTest, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTest, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTest, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelState = CreateLabelAt(panelTest, "请开始进行自动张紧测试", lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID,
                               panelTest, 0, 122);
    lv_obj_set_x(labelState, 0);
    lv_obj_set_y(labelState, 122);
    lv_obj_set_align(labelState, LV_ALIGN_TOP_MID);
    lv_obj_set_style_text_align(labelState, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonStart = lv_btn_create(panelTest);
    lv_obj_set_size(buttonStart, 150, 50);
    lv_obj_align_to(buttonStart, panelTest, LV_ALIGN_BOTTOM_MID, 0, -22);
    lv_obj_add_flag(buttonStart, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(buttonStart, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonStart, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonStart, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(buttonStart, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonStart, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonStart, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    labelStart = CreateLabelAt(buttonStart, "开始测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonStart,
                               0, 0);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c:241",
             "----------camera test start btn real text %s", lv_label_get_text(labelStart));
    labelResult = CreateLabelAt(panelTest, "结果:", lv_font25.font, lv_color_white(), LV_ALIGN_TOP_MID, panelTest, -20,
                                206);
    lv_obj_set_size(labelResult, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_align(labelResult, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelResult, 1);
    lv_obj_set_x(labelResult, 0);
    lv_obj_set_y(labelResult, 206);
    lv_obj_set_align(labelResult, LV_ALIGN_TOP_MID);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineBeltAutoTension.c:252",
             "----------camera test result label real text %s", lv_label_get_text(labelResult));
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonStart, ui_event_buttonStart, LV_EVENT_CLICKED, (void *)48);
    ReadLastState();
}

static void ForgetPage(void)
{
    panelPage = NULL;
    panelBar = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    buttonBack = NULL;
    labelLast = NULL;
    panelLine = NULL;
    panelContent = NULL;
    panelTest = NULL;
    labelState = NULL;
    buttonStart = NULL;
    labelStart = NULL;
    labelResult = NULL;
}

static void ShowLastState(TestResult state)
{
    if (panelPage == NULL || labelLast == NULL) {
        return;
    }
    if (state == TEST_PASSED) {
        lv_label_set_text_fmt(labelLast, "上一次厂测状态：#17CC5F %s#", "通过");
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
        struct json_object *beltAutoTension = json_object_object_get(root, "BeltAutoTension");
        if (beltAutoTension != NULL && json_object_is_type(beltAutoTension, json_type_int)) {
            int state = json_object_get_int(beltAutoTension);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}

void MachineBeltAutoTensionShowResult(unsigned char result)
{
    if (panelPage == NULL) {
        return;
    }
    if (result != 0) {
        ShowTestResult(TEST_BELT_TENSION, TEST_PASSED);
        SaveTestResult(TEST_BELT_TENSION, TEST_PASSED);
        if (labelResult != NULL) {
            lv_label_set_text_fmt(labelResult, "结果: #17CC5F %s#", "成功");
        }
    } else {
        ShowTestResult(TEST_BELT_TENSION, TEST_FAILED);
        SaveTestResult(TEST_BELT_TENSION, TEST_FAILED);
        if (labelResult != NULL) {
            lv_label_set_text_fmt(labelResult, "结果: #FF1030 %s#", "失败");
        }
    }
    if (buttonStart != NULL) {
        lv_obj_clear_state(buttonStart, LV_STATE_DISABLED);
    }
    if (labelState != NULL) {
        lv_label_set_text(labelState, "皮带自动张紧结束");
    }
    if (buttonBack != NULL) {
        lv_obj_clear_state(buttonBack, LV_STATE_DISABLED);
        lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
    }
}

void MachineBeltAutoTensionShowRunning(void)
{
    if (panelPage == NULL) {
        return;
    }
    if (labelState != NULL) {
        lv_label_set_text(labelState, "皮带自动张紧中...");
    }
    if (buttonBack != NULL) {
        lv_obj_add_state(buttonBack, LV_STATE_DISABLED);
    }
    if (buttonStart != NULL) {
        lv_obj_add_state(buttonStart, LV_STATE_DISABLED);
    }
    if (labelResult != NULL) {
        lv_label_set_text(labelResult, "结果: --");
    }
}
