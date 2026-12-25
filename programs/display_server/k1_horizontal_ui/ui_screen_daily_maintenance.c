/* Routine maintenance: rails, camera and fans, each with a dot when it is due and a tip with a link to Creality's wiki.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_daily_maintenance.c (0x1957a8-0x197c28), 1:1 reference. GPLv3. */
#include "ui_screen_daily_maintenance.h"

#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_CustomerService.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_daily_maintenance;
static lv_obj_t *panelNavigation;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelTitle;
static lv_obj_t *labelTitle;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *rowLubrication;
static lv_obj_t *dotLubrication;
static lv_obj_t *labelLubrication;
static lv_obj_t *imageLubricationMore;
static lv_obj_t *rowCamera;
static lv_obj_t *dotCamera;
static lv_obj_t *labelCamera;
static lv_obj_t *imageCameraMore;
static lv_obj_t *rowFan;
static lv_obj_t *dotFan;
static lv_obj_t *labelFan;
static lv_obj_t *imageFanMore;

static void ui_event_rowLubrication(lv_event_t *e);
static void ui_event_rowCamera(lv_event_t *e);
static void ui_event_rowFan(lv_event_t *e);

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_CUSTOMER_SERVICE);
}

static void ui_event_screen_daily_maintenance(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_daily_maintenance.c:85", "load camerasetting page.");
        if (deviceModel == 1017) {
            if (rowCamera != NULL)
                lv_obj_add_flag(rowCamera, LV_OBJ_FLAG_HIDDEN);
            if (rowFan != NULL)
                lv_obj_set_y(rowFan, 146);
        }
    }
}

void ui_screen_daily_maintenance_screen_init(void)
{
    ui_screen_daily_maintenance = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_daily_maintenance, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    panelNavigation = lv_obj_create(ui_screen_daily_maintenance);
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
    panelBody = lv_obj_create(ui_screen_daily_maintenance);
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
    lv_label_set_text(labelTitle, textRoutineMaintenance[language]);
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
    rowLubrication = lv_obj_create(panelContent);
    lv_obj_set_width(rowLubrication, 696);
    lv_obj_set_height(rowLubrication, 61);
    lv_obj_set_x(rowLubrication, 0);
    lv_obj_set_y(rowLubrication, 85);
    lv_obj_clear_flag(rowLubrication, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowLubrication, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowLubrication, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowLubrication, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowLubrication, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLubrication = lv_label_create(rowLubrication);
    lv_obj_set_width(labelLubrication, LV_SIZE_CONTENT);
    lv_obj_set_height(labelLubrication, LV_SIZE_CONTENT);
    lv_obj_set_x(labelLubrication, 26);
    lv_obj_set_y(labelLubrication, 0);
    lv_obj_set_align(labelLubrication, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelLubrication, textMotionSystemLubrication[language]);
    lv_obj_set_style_text_color(labelLubrication, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelLubrication, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLubrication, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotLubrication = lv_obj_create(rowLubrication);
    lv_obj_set_width(dotLubrication, 6);
    lv_obj_set_height(dotLubrication, 6);
    lv_obj_align_to(dotLubrication, labelLubrication, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotLubrication, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotLubrication, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotLubrication, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotLubrication, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotLubrication, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotLubrication, LV_OBJ_FLAG_HIDDEN);
    imageLubricationMore = lv_img_create(rowLubrication);
    lv_img_set_src(imageLubricationMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageLubricationMore, 14);
    lv_obj_set_height(imageLubricationMore, 28);
    lv_obj_set_x(imageLubricationMore, -36);
    lv_obj_set_align(imageLubricationMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageLubricationMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLubricationMore, LV_OBJ_FLAG_SCROLLABLE);
    rowCamera = lv_obj_create(panelContent);
    lv_obj_set_width(rowCamera, 696);
    lv_obj_set_height(rowCamera, 61);
    lv_obj_set_x(rowCamera, 0);
    lv_obj_set_y(rowCamera, 146);
    lv_obj_clear_flag(rowCamera, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowCamera, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowCamera, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowCamera, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowCamera, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCamera = lv_label_create(rowCamera);
    lv_obj_set_width(labelCamera, LV_SIZE_CONTENT);
    lv_obj_set_height(labelCamera, LV_SIZE_CONTENT);
    lv_obj_set_x(labelCamera, 26);
    lv_obj_set_y(labelCamera, 0);
    lv_obj_set_align(labelCamera, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelCamera, textCameraMaintenance[language]);
    lv_obj_set_style_text_color(labelCamera, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCamera, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCamera, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotCamera = lv_obj_create(rowCamera);
    lv_obj_set_width(dotCamera, 6);
    lv_obj_set_height(dotCamera, 6);
    lv_obj_align_to(dotCamera, labelCamera, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotCamera, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotCamera, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotCamera, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotCamera, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotCamera, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotCamera, LV_OBJ_FLAG_HIDDEN);
    imageCameraMore = lv_img_create(rowCamera);
    lv_img_set_src(imageCameraMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageCameraMore, 14);
    lv_obj_set_height(imageCameraMore, 28);
    lv_obj_set_x(imageCameraMore, -36);
    lv_obj_set_y(imageCameraMore, 0);
    lv_obj_set_align(imageCameraMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageCameraMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageCameraMore, LV_OBJ_FLAG_SCROLLABLE);
    rowFan = lv_obj_create(panelContent);
    lv_obj_set_width(rowFan, 696);
    lv_obj_set_height(rowFan, 61);
    lv_obj_set_x(rowFan, 0);
    lv_obj_set_y(rowFan, 207);
    lv_obj_clear_flag(rowFan, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(rowFan, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rowFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rowFan, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rowFan, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelFan = lv_label_create(rowFan);
    lv_obj_set_width(labelFan, LV_SIZE_CONTENT);
    lv_obj_set_height(labelFan, LV_SIZE_CONTENT);
    lv_obj_set_x(labelFan, 26);
    lv_obj_set_y(labelFan, 0);
    lv_obj_set_align(labelFan, LV_ALIGN_LEFT_MID);
    lv_label_set_text(labelFan, textFanCheck[language]);
    lv_obj_set_style_text_color(labelFan, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelFan, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    dotFan = lv_obj_create(rowFan);
    lv_obj_set_width(dotFan, 6);
    lv_obj_set_height(dotFan, 6);
    lv_obj_align_to(dotFan, labelFan, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    lv_obj_set_style_radius(dotFan, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dotFan, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dotFan, lv_color_hex(0xFF4848), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(dotFan, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(dotFan, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dotFan, LV_OBJ_FLAG_HIDDEN);
    imageFanMore = lv_img_create(rowFan);
    lv_img_set_src(imageFanMore, &ui_img_shared_14x28);
    lv_obj_set_width(imageFanMore, 14);
    lv_obj_set_height(imageFanMore, 28);
    lv_obj_set_x(imageFanMore, -36);
    lv_obj_set_y(imageFanMore, 0);
    lv_obj_set_align(imageFanMore, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(imageFanMore, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFanMore, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_daily_maintenance, ui_event_screen_daily_maintenance, LV_EVENT_SCREEN_LOADED, NULL);
    lv_obj_add_event_cb(rowLubrication, ui_event_rowLubrication, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowCamera, ui_event_rowCamera, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(rowFan, ui_event_rowFan, LV_EVENT_ALL, NULL);
}

void MaintenanceShowLanguage(void)
{
    unsigned char language = GetLanguage();
    char text[40] __attribute__((unused)) = {0};
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textRoutineMaintenance[language]);
    if (labelBack != NULL)
        lv_label_set_text(labelBack, textBack[language]);
    if (labelLubrication != NULL) {
        lv_label_set_text(labelLubrication, textMotionSystemLubrication[language]);
        if (dotLubrication != NULL)
            lv_obj_align_to(dotLubrication, labelLubrication, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelCamera != NULL) {
        lv_label_set_text(labelCamera, textCameraMaintenance[language]);
        if (dotCamera != NULL)
            lv_obj_align_to(dotCamera, labelCamera, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
    if (labelFan != NULL) {
        lv_label_set_text(labelFan, textFanCheck[language]);
        if (dotFan != NULL)
            lv_obj_align_to(dotFan, labelFan, LV_ALIGN_OUT_RIGHT_TOP, 5, 3);
    }
}

static void LubricationDoneEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("routine_maintenance", "motion_mechanism_lubrication");
    }
}

static void LubricationTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowLubrication(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/maintenance-tips";
        if (deviceModel == 1017) {
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/motion-mechanism-lubrication";
        } else if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/maintenance-tips";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/maintenance-tips";
        }
        ShowMaintenanceTip(textMotionSystemLubrication[GetLanguage()], address, LubricationDoneEvent,
                           LubricationTipCloseEvent);
    }
}

static void CameraDoneEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("routine_maintenance", "camera_maintenance");
    }
}

static void CameraTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowCamera(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/maintenance-tips";
        if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/maintenance-tips";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/maintenance-tips";
        }
        ShowMaintenanceTip(textCameraMaintenance[GetLanguage()], address, CameraDoneEvent, CameraTipCloseEvent);
    }
}

static void FanDoneEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
        if (!IsPrintIdle()) {
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        CmdClearMaintenance("routine_maintenance", "fan_inspection");
    }
}

static void FanTipCloseEvent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CloseMaintenanceTip();
        ShowSideBar();
    }
}

static void ui_event_rowFan(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        char *address = "https://wiki.creality.com/zh/k2-flagship-series/k2-plus/maintenance-tips";
        if (deviceModel == 1017) {
            address = "https://wiki.creality.com/zh/sermoon-series/sermoon-m300/fan-inspection";
        } else if (deviceModel == 1015) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2/maintenance-tips";
        } else if (deviceModel == 1014) {
            address = "https://wiki.creality.com/zh/k2-flagship-series/k2-pro/maintenance-tips";
        }
        ShowMaintenanceTip(textFanCheck[GetLanguage()], address, FanDoneEvent, FanTipCloseEvent);
    }
}

void MaintenanceShowLubricationDue(bool due)
{
    if (dotLubrication == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotLubrication, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotLubrication, LV_OBJ_FLAG_HIDDEN);
    }
}

void MaintenanceShowCameraDue(bool due)
{
    if (dotCamera == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotCamera, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotCamera, LV_OBJ_FLAG_HIDDEN);
    }
}

void MaintenanceShowFanDue(bool due)
{
    if (dotFan == NULL)
        return;
    if (due) {
        lv_obj_clear_flag(dotFan, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(dotFan, LV_OBJ_FLAG_HIDDEN);
    }
}
