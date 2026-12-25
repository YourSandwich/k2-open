/* k1_horizontal_ui/ui_Screen_MachineRFID_Test.c of display-server 1.1.8.0 (0xad57c-0xafb68). GPLv3. */
#include "ui_Screen_MachineRFID_Test.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <json-c/json.h>

#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_MachineTest.h"
#include "ui_screen_multi_color_common.h"

typedef struct TagRow {
    lv_obj_t *panel;
    lv_obj_t *swatch;
    lv_obj_t *type;
    lv_obj_t *time;
    lv_obj_t *source;
    lv_obj_t *isRead;
} TagRow;
static bool withRack = 1;
static lv_obj_t *panelPage;
static int pageWidth;
static lv_obj_t *panelBar;
static lv_obj_t *buttonBack;
static lv_obj_t *labelLast;
static lv_obj_t *buttonTab;
static lv_obj_t *labelTab;
static lv_obj_t *panelLine;
static lv_obj_t *labelColor;
static lv_obj_t *labelType;
static lv_obj_t *labelTime;
static lv_obj_t *labelSource;
static lv_obj_t *labelTag;
static lv_obj_t *panelRule;
static unsigned char shownParts;
static unsigned char readParts;
static bool isWaiting;
static int lineWidth;
static void *unused1 __attribute__((unused));
static TagRow slotRows[4];
static TagRow rackRow;

static void ForgetPage(void);
static void ReadLastState(void);
static void JudgeTest(void);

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

static int CreateTagRow(TagRow *row, lv_obj_t *parent, lv_coord_t y)
{
    if (row == NULL || parent == NULL) {
        return -1;
    }
    row->panel = lv_obj_create(parent);
    lv_obj_set_size(row->panel, 760, 50);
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
    lv_obj_add_flag(row->panel, LV_OBJ_FLAG_HIDDEN);
    row->swatch = lv_obj_create(row->panel);
    lv_obj_set_size(row->swatch, 46, 46);
    lv_obj_set_x(row->swatch, 53);
    lv_obj_set_align(row->swatch, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_bg_color(row->swatch, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(row->swatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(row->swatch, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(row->swatch, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(row->swatch, 46, LV_PART_MAIN | LV_STATE_DEFAULT);
    row->type = lv_label_create(row->panel);
    lv_obj_set_size(row->type, 100, LV_SIZE_CONTENT);
    lv_obj_set_x(row->type, 180);
    lv_obj_set_align(row->type, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->type, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->type, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->type, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->type, "");
    row->time = lv_label_create(row->panel);
    lv_obj_set_size(row->time, 260, LV_SIZE_CONTENT);
    lv_obj_set_x(row->time, 310);
    lv_obj_set_align(row->time, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->time, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->time, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->time, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->time, "");
    row->source = lv_label_create(row->panel);
    lv_obj_set_size(row->source, 60, LV_SIZE_CONTENT);
    lv_obj_set_x(row->source, 593);
    lv_obj_set_align(row->source, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->source, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->source, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->source, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->source, "");
    row->isRead = lv_label_create(row->panel);
    lv_obj_set_size(row->isRead, 60, LV_SIZE_CONTENT);
    lv_obj_set_x(row->isRead, 680);
    lv_obj_set_align(row->isRead, LV_ALIGN_LEFT_MID);
    lv_obj_set_style_text_font(row->isRead, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(row->isRead, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(row->isRead, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(row->isRead, "");
    return 0;
}

static void ui_event_buttonBack(lv_event_t *e)
{
    char text[256] __attribute__((unused)) = {0};
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineRFID_Test.c:172", "return\n");
        withRack = 1;
        if (panelPage != NULL) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineRFID_Test.c:175", "camera test close laser\n");
            lv_obj_del(panelPage);
            panelPage = NULL;
            ForgetPage();
        }
    }
}

static void ShowTagRow(lv_color_t color, const char *type, const char *source, bool isRead, TagRow *row)
{
    if (row == NULL) {
        return;
    }
    if (row->panel != NULL) {
        lv_obj_clear_flag(row->panel, LV_OBJ_FLAG_HIDDEN);
    }
    if (row->swatch != NULL) {
        lv_obj_set_style_bg_color(row->swatch, color, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(row->swatch, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (row->type != NULL) {
        lv_label_set_text(row->type, type != NULL ? type : "");
    }
    if (row->source != NULL) {
        lv_label_set_text(row->source, source != NULL ? source : "");
    }
    time_t now = time(NULL);
    struct tm *tm = localtime(&now);
    char text[20] = {0};
    snprintf(text, sizeof(text), "%d/%02d/%02d %02d:%02d", tm->tm_year + 1900, tm->tm_mon + 1, tm->tm_mday, tm->tm_hour,
             tm->tm_min);
    if (row->time != NULL) {
        lv_label_set_text(row->time, text);
    }
    if (row->isRead != NULL) {
        lv_label_set_text(row->isRead, isRead ? "是" : "否");
    }
}

static void TestExpired(lv_timer_t *timer)
{
    (void)timer;
    JudgeTest();
}

void MachineRFID_TestReset(void)
{
    withRack = 0;
}

void MachineRFID_TestShowBox(CfsBox *box, CfsSlot *rack)
{
    if (panelPage == NULL) {
        return;
    }
    if (!isWaiting) {
        return;
    }
    isWaiting = 0;
    if (box != NULL) {
        shownParts |= 1;
        int count = 4;
        unsigned char read = 0;
        unsigned char all = 0;
        for (int i = 0; i < count; i++) {
            all |= 1 << i;
            if (i > 3) {
                break;
            }
            if (box->present != 0 && box->slots[i].official != 0) {
                read |= 1 << i;
            }
            extern int UndeclaredFindCfsBox() __asm__("FindCfsBox");
            char position = UndeclaredFindCfsBox(box->number) * 4 + i;
            char *typeName = "--";
            if (box->slots[i].percent == 0) {
                typeName = "/";
            } else if (strlen(box->slots[i].type) != 0) {
                typeName = box->slots[i].type;
            }
            ShowTagRow(lv_color_hex(box->slots[i].color), typeName, CfsSlotShortName(position),
                       box->slots[i].official != 0, &slotRows[i]);
        }
        if (all != 0 && all == (read & all)) {
            readParts |= 1;
        }
    }
    if (rack != NULL) {
        if (box == NULL) {
            if (rackRow.panel != NULL) {
                lv_obj_set_y(rackRow.panel, 161);
            }
        } else {
            int rows = 4;
            if (rackRow.panel != NULL) {
                lv_obj_set_y(rackRow.panel, rows * 65 + 161);
            }
        }
        shownParts |= 2;
        if (rack->official != 0) {
            readParts |= 2;
        }
        if (!withRack && (shownParts & 1) != 0) {
            readParts |= 2;
        }
        const char *rackType = "--";
        LV_UNUSED(rackType);
        if (rack->percent == 0) {
            rackType = "/";
        } else if (strlen(rack->type) != 0) {
            rackType = rack->type;
        }
        if (withRack) {
            ShowTagRow(lv_color_hex(rack->color), rack->type, "机身", rack->official != 0, &rackRow);
        }
    }
    lv_timer_t *timer = lv_timer_create(TestExpired, 10000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

void ui_rfid_test_init(lv_obj_t *parent)
{
    (void)parent;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_MachineRFID_Test.c:323", "ui_rfid_test_init\n");
    shownParts = 0;
    readParts = 0;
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
    labelTab = CreateLabelAt(buttonTab, "RFID检测", lv_font25.font, lv_color_white(), LV_ALIGN_CENTER, buttonTab, 0, 0);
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
    labelColor = lv_label_create(panelPage);
    lv_label_set_text(labelColor, "耗材颜色");
    lv_obj_set_size(labelColor, 100, 32);
    lv_obj_set_style_text_font(labelColor, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelColor, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelColor, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelColor, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelColor, 45);
    lv_obj_set_y(labelColor, 85);
    labelType = lv_label_create(panelPage);
    lv_label_set_text(labelType, "耗材类型");
    lv_obj_set_size(labelType, 100, 32);
    lv_obj_set_style_text_font(labelType, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelType, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelType, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelType, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelType, 200);
    lv_obj_set_y(labelType, 85);
    labelTime = lv_label_create(panelPage);
    lv_label_set_text(labelTime, "识别时间");
    lv_obj_set_size(labelTime, 100, 32);
    lv_obj_set_style_text_font(labelTime, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTime, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTime, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelTime, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelTime, 410);
    lv_obj_set_y(labelTime, 85);
    labelSource = lv_label_create(panelPage);
    lv_label_set_text(labelSource, "来源");
    lv_obj_set_size(labelSource, 60, 32);
    lv_obj_set_style_text_font(labelSource, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelSource, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSource, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelSource, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelSource, 613);
    lv_obj_set_y(labelSource, 85);
    labelTag = lv_label_create(panelPage);
    lv_label_set_text(labelTag, "RFID");
    lv_obj_set_size(labelTag, 60, 32);
    lv_obj_set_style_text_font(labelTag, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelTag, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTag, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_align(labelTag, LV_ALIGN_TOP_LEFT);
    lv_obj_set_x(labelTag, 700);
    lv_obj_set_y(labelTag, 85);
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
    int count = 4;
    for (int i = 0; i < count; i++) {
        CreateTagRow(&slotRows[i], panelPage, i * 65 + 161);
    }
    CreateTagRow(&rackRow, panelPage, count * 65 + 161);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_CLICKED, NULL);
    ReadLastState();
    isWaiting = 1;
    CmdGetCfs();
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
    labelColor = NULL;
    labelType = NULL;
    labelTime = NULL;
    labelSource = NULL;
    labelTag = NULL;
    panelRule = NULL;
    memset(slotRows, 0, 96);
    memset(&rackRow, 0, 24);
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
        struct json_object *rFID = json_object_object_get(root, "RFID");
        if (rFID != NULL && json_object_is_type(rFID, json_type_int)) {
            int state = json_object_get_int(rFID);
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
    if ((shownParts & 3) == 3) {
        if ((readParts & 3) == 3) {
            ShowTestResult(TEST_RFID, TEST_PASSED);
            SaveTestResult(TEST_RFID, TEST_PASSED);
        } else {
            ShowTestResult(TEST_RFID, TEST_FAILED);
            SaveTestResult(TEST_RFID, TEST_FAILED);
        }
    } else if ((shownParts & 3) == 1) {
        if ((readParts & 3) == 1) {
            ShowTestResult(TEST_RFID, TEST_PASSED);
            SaveTestResult(TEST_RFID, TEST_PASSED);
        } else {
            ShowTestResult(TEST_RFID, TEST_FAILED);
            SaveTestResult(TEST_RFID, TEST_FAILED);
        }
    } else if ((shownParts & 3) == 2) {
        if ((readParts & 3) == 2) {
            ShowTestResult(TEST_RFID, TEST_PASSED);
            SaveTestResult(TEST_RFID, TEST_PASSED);
        } else {
            ShowTestResult(TEST_RFID, TEST_FAILED);
            SaveTestResult(TEST_RFID, TEST_FAILED);
        }
    } else {
        ShowTestResult(TEST_RFID, TEST_OPEN);
        SaveTestResult(TEST_RFID, TEST_OPEN);
    }
    if (buttonBack != NULL) {
        lv_event_send(buttonBack, LV_EVENT_CLICKED, NULL);
    }
}
