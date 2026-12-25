/* The flow of a running print, in percent. It changes how much the extruder pushes at once.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertTraffic.c (0x159278-0x15a68c), 1:1 reference. GPLv3. */
#include "ui_screen_ExpertTraffic.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_ExpertMode.h"
#include "ui_Screen_Widgets.h"

static int steps[3] = {5, 1, 1};
static int flow;
static int chosen;
static lv_obj_t *panelBack;
static lv_obj_t *labelFlow;
static lv_obj_t *labelPercent;
static lv_obj_t *checkboxStep[5];
static lv_obj_t *panelDot[5];
static unsigned int activeIndex;
static lv_obj_t *panelBetween[4];
static lv_obj_t *imageMore;
static lv_obj_t *imageLess;

static void HidePage(void);

static void CreateLine(lv_obj_t *parent, lv_obj_t *panel, unsigned short x, unsigned short y, unsigned short width,
                       unsigned short height, lv_color_t color)
{
    panel = lv_obj_create(parent);
    lv_obj_set_width(panel, width);
    lv_obj_set_height(panel, height);
    lv_obj_set_x(panel, x);
    lv_obj_set_y(panel, y);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static lv_obj_t *CreateCheckbox(lv_obj_t *parent, unsigned short x, unsigned short y, const char *text)
{
    lv_obj_t *checkbox = lv_checkbox_create(parent);
    lv_obj_set_pos(checkbox, x, y);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_radius(checkbox, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_checkbox_set_text(checkbox, text);
    lv_obj_set_style_text_font(checkbox, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x9B9FA5), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkbox, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkbox, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_img_src(checkbox, NULL, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_pad_column(checkbox, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    return checkbox;
}

static lv_obj_t *CreateDot(lv_obj_t *parent)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_style_radius(panel, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panel, 12, 12);
    lv_obj_set_pos(panel, 10, 10);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    return panel;
}

void ExpertTrafficCreateLabel(lv_obj_t *parent, lv_obj_t *label, unsigned short width, unsigned short height,
                              const char *text, const lv_font_t *font, lv_color_t color)
{
    label = lv_label_create(parent);
    lv_obj_set_size(label, width, height);
    lv_obj_set_width(label, 240);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_align(label, LV_ALIGN_CENTER);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void StepChosen(lv_event_t *e)
{
    uint32_t *active = lv_event_get_user_data(e);
    lv_obj_t *list = lv_event_get_current_target(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *before = lv_obj_get_child(list, *active);
    if (target == list) {
        return;
    }
    lv_obj_clear_state(before, LV_STATE_CHECKED);
    lv_obj_add_state(target, LV_STATE_CHECKED);
    *active = lv_obj_get_index(target);
    lv_obj_add_flag(lv_obj_get_child(before, 0), LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(lv_obj_get_child(target, 0), LV_OBJ_FLAG_HIDDEN);
    chosen = activeIndex;
}

static void MoreFlow(lv_event_t *e)
{
    (void)e;
    int percent = steps[chosen] + flow;
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertTraffic.c:152", "ExpertTrafficAdd offset_z = %d !!\n", percent);
    if (flow >= 500) {
        ShowMsgbox(textAlreadyTheMaximumValue[GetLanguage()], NULL, 2000, lv_scr_act());
    } else {
        CmdSetPrintFlow(percent);
    }
}

static void LessFlow(lv_event_t *e)
{
    (void)e;
    int percent = flow - steps[chosen];
    if (percent < 0) {
        percent = 0;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertTraffic.c:166", "ExpertTrafficSub traffic = %f !!\n", percent);
    if (flow <= 5) {
        ShowMsgbox(textAlreadyMinimumValue[GetLanguage()], NULL, 2000, lv_layer_top());
    } else {
        CmdSetPrintFlow(percent);
    }
}

static void ShowFlow(void)
{
    char text[10] = {0};
    sprintf(text, "%d%%", flow);
    if (labelPercent != NULL) {
        lv_label_set_text(labelPercent, text);
    }
}

void ExpertTrafficShowPercent(int percent)
{
    flow = percent;
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertTraffic.c:186", "expert_set_traffic_percent traffic = %d !!\n",
             percent);
    ShowFlow();
}

static void ui_event_imageMore(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertTraffic.c:202", "item_traffic_up_event_cb \n");
        MoreFlow(e);
        GetPrinterItem(UI_GET_PRINT_FLOW_PARA, 1, "");
    } else if (code == LV_EVENT_PRESSED) {
        lv_obj_set_style_img_recolor(imageMore, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageMore, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (code == LV_EVENT_RELEASED) {
        lv_obj_set_style_img_recolor(imageMore, lv_color_hex(0x55575A), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageMore, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void ui_event_imageLess(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertTraffic.c:230", "item_traffic_down_event_cb \n");
        LessFlow(e);
        GetPrinterItem(UI_GET_PRINT_FLOW_PARA, 1, "");
    } else if (code == LV_EVENT_PRESSED) {
        lv_obj_set_style_img_recolor(imageLess, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageLess, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (code == LV_EVENT_RELEASED) {
        lv_obj_set_style_img_recolor(imageLess, lv_color_hex(0x414449), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_img_recolor_opa(imageLess, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void ui_event_panelBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        HidePage();
        ExpertModeCloseParts();
    }
}

void ui_screen_ExpertTraffic_screen_init(void)
{
    panelBack = lv_obj_create(ui_Screen_ExpertMode);
    lv_obj_set_size(panelBack, 800, 480);
    lv_obj_clear_flag(panelBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBack, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBack, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_blend_mode(panelBack, LV_BLEND_MODE_NORMAL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panelBack, ui_event_panelBack, LV_EVENT_CLICKED, panelBack);
    lv_obj_set_style_border_width(panelBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(panelBack);
    lv_obj_set_width(panel, 405);
    lv_obj_set_height(panel, 438);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panel, LV_ALIGN_CENTER, 0, 0);
    labelFlow = lv_label_create(panel);
    lv_obj_set_width(labelFlow, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFlow, LV_SIZE_CONTENT);
    lv_obj_set_align(labelFlow, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(labelFlow, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_label_set_long_mode(labelFlow, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelFlow, textFlow[GetLanguage()]);
    lv_obj_set_style_text_color(labelFlow, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFlow, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelFlow, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFlow, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel3 = lv_obj_create(panel);
    lv_obj_set_size(panel3, 130, 380);
    lv_obj_set_pos(panel3, 10, 10);
    lv_obj_set_style_radius(panel3, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panel3, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(panel3, StepChosen, LV_EVENT_CLICKED, &activeIndex);
    lv_obj_set_style_border_width(panel3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text2[20];
    for (int i = 0; i <= 1; i++) {
        memset(text2, 0, sizeof(text2));
        snprintf(text2, sizeof(text2), "%d%c", steps[i], '%');
        checkboxStep[i] = CreateCheckbox(panel3, 0, i * 106 + 100, text2);
        panelDot[i] = CreateDot(checkboxStep[i]);
    }
    lv_obj_add_state(checkboxStep[0], LV_STATE_CHECKED);
    lv_obj_clear_flag(panelDot[0], LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i <= 0; i++) {
        CreateLine(panel3, panelBetween[i], 14, i * 105 + 132, 2, 76, lv_color_hex(0x9B9FA5));
    }
    imageMore = lv_img_create(panel);
    char text[256] = {0};
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "Add.png");
    lv_img_set_src(imageMore, text);
    lv_obj_set_size(imageMore, 96, 68);
    lv_obj_set_pos(imageMore, 240, 90);
    lv_obj_add_flag(imageMore, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageMore, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(imageMore, ui_event_imageMore, LV_EVENT_ALL, imageMore);
    imageLess = lv_img_create(panel);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "Subtract.png");
    lv_img_set_src(imageLess, text);
    lv_obj_set_size(imageLess, 96, 68);
    lv_obj_set_pos(imageLess, 240, 240);
    lv_obj_add_flag(imageLess, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLess, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(imageLess, ui_event_imageLess, LV_EVENT_ALL, imageMore);
    memset(text2, 0, sizeof(text2));
    snprintf(text2, sizeof(text2), "%d", flow);
    labelPercent = lv_label_create(panel);
    lv_obj_set_width(labelPercent, 100);
    lv_obj_set_height(labelPercent, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPercent, LV_ALIGN_TOP_MID);
    lv_obj_set_pos(labelPercent, 110, 185);
    lv_obj_clear_flag(labelPercent, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_label_set_long_mode(labelPercent, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelPercent, text2);
    lv_obj_set_style_text_color(labelPercent, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPercent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelPercent, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPercent, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBack, LV_OBJ_FLAG_HIDDEN);
}

void ExpertTrafficOpen(void)
{
    lv_obj_clear_flag(panelBack, LV_OBJ_FLAG_HIDDEN);
    GetPrinterItem(UI_GET_PRINT_FLOW_PARA, 1, "");
    HideSideBar();
}

static void HidePage(void)
{
    lv_obj_add_flag(panelBack, LV_OBJ_FLAG_HIDDEN);
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertTraffic.c:385", "----- ui_HideScreenTrafficPage");
    ShowSideBar();
}

void ExpertTrafficLoad(void)
{
    lv_disp_load_scr(panelBack);
    CmdGetHomedAxes();
}

void ExpertTrafficShowLanguage(void)
{
    if (labelFlow != NULL) {
        lv_label_set_text(labelFlow, textFlow[GetLanguage()]);
    }
}
