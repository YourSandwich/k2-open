/* k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c of display-server 1.1.8.0 (0xaa328-0xad57c). GPLv3. */
#include "ui_Screen_MachinePrintRecordsTest.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <json-c/json.h>

#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "multiColor.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_Widgets.h"

typedef struct RecordRow {
    lv_obj_t *panel;
    lv_obj_t *pictureBox;
    lv_obj_t *picture;
    lv_obj_t *name;
    lv_obj_t *time;
    lv_obj_t *duration;
    lv_obj_t *source;
    lv_obj_t *state;
} RecordRow;
static unsigned short firstShown = 1;
static lv_obj_t *panelPage;
static int pageWidth;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *labelLast;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelName;
static lv_obj_t *labelTime;
static lv_obj_t *labelDuration;
static lv_obj_t *labelSource;
static lv_obj_t *labelState;
static lv_obj_t *panelRule;
static lv_obj_t *labelEmpty;
static lv_obj_t *buttonPrevious;
static lv_obj_t *buttonNext;
static int lineWidth;
static void *unused1 __attribute__((unused));
static unsigned char sourcesGood;
static unsigned short recordCount;
static bool isCountAwaited;
static bool areFilesAwaited;
static RecordRow rows[3];

static void ForgetPage(void);
static void ReadLastState(void);
static void JudgeTest(void);
static void ui_event_buttonPrevious(lv_event_t *e);
static void ui_event_buttonNext(lv_event_t *e);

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

static int CreateRecordRow(RecordRow *row, lv_obj_t *parent, lv_coord_t y)
{
    if (row == NULL || parent == NULL) {
        return -1;
    }
    row->panel = lv_obj_create(parent);
    lv_obj_set_size(row->panel, 760, 82);
    lv_obj_set_pos(row->panel, 0, y);
    lv_obj_set_align(row->panel, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(row->panel, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(row->panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(row->panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->panel, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row->panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(row->panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(row->panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(row->panel, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(row->panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row->panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->pictureBox = lv_obj_create(row->panel);
    lv_obj_set_size(row->pictureBox, 80, 80);
    lv_obj_set_pos(row->pictureBox, 0, 0);
    lv_obj_set_align(row->pictureBox, LV_ALIGN_LEFT_MID);
    lv_obj_add_flag(row->pictureBox, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(row->pictureBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(row->pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(row->pictureBox, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row->pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(row->pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(row->pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(row->pictureBox, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(row->pictureBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(row->pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->pictureBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->picture = lv_img_create(row->pictureBox);
    lv_obj_set_size(row->picture, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_align(row->picture, LV_ALIGN_CENTER);
    lv_obj_set_style_bg_color(row->picture, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->picture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->picture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(row->picture, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row->picture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->name = lv_label_create(row->panel);
    lv_obj_set_size(row->name, 200, 33);
    lv_obj_set_x(row->name, 82);
    lv_obj_set_align(row->name, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->name, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->name, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->name, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->name, "text");
    lv_label_set_long_mode(row->name, LV_LABEL_LONG_DOT);
    row->time = lv_label_create(row->panel);
    lv_obj_set_size(row->time, 178, LV_SIZE_CONTENT);
    lv_obj_set_x(row->time, 290);
    lv_obj_set_align(row->time, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->time, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->time, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->time, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->time, "2024/12/25 14:55");
    row->duration = lv_label_create(row->panel);
    lv_obj_set_size(row->duration, 100, LV_SIZE_CONTENT);
    lv_obj_set_x(row->duration, 486);
    lv_obj_set_align(row->duration, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->duration, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->duration, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->duration, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->duration, "110H56M");
    row->source = lv_label_create(row->panel);
    lv_obj_set_size(row->source, 80, LV_SIZE_CONTENT);
    lv_obj_set_x(row->source, 605);
    lv_obj_set_align(row->source, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->source, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->source, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->source, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->source, "创想云");
    char icon[256] = {0};
    snprintf(icon, sizeof(icon), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
    row->state = lv_img_create(row->panel);
    lv_obj_set_size(row->state, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_x(row->state, -10);
    lv_obj_set_align(row->state, LV_ALIGN_RIGHT_MID);
    lv_obj_set_style_bg_color(row->state, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->state, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->state, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(row->state, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row->state, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_img_set_src(row->state, icon);
    return 0;
}

static void ui_event_buttonBack(lv_event_t *e)
{
    char text[256] __attribute__((unused)) = {0};
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c:211", "return\n");
        if (panelPage != NULL) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c:213", "camera test close laser\n");
            lv_obj_del(panelPage);
            panelPage = NULL;
            ForgetPage();
        }
    }
}

static void TestExpired(lv_timer_t *timer)
{
    (void)timer;
    JudgeTest();
}

void ui_machine_print_records_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c:231", "ui_rfid_test_init\n");
    sourcesGood = 0;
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
    labelTab = CreateLabelAt(buttonTab, "云打印记录", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0,
                             0);
    lv_obj_set_style_text_color(labelTab, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_state(buttonTab, LV_STATE_USER_1);
    lineWidth = 800 - lv_obj_get_width(buttonTab) - lv_obj_get_width(buttonBack);
    panelLine = lv_obj_create(panelBar);
    lv_obj_set_size(panelLine, lineWidth, 2);
    lv_obj_set_pos(panelLine, 796 - lineWidth + 2, 57);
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
    labelName = lv_label_create(panelPage);
    lv_label_set_text(labelName, "文件名称");
    lv_obj_set_size(labelName, 100, 32);
    lv_obj_set_style_text_font(labelName, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelName, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelName, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelName, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelName, 147);
    lv_obj_set_y(labelName, 85);
    labelTime = lv_label_create(panelPage);
    lv_label_set_text(labelTime, "开始时间");
    lv_obj_set_size(labelTime, 100, 32);
    lv_obj_set_style_text_font(labelTime, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTime, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTime, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelTime, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelTime, 357);
    lv_obj_set_y(labelTime, 85);
    labelDuration = lv_label_create(panelPage);
    lv_label_set_text(labelDuration, "总共耗时");
    lv_obj_set_size(labelDuration, 100, 32);
    lv_obj_set_style_text_font(labelDuration, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelDuration, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelDuration, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelDuration, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelDuration, 503);
    lv_obj_set_y(labelDuration, 85);
    labelSource = lv_label_create(panelPage);
    lv_label_set_text(labelSource, "来源");
    lv_obj_set_size(labelSource, 60, 32);
    lv_obj_set_style_text_font(labelSource, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSource, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSource, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelSource, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelSource, 633);
    lv_obj_set_y(labelSource, 85);
    labelState = lv_label_create(panelPage);
    lv_label_set_text(labelState, "状态");
    lv_obj_set_size(labelState, 50, 32);
    lv_obj_set_style_text_font(labelState, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelState, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelState, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelState, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelState, 719);
    lv_obj_set_y(labelState, 85);
    panelRule = lv_obj_create(panelPage);
    lv_obj_set_size(panelRule, 760, 1);
    lv_obj_set_pos(panelRule, 20, 128);
    lv_obj_clear_flag(panelRule, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelRule, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panelRule, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelRule, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelRule, lv_color_hex(0x3A3D42), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelRule, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRule, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    int rowCount = 3;
    for (int i = 0; i < rowCount; i++) {
        CreateRecordRow(&rows[i], panelPage, i * 90 + 151);
    }
    labelEmpty = lv_label_create(panelPage);
    lv_label_set_text(labelEmpty, "空");
    lv_obj_set_size(labelEmpty, 50, 32);
    lv_obj_set_style_text_font(labelEmpty, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelEmpty, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelEmpty, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelEmpty, LV_ALIGN_CENTER);
    lv_obj_add_flag(labelEmpty, LV_OBJ_FLAG_HIDDEN);
    buttonPrevious = lv_obj_create(panelPage);
    lv_obj_set_width(buttonPrevious, 70);
    lv_obj_set_height(buttonPrevious, 70);
    lv_obj_set_x(buttonPrevious, 715);
    lv_obj_set_y(buttonPrevious, 252);
    lv_obj_clear_flag(buttonPrevious, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPrevious, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPrevious, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPrevious, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonPrevious, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonPrevious, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonPrevious, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonPrevious, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonPrevious, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(buttonPrevious, &ui_img_shared_68x68_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(buttonPrevious, 190, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonNext = lv_obj_create(panelPage);
    lv_obj_set_width(buttonNext, 70);
    lv_obj_set_height(buttonNext, 70);
    lv_obj_set_x(buttonNext, 715);
    lv_obj_set_y(buttonNext, 334);
    lv_obj_clear_flag(buttonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonNext, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNext, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNext, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonNext, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonNext, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonNext, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonNext, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(buttonNext, &ui_img_shared_68x68_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_img_opa(buttonNext, 190, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonPrevious, ui_event_buttonPrevious, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonNext, ui_event_buttonNext, LV_EVENT_ALL, NULL);
    ReadLastState();
    recordCount = 0;
    firstShown = 1;
    isCountAwaited = 1;
    CmdListPrintedFiles();
}

static void ForgetPage(void)
{
    panelPage = NULL;
    pageWidth = 0;
    panelBar = NULL;
    buttonBack = NULL;
    panelLine = NULL;
    labelLast = NULL;
    buttonTab = NULL;
    labelTab = NULL;
    labelName = NULL;
    labelTime = NULL;
    labelDuration = NULL;
    labelSource = NULL;
    labelState = NULL;
    panelRule = NULL;
    labelEmpty = NULL;
    buttonPrevious = NULL;
    buttonNext = NULL;
    memset(rows, 0, 96);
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
        struct json_object *printRecords = json_object_object_get(root, "PrintRecords");
        if (printRecords != NULL && json_object_is_type(printRecords, json_type_int)) {
            int state = json_object_get_int(printRecords);
            ShowLastState(state);
        } else {
            ShowLastState(TEST_OPEN);
        }
        json_object_put(root);
        return;
    }
    ShowLastState(TEST_OPEN);
}

static void JudgeTest(void)
{
    if (panelPage == NULL) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c:524", "print records test result %0x",
             sourcesGood);
    if ((sourcesGood & 3) == 3) {
        ShowTestResult(TEST_PRINT_RECORDS, TEST_PASSED);
        SaveTestResult(TEST_PRINT_RECORDS, TEST_PASSED);
    } else {
        ShowTestResult(TEST_PRINT_RECORDS, TEST_FAILED);
        SaveTestResult(TEST_PRINT_RECORDS, TEST_FAILED);
    }
    if (buttonBack != NULL) {
        lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
    }
}

void MachinePrintRecordsTestShowCount(unsigned short count)
{
    if (panelPage == NULL || !isCountAwaited) {
        return;
    }
    isCountAwaited = 0;
    recordCount = count;
    switch (recordCount) {
    case 0: {
        if (labelEmpty != NULL) {
            lv_obj_clear_flag(labelEmpty, LV_OBJ_FLAG_HIDDEN);
        }
        int rowCount = 3;
        for (signed char i = 0; rowCount > i; i++) {
            if (rows[i].panel != NULL) {
                lv_obj_add_flag(rows[i].panel, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (buttonPrevious != NULL) {
            lv_obj_add_state(buttonPrevious, LV_STATE_DISABLED);
        }
        if (buttonNext != NULL) {
            lv_obj_add_state(buttonNext, LV_STATE_DISABLED);
        }
        lv_timer_t *timer = lv_timer_create(TestExpired, 10000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        break;
    }
    default:
        firstShown = 1;
        areFilesAwaited = 1;
        CmdGetPrintedFiles(firstShown, 3);
        break;
    }
}

static void ShowRecord(RecordRow row, const char *picture, char *name, long long time, int duration, bool good,
                       bool fileExists, unsigned int source)
{
    (void)fileExists;
    if (row.name != NULL) {
        if (name != NULL && *name != '\0') {
            char *dot = strrchr(name, '.');
            if (dot != NULL) {
                *dot = 0;
            }
            lv_label_set_text(row.name, name);
        } else {
            lv_label_set_text(row.name, "");
        }
    }
    if (row.picture != NULL) {
        if (picture == NULL || *picture == '\0') {
            lv_img_set_src(row.picture, &ui_img_shared_96x96);
        } else {
            char text[258] = {0};
            snprintf(text, sizeof(text), "%s:%s", "S", picture);
            lv_img_set_src(row.picture, text);
        }
        lv_obj_update_layout(row.picture);
        lv_coord_t width = lv_obj_get_width(row.picture);
        lv_coord_t height = lv_obj_get_height(row.picture);
        if (width > 0 && height > 0) {
            lv_coord_t longer = width > height ? width : height;
            int scale = 20480 / longer;
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c:622",
                     "print records img width: %d,height:%d, scale:%d", width, height, scale);
            lv_img_set_zoom(row.picture, scale);
        } else {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_MachinePrintRecordsTest.c:627",
                     "print records img width: %d,height:%d", width, height);
        }
    }
    if (row.duration != NULL) {
        int minutes = duration / 60;
        char text[20] = {0};
        sprintf(text, "%dh%0dm", minutes / 60, minutes % 60);
        lv_label_set_text(row.duration, text);
    }
    if (row.state != NULL) {
        char text[256] = {0};
        if (good) {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_normal.png");
        } else {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "state_error.png");
        }
        lv_img_set_src(row.state, text);
    }
    if (row.time != NULL) {
        time_t start = time;
        struct tm *tm = localtime(&start);
        char text[20] = {0};
        snprintf(text, sizeof(text), "%d/%02d/%02d %02d:%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday,
                 tm->tm_hour, tm->tm_min);
        lv_label_set_text(row.time, text);
    }
    if (row.source != NULL) {
        const char *sourceName = "本地";
        switch (source) {
        case 3:
        case 4:
            sourceName = "创想云";
            if (good) {
                sourcesGood |= 1;
            }
            break;
        case 5:
        case 6:
            sourceName = "切片";
            if (good) {
                sourcesGood |= 2;
            }
            break;
        case 7:
            sourceName = "FLUIDD";
            break;
        default:
            break;
        }
        lv_label_set_text(row.source, sourceName);
    }
    return;
}

void MachinePrintRecordsTestShowFiles(PrintedFile *files, int count)
{
    if (panelPage == NULL || !areFilesAwaited) {
        return;
    }
    areFilesAwaited = 0;
    if (files == NULL) {
        return;
    }
    unsigned char language = GetLanguage();
    LV_UNUSED(language);
    if (count == 0) {
        lv_obj_clear_flag(labelEmpty, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(labelEmpty, LV_OBJ_FLAG_HIDDEN);
    }
    int rowCount = 3;
    for (int i = 0; i < rowCount; i++) {
        if (rows[i].panel == NULL) {
            continue;
        }
        if (i < count) {
            files[i].id = firstShown + i;
            lv_obj_clear_flag(rows[i].panel, LV_OBJ_FLAG_HIDDEN);
            ShowRecord(rows[i], files[i].picture, files[i].name, files[i].time, files[i].duration, files[i].finished,
                       files[i].fileExists, files[i].startWay);
            continue;
        }
        lv_obj_add_flag(rows[i].panel, LV_OBJ_FLAG_HIDDEN);
    }
    if ((sourcesGood & 3) == 3) {
        if (buttonPrevious != NULL) {
            lv_obj_add_state(buttonPrevious, LV_STATE_DISABLED);
        }
        if (buttonNext != NULL) {
            lv_obj_add_state(buttonNext, LV_STATE_DISABLED);
        }
        lv_timer_t *timer = lv_timer_create(TestExpired, 10000, NULL);
        lv_timer_set_repeat_count(timer, 1);
    } else if (firstShown + 2 >= recordCount) {
        if (buttonPrevious != NULL) {
            lv_obj_add_state(buttonPrevious, LV_STATE_DISABLED);
        }
        if (buttonNext != NULL) {
            lv_obj_add_state(buttonNext, LV_STATE_DISABLED);
        }
        lv_timer_t *timer = lv_timer_create(TestExpired, 10000, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

static void PreviousPage(lv_event_t *e)
{
    (void)e;
    if (recordCount == 0) {
        ShowMsgbox("没有打印记录", NULL, 3000, lv_scr_act());
        return;
    }
    if (firstShown <= 1) {
        ShowMsgbox("已经是首页", NULL, 3000, lv_scr_act());
        return;
    }
    firstShown -= 3;
    if (firstShown == 0) {
        firstShown = 1;
    }
    areFilesAwaited = 1;
    CmdGetPrintedFiles(firstShown, 3);
}

static void NextPage(lv_event_t *e)
{
    (void)e;
    if (recordCount == 0) {
        ShowMsgbox("没有打印记录", NULL, 1000, lv_scr_act());
        return;
    }
    if (firstShown + 2 >= recordCount) {
        ShowMsgbox("已经是尾页", NULL, 1000, lv_scr_act());
        return;
    }
    areFilesAwaited = 1;
    firstShown += 3;
    CmdGetPrintedFiles(firstShown, 3);
}

static void ui_event_buttonPrevious(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PreviousPage(e);
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        NextPage(e);
    }
}
