/* The Z offset of a running print. It moves: each press shifts the distance between nozzle and bed.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_ExpertZoffset.c (0x15a68c-0x15bf98), 1:1 reference. GPLv3. */
#include "ui_screen_ExpertZoffset.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui_Screen_ExpertMode.h"
#include "ui_Screen_Widgets.h"

static float steps[5] = {0.05000000074505806f, 0.02500000037252903f, 0.009999999776482582f, 0.004999999888241291f,
                         0.0f};
static double zOffset;
static unsigned int chosen;
static lv_obj_t *panelBack;
static lv_obj_t *panelContent;
static lv_obj_t *labelZOffset;
static lv_obj_t *labelOffset;
static lv_obj_t *checkboxStep[5];
static lv_obj_t *panelDot[5];
static int activeIndex;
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
    lv_obj_set_width(checkbox, LV_SIZE_CONTENT);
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
    lv_obj_set_size(panel, 19, 19);
    lv_obj_set_pos(panel, 7, 7);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    return panel;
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
    printf("Selected radio buttons: %d\n", activeIndex);
    lv_obj_add_flag(lv_obj_get_child(before, 0), LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(lv_obj_get_child(target, 0), LV_OBJ_FLAG_HIDDEN);
    chosen = activeIndex;
}

static void MoreOffset(lv_event_t *e)
{
    (void)e;
    float step = steps[chosen];
    if (uiStart.zDirection == 1) {
        step = 0.0f - steps[chosen];
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertZoffset.c:131", "ExpertOffsetAdd offset_z = %f !!\n", step);
    if (zOffset - step >= 5.0) {
        if (zOffset < 5.0) {
            double rest = 5.0 - zOffset;
            if (uiStart.zDirection == 1) {
                rest = -rest;
            }
            CmdSetZOffset((float)rest);
        }
        ShowMsgbox(textHasReachedTheLimitValue[GetLanguage()], NULL, 2000, lv_scr_act());
    } else {
        CmdSetZOffset(step);
    }
}

static void LessOffset(lv_event_t *e)
{
    (void)e;
    float step = -steps[chosen];
    if (uiStart.zDirection == 1) {
        step = steps[chosen];
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertZoffset.c:156", "ExpertOffsetSub offset_z = %f !!\n", step);
    if (zOffset - step <= -5.0) {
        if (zOffset > -5.0) {
            double rest = -5.0 - zOffset;
            if (uiStart.zDirection == 1) {
                rest = -rest;
            }
            CmdSetZOffset((float)rest);
        }
        ShowMsgbox(textHasReachedTheLimitValue[GetLanguage()], NULL, 2000, lv_scr_act());
    } else {
        CmdSetZOffset(step);
    }
}

static void ShowOffset(void)
{
    char text[20] = {0};
    if (uiStart.zDirection == 1) {
        if (zOffset != 0.0) {
            snprintf(text, sizeof(text), "%.3fmm", -zOffset);
        } else {
            snprintf(text, sizeof(text), "%.3fmm", zOffset);
        }
    } else {
        snprintf(text, sizeof(text), "%.3fmm", zOffset);
    }
    if (labelOffset != NULL) {
        lv_label_set_text(labelOffset, text);
    }
    if (zOffset == 5.0) {
        char text2[256] = {0};
        memset(text2, 0, sizeof(text2));
        snprintf(text2, sizeof(text2), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Add_Disable.png");
        lv_img_set_src(imageMore, text2);
    } else if (zOffset < 5.0 && zOffset > -5.0) {
        char text3[256] = {0};
        snprintf(text3, sizeof(text3), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Add_Normal.png");
        lv_img_set_src(imageMore, text3);
        memset(text3, 0, sizeof(text3));
        snprintf(text3, sizeof(text3), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Sub_Normal.png");
        lv_img_set_src(imageLess, text3);
    } else if (zOffset == -5.0) {
        char text4[256] = {0};
        memset(text4, 0, sizeof(text4));
        snprintf(text4, sizeof(text4), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Sub_Disable.png");
        lv_img_set_src(imageLess, text4);
    }
}

void ExpertZoffsetShowOffset(double offset)
{
    zOffset = offset;
    printf("expert_set_offset_z offset_z = %f !!\n", offset);
    ShowOffset();
}

static void ui_event_imageMore(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        MoreOffset(e);
        ShowOffset();
    }
    if (code == LV_EVENT_PRESSED) {
        char text[256] = {0};
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Add_Focus.png");
        lv_img_set_src(imageMore, text);
    }
    if (code == LV_EVENT_RELEASED) {
        char text[256] = {0};
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Add_Normal.png");
        lv_img_set_src(imageMore, text);
    }
}

static void ui_event_imageLess(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    LV_UNUSED(userData);
    if (code == LV_EVENT_CLICKED) {
        LessOffset(e);
        ShowOffset();
    }
    if (code == LV_EVENT_PRESSED) {
        char text[256] = {0};
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Sub_Focus.png");
        lv_img_set_src(imageLess, text);
    }
    if (code == LV_EVENT_RELEASED) {
        char text[256] = {0};
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Sub_Normal.png");
        lv_img_set_src(imageLess, text);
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

void ui_screen_ExpertZoffset_screen_init(void)
{
    panelBack = lv_obj_create(ui_Screen_ExpertMode);
    lv_obj_set_size(panelBack, 800, 480);
    lv_obj_clear_flag(panelBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBack, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBack, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_blend_mode(panelBack, LV_BLEND_MODE_NORMAL, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panelBack, ui_event_panelBack, LV_EVENT_CLICKED, panelBack);
    panelContent = lv_obj_create(panelBack);
    lv_obj_set_width(panelContent, 405);
    lv_obj_set_height(panelContent, 438);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelContent, LV_ALIGN_CENTER, 0, 0);
    labelZOffset = lv_label_create(panelContent);
    lv_obj_set_width(labelZOffset, LV_SIZE_CONTENT);
    lv_obj_set_height(labelZOffset, LV_SIZE_CONTENT);
    lv_obj_set_align(labelZOffset, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(labelZOffset, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_label_set_long_mode(labelZOffset, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelZOffset, textZOffset[GetLanguage()]);
    lv_obj_set_style_text_color(labelZOffset, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelZOffset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelZOffset, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelZOffset, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panel = lv_obj_create(panelContent);
    lv_obj_set_size(panel, 200, 380);
    lv_obj_set_pos(panel, 15, 75);
    lv_obj_set_style_radius(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(panel, StepChosen, LV_EVENT_CLICKED, &activeIndex);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text2[12];
    for (int i = 0; i <= 3; i++) {
        memset(text2, 0, sizeof(text2));
        logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertZoffset.c:346", "number:%d", 12);
        if (i == 0) {
            snprintf(text2, sizeof(text2), "%.3fmm", steps[i]);
        } else if (i <= 2) {
            snprintf(text2, sizeof(text2), "%.3fmm", steps[i]);
        } else {
            snprintf(text2, sizeof(text2), "%.3fmm", steps[i]);
        }
        checkboxStep[i] = CreateCheckbox(panel, 0, i * 75, text2);
        panelDot[i] = CreateDot(checkboxStep[i]);
    }
    lv_obj_add_state(checkboxStep[0], LV_STATE_CHECKED);
    lv_obj_clear_flag(panelDot[0], LV_OBJ_FLAG_HIDDEN);
    for (int i = 0; i <= 2; i++) {
        CreateLine(panel, panelBetween[i], 15, i * 75 + 31, 2, 45, lv_color_hex(0x9B9FA5));
    }
    imageMore = lv_img_create(panelContent);
    char text[256] = {0};
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Add_Normal.png");
    lv_img_set_src(imageMore, text);
    lv_obj_set_size(imageMore, 130, 97);
    lv_obj_set_pos(imageMore, 212, 87);
    lv_obj_add_flag(imageMore, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageMore, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(imageMore, ui_event_imageMore, LV_EVENT_ALL, imageMore);
    imageLess = lv_img_create(panelContent);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "zoffset_Sub_Normal.png");
    lv_img_set_src(imageLess, text);
    lv_obj_set_size(imageLess, 130, 97);
    lv_obj_set_pos(imageLess, 212, 228);
    lv_obj_add_flag(imageLess, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLess, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(imageLess, ui_event_imageLess, LV_EVENT_ALL, imageMore);
    labelOffset = lv_label_create(panelContent);
    lv_obj_set_width(labelOffset, 172);
    lv_obj_set_height(labelOffset, 38);
    lv_obj_set_align(labelOffset, LV_ALIGN_TOP_LEFT);
    lv_obj_set_pos(labelOffset, 188, 186);
    lv_obj_clear_flag(labelOffset, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_label_set_long_mode(labelOffset, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text_fmt(labelOffset, "%.3f", zOffset);
    lv_obj_set_style_text_color(labelOffset, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOffset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelOffset, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOffset, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelBack, LV_OBJ_FLAG_HIDDEN);
    GetPrinterItem(UI_GET_DEV_AXIS_RECOUP_DATA, 1, "");
}

void ExpertZoffsetOpen(void)
{
    lv_obj_clear_flag(panelBack, LV_OBJ_FLAG_HIDDEN);
    GetPrinterItem(UI_GET_DEV_AXIS_RECOUP_DATA, 1, "");
    HideSideBar();
}

static void HidePage(void)
{
    lv_obj_add_flag(panelBack, LV_OBJ_FLAG_HIDDEN);
    logcImpl(1, "k1_horizontal_ui/ui_screen_ExpertZoffset.c:421", "----- ui_HideScreenZoffsetPage");
    ShowSideBar();
}

void ExpertZoffsetLoad(void)
{
    lv_disp_load_scr(panelBack);
    CmdGetHomedAxes();
}

void ExpertZoffsetShowLanguage(void)
{
    if (labelZOffset != NULL) {
        lv_label_set_text(labelZOffset, textZOffset[GetLanguage()]);
    }
}
