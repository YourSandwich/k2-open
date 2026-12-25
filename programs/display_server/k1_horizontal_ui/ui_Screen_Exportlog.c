/* Save the log to a USB stick, with messages for how far it is; not while the printer prints.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Exportlog.c (0x7b078-0x7d140), 1:1 reference. GPLv3. */
#include "ui_Screen_Exportlog.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_CustomerService.h"
#include "ui_Screen_Widgets.h"

bool startExportLogToLocal = 0;
lv_obj_t *ui_Screen_Exportlog;
lv_obj_t *exportlogButtonBack;
lv_obj_t *imageStick;
lv_obj_t *exportlogPanelContent;
lv_obj_t *exportlogImageService;
lv_obj_t *exportlogLabelBack;
lv_obj_t *panelHint;
lv_obj_t *exportlogImageSettings;
lv_obj_t *exportlogLabelHint;
lv_obj_t *exportlogPanelNavigation;
lv_obj_t *exportlogLabelTitle;
lv_obj_t *exportlogImageFiles;
lv_obj_t *exportlogPanelBody;
lv_obj_t *exportlogImageAxisMove;
lv_obj_t *exportlogPanelTitle;
void *exportlogUnused1;
lv_obj_t *exportlogImageHome;
lv_obj_t *exportlogMsgbox;
lv_obj_t *buttonExport;
lv_obj_t *labelExport;

static void ui_event_imageHome(lv_event_t *e);
static void ui_event_imageAxisMove(lv_event_t *e);
static void ui_event_imageFiles(lv_event_t *e);
static void ui_event_imageSettings(lv_event_t *e);
static void ui_event_imageService(lv_event_t *e);
static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_buttonExport(lv_event_t *e);

void ui_Screen_Exportlog_screen_init(void)
{
    ui_Screen_Exportlog = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_Exportlog, LV_OBJ_FLAG_SCROLLABLE);
    exportlogPanelNavigation = lv_obj_create(ui_Screen_Exportlog);
    lv_obj_set_width(exportlogPanelNavigation, 80);
    lv_obj_set_height(exportlogPanelNavigation, 480);
    lv_obj_clear_flag(exportlogPanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(exportlogPanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(exportlogPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(exportlogPanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(exportlogPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(exportlogPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(exportlogPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(exportlogPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(exportlogPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogImageHome = lv_img_create(exportlogPanelNavigation);
    lv_img_set_src(exportlogImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(exportlogImageHome, 80);
    lv_obj_set_height(exportlogImageHome, 96);
    lv_obj_add_flag(exportlogImageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(exportlogImageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(exportlogImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogImageAxisMove = lv_img_create(exportlogPanelNavigation);
    lv_img_set_src(exportlogImageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(exportlogImageAxisMove, 80);
    lv_obj_set_height(exportlogImageAxisMove, 96);
    lv_obj_set_x(exportlogImageAxisMove, 0);
    lv_obj_set_y(exportlogImageAxisMove, 96);
    lv_obj_add_flag(exportlogImageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(exportlogImageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(exportlogImageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogImageFiles = lv_img_create(exportlogPanelNavigation);
    lv_img_set_src(exportlogImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(exportlogImageFiles, 80);
    lv_obj_set_height(exportlogImageFiles, 96);
    lv_obj_set_x(exportlogImageFiles, 0);
    lv_obj_set_y(exportlogImageFiles, 192);
    lv_obj_add_flag(exportlogImageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(exportlogImageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(exportlogImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogImageSettings = lv_img_create(exportlogPanelNavigation);
    lv_img_set_src(exportlogImageSettings, &ui_img_shared_80x96_9);
    lv_obj_set_width(exportlogImageSettings, 80);
    lv_obj_set_height(exportlogImageSettings, 96);
    lv_obj_set_x(exportlogImageSettings, 0);
    lv_obj_set_y(exportlogImageSettings, 288);
    lv_obj_add_flag(exportlogImageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(exportlogImageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(exportlogImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogImageService = lv_img_create(exportlogPanelNavigation);
    lv_img_set_src(exportlogImageService, &ui_img_shared_80x96_8);
    lv_obj_set_width(exportlogImageService, 80);
    lv_obj_set_height(exportlogImageService, 96);
    lv_obj_set_x(exportlogImageService, 0);
    lv_obj_set_y(exportlogImageService, 384);
    lv_obj_add_flag(exportlogImageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(exportlogImageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(exportlogImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogPanelBody = lv_obj_create(ui_Screen_Exportlog);
    lv_obj_set_width(exportlogPanelBody, 720);
    lv_obj_set_height(exportlogPanelBody, 480);
    lv_obj_set_x(exportlogPanelBody, 80);
    lv_obj_set_y(exportlogPanelBody, 0);
    lv_obj_clear_flag(exportlogPanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(exportlogPanelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(exportlogPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(exportlogPanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(exportlogPanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(exportlogPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(exportlogPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(exportlogPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(exportlogPanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogPanelContent = lv_obj_create(exportlogPanelBody);
    lv_obj_set_width(exportlogPanelContent, 696);
    lv_obj_set_height(exportlogPanelContent, 456);
    lv_obj_set_align(exportlogPanelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(exportlogPanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogPanelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(exportlogPanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(exportlogPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(exportlogPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(exportlogPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(exportlogPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(exportlogPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogPanelTitle = lv_obj_create(exportlogPanelContent);
    lv_obj_set_width(exportlogPanelTitle, 665);
    lv_obj_set_height(exportlogPanelTitle, 65);
    lv_obj_set_x(exportlogPanelTitle, 10);
    lv_obj_set_y(exportlogPanelTitle, 0);
    lv_obj_clear_flag(exportlogPanelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogPanelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(exportlogPanelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(exportlogPanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(exportlogPanelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(exportlogPanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogPanelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(exportlogPanelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(exportlogPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(exportlogPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(exportlogPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(exportlogPanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char language = GetLanguage();
    exportlogLabelTitle = lv_label_create(exportlogPanelTitle);
    lv_obj_set_width(exportlogLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(exportlogLabelTitle, 28);
    lv_obj_set_x(exportlogLabelTitle, 15);
    lv_obj_set_y(exportlogLabelTitle, 0);
    lv_obj_set_align(exportlogLabelTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(exportlogLabelTitle, textExportTheLog[language]);
    lv_obj_set_style_text_color(exportlogLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(exportlogLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(exportlogLabelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonExport = lv_btn_create(exportlogPanelContent);
    lv_obj_set_width(buttonExport, 116);
    lv_obj_set_height(buttonExport, 60);
    lv_obj_align(buttonExport, LV_ALIGN_BOTTOM_RIGHT, -20, -15);
    lv_obj_add_flag(buttonExport, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonExport, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonExport, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonExport, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonExport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonExport, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonExport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonExport, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonExport, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonExport, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonExport, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelExport = lv_label_create(buttonExport);
    lv_obj_set_width(labelExport, lv_pct(100));
    lv_obj_set_height(labelExport, LV_SIZE_CONTENT);
    lv_obj_set_align(labelExport, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelExport, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelExport, textExport[language]);
    lv_obj_set_style_text_align(labelExport, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelExport, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogButtonBack = lv_btn_create(exportlogPanelContent);
    lv_obj_set_width(exportlogButtonBack, 116);
    lv_obj_set_height(exportlogButtonBack, 60);
    lv_obj_align_to(exportlogButtonBack, buttonExport, LV_ALIGN_OUT_LEFT_MID, -25, 0);
    lv_obj_add_flag(exportlogButtonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(exportlogButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(exportlogButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(exportlogButtonBack, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(exportlogButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(exportlogButtonBack, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(exportlogButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(exportlogButtonBack, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(exportlogButtonBack, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(exportlogButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(exportlogButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(exportlogButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(exportlogButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(exportlogButtonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(exportlogButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(exportlogButtonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogLabelBack = lv_label_create(exportlogButtonBack);
    lv_obj_set_width(exportlogLabelBack, lv_pct(100));
    lv_obj_set_height(exportlogLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(exportlogLabelBack, LV_ALIGN_CENTER);
    lv_label_set_long_mode(exportlogLabelBack, LV_LABEL_LONG_WRAP);
    lv_label_set_text(exportlogLabelBack, textBack[language]);
    lv_obj_set_style_text_align(exportlogLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(exportlogLabelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageStick = lv_img_create(exportlogPanelContent);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "udiskicon.png");
    lv_img_set_src(imageStick, text);
    lv_obj_set_width(imageStick, LV_SIZE_CONTENT);
    lv_obj_set_height(imageStick, LV_SIZE_CONTENT);
    lv_obj_align(imageStick, LV_ALIGN_TOP_MID, 0, 145);
    lv_obj_add_flag(imageStick, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageStick, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(imageStick, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelHint = lv_obj_create(exportlogPanelContent);
    lv_obj_set_width(panelHint, 636);
    lv_obj_set_height(panelHint, 280);
    lv_obj_align(panelHint, LV_ALIGN_TOP_MID, 0, 120);
    lv_obj_clear_flag(panelHint, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelHint, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelHint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    exportlogLabelHint = lv_label_create(panelHint);
    lv_obj_set_width(exportlogLabelHint, 556);
    lv_obj_set_height(exportlogLabelHint, LV_SIZE_CONTENT);
    lv_obj_set_align(exportlogLabelHint, LV_ALIGN_CENTER);
    lv_label_set_text(exportlogLabelHint, textPleaseExportTheLogWithA[language]);
    lv_obj_set_style_text_align(exportlogLabelHint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(exportlogLabelHint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(exportlogLabelHint, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(exportlogButtonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonExport, ui_event_buttonExport, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(exportlogImageHome, ui_event_imageHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(exportlogImageAxisMove, ui_event_imageAxisMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(exportlogImageFiles, ui_event_imageFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(exportlogImageSettings, ui_event_imageSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(exportlogImageService, ui_event_imageService, LV_EVENT_ALL, NULL);
}

static void ui_event_imageHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_PRINT_HOME);
    }
}

static void ui_event_imageAxisMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_AXIS_MOVE);
}

static void ui_event_imageFiles(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_FILE_MANAGE);
    }
}

static void ui_event_imageSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_SETTINGS);
    }
}

static void ui_event_imageService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_CUSTOMER_SERVICE);
    }
}

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ChangePage(PAGE_CUSTOMER_SERVICE);
}

void ui_event_msgbox(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
        lv_msgbox_close(exportlogMsgbox);
}

static void ui_event_buttonExport(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (!IsPrintIdle()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Exportlog.c:350", "can't upload log, because the print_state:%d ",
                     systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (!systemState.udisk) {
            ShowMsgbox(textOopsUSBDriveNotDetected[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        startExportLogToLocal = 1;
        SetPrinterItem(UI_SET_USER_EXPORT_LOG, 1, "1");
    }
}

void ExportlogCloseMsgbox(int button)
{
    (void)button;
    lv_msgbox_close(exportlogMsgbox);
}

void ExportlogShowState(int state, int percent)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Exportlog.c:371", "refresh the exprot log ,state is %d, process: %d.",
             state, percent);
    if (!startExportLogToLocal)
        return;
    if (state != 4)
        ShowLogCompressed(100);
    switch (state) {
    case 0: {
        char text[100];
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "%s : %d%%", textExportingTheLog[GetLanguage()], percent);
        ShowMsgbox(text, NULL, 0, lv_scr_act());
        break;
    }
    case 1:
        ShowMsgbox(textLogsExportSucceeded[GetLanguage()], NULL, 2000, lv_scr_act());
        startExportLogToLocal = 0;
        break;
    case 2:
        ShowMsgbox(textExportFailed_1[GetLanguage()], NULL, 2000, lv_scr_act());
        startExportLogToLocal = 0;
        break;
    case 3:
        ShowMsgbox(textOopsUSBDriveNotDetected[GetLanguage()], NULL, 2000, lv_scr_act());
        break;
    case 4:
        if (percent <= 0 && percent > 99) {
            char text[100];
            memset(text, 0, sizeof(text));
            snprintf(text, sizeof(text), "%s : %d%%", textCompressing[GetLanguage()], percent);
            if (percent == 100)
                ShowMsgbox(text, NULL, 2000, lv_scr_act());
            else
                ShowMsgbox(text, NULL, 0, lv_scr_act());
        } else {
            ShowMsgbox(textCompressing[GetLanguage()], NULL, 0, lv_scr_act());
        }
        break;
    default:
        break;
    }
}

void ExportlogShowLanguage(void)
{
    unsigned char language = GetLanguage();
    lv_label_set_text(exportlogLabelTitle, textExportTheLog[language]);
    if (exportlogLabelBack != NULL)
        lv_label_set_text(exportlogLabelBack, textBack[language]);
    if (labelExport != NULL) {
        lv_label_set_text(labelExport, textExport[language]);
        FitLabel(labelExport, lv_font25.font, 0, 0, 300, 0);
        lv_obj_update_layout(buttonExport);
        FitButton(buttonExport, labelExport, 5, 0, 116, 60);
        lv_obj_align_to(exportlogButtonBack, buttonExport, LV_ALIGN_OUT_LEFT_MID, -25, 0);
    }
    if (exportlogLabelHint != NULL)
        lv_label_set_text(exportlogLabelHint, textPleaseExportTheLogWithA[language]);
}
