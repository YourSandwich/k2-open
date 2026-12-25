/* Wearing parts of the CFS: the tube and the desiccant, each with a dot when it is due and a tip with a link to Creality's wiki.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_cfs_consumable_parts_replacement.c (0x190778-0x1923d4), 1:1 reference. GPLv3. */
#include "ui_screen_cfs_consumable_parts_replacement.h"

#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_CustomerService.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_cfs_consumable_parts_replacement;
static lv_obj_t *panelNavigation;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *rowTube;
static lv_obj_t *dotTube;
static lv_obj_t *labelTube;
static lv_obj_t *imageTubeMore;
static lv_obj_t *rowDesiccant;
static lv_obj_t *dotDesiccant;
static lv_obj_t *labelDesiccant;
static lv_obj_t *imageDesiccantMore;

static void ui_event_rowTube(lv_event_t *e);
static void ui_event_rowDesiccant(lv_event_t *e);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_CUSTOMER_SERVICE);
}

static void ui_event_screen_cfs_consumable_parts_replacement(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED)
        logcImpl(1, "k1_horizontal_ui/ui_screen_cfs_consumable_parts_replacement.c:69", "load camerasetting page.");
}

void ui_screen_cfs_consumable_parts_replacement_screen_init(void)
{
    ui_screen_cfs_consumable_parts_replacement = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_cfs_consumable_parts_replacement, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    panelNavigation = lv_obj_create(ui_screen_cfs_consumable_parts_replacement);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBody = lv_obj_create(ui_screen_cfs_consumable_parts_replacement);
    lv_obj_set_width(panelBody, 720);
    lv_obj_set_height(panelBody, 480);
    lv_obj_set_x(panelBody, 80);
    lv_obj_set_y(panelBody, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_width(panelContent, 696);
    lv_obj_set_height(panelContent, 456);
    lv_obj_set_x(panelContent, -1);
    lv_obj_set_y(panelContent, 0);
    lv_obj_set_align(panelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelTitle = lv_obj_create(panelContent);
    lv_obj_set_width(panelTitle, 665);
    lv_obj_set_height(panelTitle, 65);
    lv_obj_set_x(panelTitle, 10);
    lv_obj_set_y(panelTitle, 0);
    lv_obj_clear_flag(panelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(panelTitle);
    lv_obj_set_width(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTitle, 15);
    lv_obj_set_y(labelTitle, 0);
    lv_obj_set_align(labelTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelTitle, textCFSConsumableReplacement[language]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelContent);
    lv_obj_set_width(buttonBack, 116);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_set_x(buttonBack, 560);
    lv_obj_set_y(buttonBack, 381);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBack = lv_label_create(buttonBack);
    lv_obj_set_width(labelBack, lv_pct(100));
    lv_obj_set_height(labelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(labelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelBack, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBack, textBack[language]);
    lv_obj_set_style_text_align(labelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    rowTube = lv_obj_create(panelContent);
    lv_obj_set_width(rowTube, 696);
    lv_obj_set_height(rowTube, 61);
    lv_obj_set_x(rowTube, 0);
    lv_obj_set_y(rowTube, 85);
    lv_obj_clear_flag(rowTube, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowTube, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowTube, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowTube, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowTube, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTube = lv_label_create(rowTube);
    lv_obj_set_width(labelTube, LV_SIZE_CONTENT);
    lv_obj_set_height(labelTube, LV_SIZE_CONTENT);
    lv_obj_set_x(labelTube, 26);
    lv_obj_set_y(labelTube, 0);
    lv_obj_set_align(labelTube, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelTube, textReplacementOfCFSPTFETube[language]);
    lv_obj_set_style_text_color(labelTube, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelTube, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTube, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotTube = lv_obj_create(rowTube);
    lv_obj_set_width(dotTube, 6);
    lv_obj_set_height(dotTube, 6);
    lv_obj_align_to(dotTube, labelTube, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotTube, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotTube, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotTube, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotTube, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotTube, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotTube, LV_OBJ_FLAG_HIDDEN);
    imageTubeMore = lv_img_create(rowTube);
    lv_img_set_src(imageTubeMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageTubeMore, 14);
    lv_obj_set_height(imageTubeMore, 28);
    lv_obj_set_x(imageTubeMore, -36);
    lv_obj_set_align(imageTubeMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageTubeMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageTubeMore, LV_OBJ_FLAG_SCROLLABLE);
    rowDesiccant = lv_obj_create(panelContent);
    lv_obj_set_width(rowDesiccant, 696);
    lv_obj_set_height(rowDesiccant, 61);
    lv_obj_set_x(rowDesiccant, 0);
    lv_obj_set_y(rowDesiccant, 146);
    lv_obj_clear_flag(rowDesiccant, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowDesiccant, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowDesiccant, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowDesiccant, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowDesiccant, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDesiccant = lv_label_create(rowDesiccant);
    lv_obj_set_width(labelDesiccant, LV_SIZE_CONTENT);
    lv_obj_set_height(labelDesiccant, LV_SIZE_CONTENT);
    lv_obj_set_x(labelDesiccant, 26);
    lv_obj_set_y(labelDesiccant, 0);
    lv_obj_set_align(labelDesiccant, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelDesiccant, textReplacementOfCFSDesiccant[language]);
    lv_obj_set_style_text_color(labelDesiccant, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDesiccant, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDesiccant, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotDesiccant = lv_obj_create(rowDesiccant);
    lv_obj_set_width(dotDesiccant, 6);
    lv_obj_set_height(dotDesiccant, 6);
    lv_obj_align_to(dotDesiccant, labelDesiccant, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotDesiccant, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotDesiccant, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotDesiccant, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotDesiccant, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotDesiccant, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotDesiccant, LV_OBJ_FLAG_HIDDEN);
    imageDesiccantMore = lv_img_create(rowDesiccant);
    lv_img_set_src(imageDesiccantMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageDesiccantMore, 14);
    lv_obj_set_height(imageDesiccantMore, 28);
    lv_obj_set_x(imageDesiccantMore, -36);
    lv_obj_set_y(imageDesiccantMore, 0);
    lv_obj_set_align(imageDesiccantMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageDesiccantMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageDesiccantMore, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_cfs_consumable_parts_replacement, ui_event_screen_cfs_consumable_parts_replacement,
                        LV_EVENT_SCREEN_LOADED, NULL);
    lv_obj_add_event_cb(rowTube, ui_event_rowTube, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowDesiccant, ui_event_rowDesiccant, LV_EVENT_ALL, NULL);
}

void CfsPartsShowLanguage(void)
{
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textCFSConsumableReplacement[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    if (labelTube != NULL) {
        lv_label_set_text(labelTube, textReplacementOfCFSPTFETube[language]);
        if (dotTube != NULL)
            lv_obj_align_to(dotTube, labelTube, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelDesiccant != NULL) {
        lv_label_set_text(labelDesiccant, textReplacementOfCFSDesiccant[language]);
        if (dotDesiccant != NULL)
            lv_obj_align_to(dotDesiccant, labelDesiccant, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
}

static void TubeReplacedEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("cfs_wear_parts_replacement", "cfs_teflon_tube");
    }
}

static void TubeTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowTube(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/cfs/replace-cfs-hub-teflon-tube";
        if (deviceModel == 1017)
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/replace-cfs-ptfe-tube";
        ShowMaintenanceTip(textReplacementOfCFSPTFETube[GetLanguage()], address, TubeReplacedEvent, TubeTipCloseEvent);
    }
}

static void DesiccantReplacedEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("cfs_wear_parts_replacement", "cfs_desiccant");
    }
}

static void DesiccantTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowDesiccant(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/cfs/replace-cfs-desiccant";
        if (deviceModel == 1017)
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/replace-cfs-desiccant";
        ShowMaintenanceTip(textReplacementOfCFSDesiccant[GetLanguage()], address, DesiccantReplacedEvent,
                           DesiccantTipCloseEvent);
    }
}

void CfsPartsShowTubeDue(bool due)
{
    if (dotTube == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotTube, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotTube, LV_OBJ_FLAG_HIDDEN);
    }
}

void CfsPartsShowDesiccantDue(bool due)
{
    if (dotDesiccant == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotDesiccant, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotDesiccant, LV_OBJ_FLAG_HIDDEN);
    }
}
