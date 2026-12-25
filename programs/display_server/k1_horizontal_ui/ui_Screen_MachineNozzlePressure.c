/* k1_horizontal_ui/ui_Screen_MachineNozzlePressure.c of display-server 1.1.8.0 (0xa8678-0xaa328). GPLv3. Moves the axes. */
#include "ui_Screen_MachineNozzlePressure.h"

#include <unistd.h>
#include <json-c/json.h>

#include "FileManager.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_Screen_MachineTest.h"

static lv_obj_t *panelPage;
static int lineWidth;
static int barWidth;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *buttonPass;
static lv_obj_t *labelPass;
static lv_obj_t *buttonFail;
static lv_obj_t *labelFail;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelLast;
static lv_obj_t *panelContent;
static lv_obj_t *labelSteps;
static lv_obj_t *buttonHome;
static lv_obj_t *labelHome;
static lv_obj_t *buttonPress;
static lv_obj_t *labelPress;
static lv_obj_t *panelSteps;
static unsigned char stepsDone;

static void StyleButton(lv_obj_t *button);
static lv_obj_t *CreateLabelAt(lv_obj_t *parent, const char *text, lv_font_t *font, lv_color_t color, lv_align_t align,
                               const lv_obj_t *base, lv_coord_t x, lv_coord_t y);
static lv_obj_t *CreateTab(lv_obj_t *parent, const lv_obj_t *previous);
static void ui_event_button(lv_event_t *e);
static void ui_event_buttonPass(lv_event_t *e);
static void ui_event_buttonFail(lv_event_t *e);
static void ForgetPage(void);
static void ReadLastState(void);

void ui_machine_nozzle_pressure_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineNozzlePressure.c:82", "ui_machine_nozzle_pressure_init\n");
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
    lv_obj_set_size(buttonPass, 122, 50);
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
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineNozzlePressure.c:154", "---------Pressure pass Nozzle_Pres: %s",
             textTestPassed);
    labelPass = CreateTestLabel(buttonPass, textTestPassed, lv_font25.font, lv_color_white(), 9, buttonPass, 0, 0);
    buttonFail = lv_btn_create(panelBar);
    lv_obj_set_size(buttonFail, 122, 50);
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
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineNozzlePressure.c:172", "---------Pressure fail Nozzle_Pres: %s",
             textTestFailed);
    labelFail = CreateTestLabel(buttonFail, textTestFailed, lv_font25.font, lv_color_white(), 9, buttonFail, 0, 0);
    lv_obj_add_state(buttonFail, LV_STATE_DISABLED);
    lv_obj_add_state(buttonPass, LV_STATE_DISABLED);
    lv_obj_add_event_cb(buttonPass, ui_event_buttonPass, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonFail, ui_event_buttonFail, LV_EVENT_ALL, NULL);
    buttonTab = CreateTab(panelBar, buttonBack);
    labelTab = CreateLabelAt(buttonTab, "喷嘴压力测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0,
                             0);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    int freeWidth = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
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
    labelLast = lv_label_create(panelBar);
    lv_label_set_text(labelLast, "上一次厂测状态：");
    lv_obj_set_size(labelLast, 250, 32);
    lv_obj_set_style_text_font(labelLast, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelLast, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLast, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_recolor(labelLast, 1);
    lv_obj_set_align(labelLast, LV_ALIGN_LEFT_MID);
    lv_obj_set_x(labelLast, 253);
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
    panelSteps = lv_obj_create(panelContent);
    lv_obj_set_size(panelSteps, 784, 293);
    lv_obj_align_to(panelSteps, panelContent, LV_ALIGN_TOP_MID, 0, 19);
    lv_obj_clear_flag(panelSteps, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelSteps, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSteps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSteps, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelSteps, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelSteps, 22, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSteps, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelSteps, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSteps = lv_label_create(panelSteps);
    lv_label_set_recolor(labelSteps, 1);
    lv_obj_set_style_align(labelSteps, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelSteps, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSteps, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSteps, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSteps, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelSteps, panelSteps, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_label_set_text(labelSteps,
                      "#42BDD8 步骤: # 1.先点击“归零”按钮进行归零;\n"
                      "            2.归零后，将压力计探头中心与喷嘴中心对齐，放置在喷嘴正下方;\n"
                      "            3.压力设置为“PEAK模式”并点击仪器上的“ZERO按键”清零;\n"
                      "            4.点击打印机屏幕“压力测试”按键，开始压力测试; \n"
                      "            5.记录压力计显示的最大压力值; \n"
                      "            6.重复步骤3、4连续测三轮最大压力值。\n"
                      "#42BDD8 标准: # 最大触发压力#17CC5F 150-180g #可以通过。");
    buttonHome = lv_btn_create(panelContent);
    lv_obj_set_size(buttonHome, 120, 50);
    lv_obj_align_to(buttonHome, panelContent, LV_ALIGN_BOTTOM_MID, -100, -21);
    StyleButton(buttonHome);
    labelHome = CreateLabelAt(buttonHome, "归零", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonHome, 0, 0);
    buttonPress = lv_btn_create(panelContent);
    lv_obj_set_size(buttonPress, 120, 50);
    lv_obj_align_to(buttonPress, panelContent, LV_ALIGN_BOTTOM_MID, 100, -21);
    StyleButton(buttonPress);
    labelPress = CreateLabelAt(buttonPress, "压力测试", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonPress,
                               0, 0);
    lv_obj_add_event_cb(buttonBack, ui_event_button, LV_EVENT_ALL, (void *)2);
    lv_obj_add_event_cb(buttonHome, ui_event_button, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonPress, ui_event_button, LV_EVENT_ALL, (void *)1);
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
    lv_obj_set_size(button, 160, 59);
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
    if (code == LV_EVENT_CLICKED) {
        char which = (int)lv_event_get_user_data(e);
        switch (which) {
        case 0:
            SendGcode("A_TriPress_STEP1\n M400");
            stepsDone |= 1;
            break;
        case 1:
            SendGcode("A_TriPress_STEP2\n M400");
            stepsDone |= 2;
            break;
        case 2:
            if (panelPage != NULL) {
                lv_obj_del(panelPage);
                panelPage = NULL;
                ForgetPage();
                stepsDone = 0;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineNozzlePressure.c:358",
                         "ui_machine_nozzle_pressure finished\n");
            }
            break;
        default:
            break;
        }
        if ((stepsDone & 3) == 3) {
            lv_obj_clear_state(buttonFail, LV_STATE_DISABLED);
            lv_obj_clear_state(buttonPass, LV_STATE_DISABLED);
        }
    }
}

static void ui_event_buttonPass(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_NOZZLE_PRESSURE, TEST_PASSED);
        SaveTestResult(TEST_NOZZLE_PRESSURE, TEST_PASSED);
    }
}

static void ui_event_buttonFail(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ShowTestResult(TEST_NOZZLE_PRESSURE, TEST_FAILED);
        SaveTestResult(TEST_NOZZLE_PRESSURE, TEST_FAILED);
    }
}

static void ForgetPage(void)
{
    panelPage = NULL;
    lineWidth = 0;
    barWidth = 0;
    panelBar = NULL;
    buttonBack = NULL;
    buttonPass = NULL;
    labelPass = NULL;
    buttonFail = NULL;
    labelFail = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    panelLine = NULL;
    labelLast = NULL;
    panelContent = NULL;
    labelSteps = NULL;
    buttonHome = NULL;
    labelHome = NULL;
    buttonPress = NULL;
    labelPress = NULL;
    panelSteps = NULL;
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
        struct json_object *nozzlePressure = json_object_object_get(root, "NozzlePressure");
        if (nozzlePressure != NULL && json_object_is_type(nozzlePressure, json_type_int)) {
            int state = json_object_get_int(nozzlePressure);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}
