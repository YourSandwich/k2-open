/* Factory reset, by kind of data: logs, videos, print files, records. It erases: the last question asks once more, and filament in the extruder stops it.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_ResetMachine.c (0xcdf60-0xd0b68), 1:1 reference. GPLv3. */
#include "ui_Screen_ResetMachine.h"

#include <stdio.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_screen_multi_color_box.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_Screen_ResetMachine;
lv_obj_t *resetMachineImageHome;
lv_obj_t *resetMachinePanelContent;
lv_obj_t *checkboxVideos;
lv_obj_t *buttonReset;
lv_obj_t *resetMachinePanelBody;
lv_obj_t *checkboxLogs;
lv_obj_t *resetMachineImageService;
lv_obj_t *checkboxRecords;
lv_obj_t *resetMachinePanelTitle;
lv_obj_t *resetMachineImageFiles;
lv_obj_t *checkboxFiles;
lv_obj_t *resetMachineButtonBack;
lv_obj_t *resetMachineLabelBack;
lv_obj_t *resetMachinePanelNavigation;
lv_obj_t *resetMachineLabelTitle;
lv_obj_t *labelReset;
lv_obj_t *resetMachineImageAxisMove;
lv_obj_t *resetMachineImageSettings;
lv_obj_t *labelOptions;

static void ui_event_Screen_ResetMachine(lv_event_t *e);
static void ui_event_imageHome(lv_event_t *e);
static void ui_event_imageAxisMove(lv_event_t *e);
static void ui_event_imageFiles(lv_event_t *e);
static void ui_event_imageSettings(lv_event_t *e);
static void ui_event_imageService(lv_event_t *e);
static void ui_event_buttonBack(lv_event_t *e);
static void ui_event_buttonReset(lv_event_t *e);
static void ResetMachineConfirm(void);
static void ResetMachineCancel(void);

void ui_Screen_ResetMachine_screen_init(void)
{
    ui_Screen_ResetMachine = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_ResetMachine, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    resetMachinePanelNavigation = lv_obj_create(ui_Screen_ResetMachine);
    lv_obj_set_width(resetMachinePanelNavigation, 80);
    lv_obj_set_height(resetMachinePanelNavigation, 480);
    lv_obj_clear_flag(resetMachinePanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachinePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(resetMachinePanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(resetMachinePanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(resetMachinePanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(resetMachinePanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachinePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(resetMachinePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(resetMachinePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(resetMachinePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(resetMachinePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineImageHome = lv_img_create(resetMachinePanelNavigation);
    lv_img_set_src(resetMachineImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(resetMachineImageHome, 80);
    lv_obj_set_height(resetMachineImageHome, 96);
    lv_obj_add_flag(resetMachineImageHome, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(resetMachineImageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(resetMachineImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachineImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineImageAxisMove = lv_img_create(resetMachinePanelNavigation);
    lv_img_set_src(resetMachineImageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(resetMachineImageAxisMove, 80);
    lv_obj_set_height(resetMachineImageAxisMove, 96);
    lv_obj_set_x(resetMachineImageAxisMove, 0);
    lv_obj_set_y(resetMachineImageAxisMove, 96);
    lv_obj_add_flag(resetMachineImageAxisMove, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(resetMachineImageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(resetMachineImageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachineImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachineImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineImageFiles = lv_img_create(resetMachinePanelNavigation);
    lv_img_set_src(resetMachineImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(resetMachineImageFiles, 80);
    lv_obj_set_height(resetMachineImageFiles, 96);
    lv_obj_set_x(resetMachineImageFiles, 0);
    lv_obj_set_y(resetMachineImageFiles, 192);
    lv_obj_add_flag(resetMachineImageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(resetMachineImageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(resetMachineImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachineImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachineImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineImageSettings = lv_img_create(resetMachinePanelNavigation);
    lv_img_set_src(resetMachineImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(resetMachineImageSettings, 80);
    lv_obj_set_height(resetMachineImageSettings, 96);
    lv_obj_set_x(resetMachineImageSettings, 0);
    lv_obj_set_y(resetMachineImageSettings, 288);
    lv_obj_add_flag(resetMachineImageSettings, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(resetMachineImageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(resetMachineImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachineImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachineImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineImageService = lv_img_create(resetMachinePanelNavigation);
    lv_img_set_src(resetMachineImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(resetMachineImageService, 80);
    lv_obj_set_height(resetMachineImageService, 96);
    lv_obj_set_x(resetMachineImageService, 0);
    lv_obj_set_y(resetMachineImageService, 384);
    lv_obj_add_flag(resetMachineImageService, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_add_flag(resetMachineImageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(resetMachineImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachineImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachineImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachinePanelBody = lv_obj_create(ui_Screen_ResetMachine);
    lv_obj_set_width(resetMachinePanelBody, 720);
    lv_obj_set_height(resetMachinePanelBody, 480);
    lv_obj_set_x(resetMachinePanelBody, 80);
    lv_obj_set_y(resetMachinePanelBody, 0);
    lv_obj_clear_flag(resetMachinePanelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachinePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(resetMachinePanelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(resetMachinePanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(resetMachinePanelBody, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(resetMachinePanelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachinePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(resetMachinePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(resetMachinePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(resetMachinePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(resetMachinePanelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachinePanelContent = lv_obj_create(resetMachinePanelBody);
    lv_obj_set_width(resetMachinePanelContent, 696);
    lv_obj_set_height(resetMachinePanelContent, 456);
    lv_obj_set_x(resetMachinePanelContent, 0);
    lv_obj_set_y(resetMachinePanelContent, -1);
    lv_obj_set_align(resetMachinePanelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(resetMachinePanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachinePanelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(resetMachinePanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(resetMachinePanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachinePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(resetMachinePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(resetMachinePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(resetMachinePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(resetMachinePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachinePanelTitle = lv_obj_create(resetMachinePanelContent);
    lv_obj_set_width(resetMachinePanelTitle, 676);
    lv_obj_set_height(resetMachinePanelTitle, 65);
    lv_obj_set_x(resetMachinePanelTitle, 10);
    lv_obj_set_y(resetMachinePanelTitle, 0);
    lv_obj_clear_flag(resetMachinePanelTitle, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachinePanelTitle, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(resetMachinePanelTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(resetMachinePanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(resetMachinePanelTitle, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(resetMachinePanelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachinePanelTitle, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(resetMachinePanelTitle, LV_BORDER_SIDE_BOTTOM, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(resetMachinePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(resetMachinePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(resetMachinePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(resetMachinePanelTitle, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineLabelTitle = lv_label_create(resetMachinePanelTitle);
    lv_obj_set_width(resetMachineLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(resetMachineLabelTitle, 24);
    lv_obj_set_x(resetMachineLabelTitle, 15);
    lv_obj_set_y(resetMachineLabelTitle, 0);
    lv_obj_set_align(resetMachineLabelTitle, LV_ALIGN_LEFT_MID);
    lv_label_set_text(resetMachineLabelTitle, textFactoryReset[language]);
    lv_obj_set_style_text_color(resetMachineLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(resetMachineLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(resetMachineLabelTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOptions = lv_label_create(resetMachinePanelContent);
    lv_obj_set_width(labelOptions, 500);
    lv_obj_set_height(labelOptions, 28);
    lv_obj_set_x(labelOptions, 29);
    lv_obj_set_y(labelOptions, 90);
    lv_label_set_text(labelOptions, textErasureOptions[language]);
    lv_obj_set_style_text_color(labelOptions, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOptions, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOptions, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    checkboxLogs = lv_checkbox_create(resetMachinePanelContent);
    lv_checkbox_set_text(checkboxLogs, textLogs[language]);
    lv_obj_set_width(checkboxLogs, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxLogs, 33);
    lv_obj_align_to(checkboxLogs, labelOptions, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 17);
    lv_obj_add_flag(checkboxLogs, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxLogs, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxLogs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxLogs, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxLogs, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxLogs, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxLogs, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxLogs, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxLogs, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxLogs, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxLogs, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxLogs, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxLogs, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxLogs, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    checkboxVideos = lv_checkbox_create(resetMachinePanelContent);
    lv_checkbox_set_text(checkboxVideos, textTimeLapseVideos[language]);
    lv_obj_set_width(checkboxVideos, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxVideos, 33);
    lv_obj_set_x(checkboxVideos, 29);
    lv_obj_set_y(checkboxVideos, 205);
    lv_obj_align_to(checkboxVideos, checkboxLogs, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
    lv_obj_add_flag(checkboxVideos, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxVideos, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxVideos, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxVideos, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxVideos, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxVideos, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxVideos, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxVideos, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxVideos, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxVideos, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxVideos, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxVideos, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxVideos, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxVideos, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    checkboxFiles = lv_checkbox_create(resetMachinePanelContent);
    lv_checkbox_set_text(checkboxFiles, textGCodeFiles[language]);
    lv_obj_set_width(checkboxFiles, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxFiles, 33);
    lv_obj_set_x(checkboxFiles, 423);
    lv_obj_set_y(checkboxFiles, 148);
    lv_obj_align_to(checkboxFiles, checkboxVideos, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
    lv_obj_add_flag(checkboxFiles, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxFiles, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxFiles, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxFiles, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxFiles, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxFiles, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxFiles, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxFiles, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxFiles, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxFiles, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxFiles, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxFiles, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxFiles, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxFiles, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    checkboxRecords = lv_checkbox_create(resetMachinePanelContent);
    lv_checkbox_set_text(checkboxRecords, textPrintRecords[language]);
    lv_obj_set_width(checkboxRecords, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxRecords, 33);
    lv_obj_set_x(checkboxRecords, 423);
    lv_obj_set_y(checkboxRecords, 205);
    lv_obj_align_to(checkboxRecords, checkboxFiles, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
    lv_obj_add_flag(checkboxRecords, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxRecords, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxRecords, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxRecords, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxRecords, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxRecords, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxRecords, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxRecords, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkboxRecords, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxRecords, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxRecords, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxRecords, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkboxRecords, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxRecords, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    buttonReset = lv_btn_create(resetMachinePanelContent);
    lv_obj_set_width(buttonReset, 116);
    lv_obj_set_height(buttonReset, 60);
    lv_obj_align(buttonReset, LV_ALIGN_BOTTOM_RIGHT, -20, -15);
    lv_obj_add_flag(buttonReset, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonReset, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonReset, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonReset, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonReset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonReset, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonReset, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonReset, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonReset, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonReset, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelReset = lv_label_create(buttonReset);
    lv_obj_set_width(labelReset, LV_SIZE_CONTENT);
    lv_obj_set_height(labelReset, LV_SIZE_CONTENT);
    lv_obj_set_align(labelReset, LV_ALIGN_CENTER);
    lv_label_set_text(labelReset, textReset_1[language]);
    lv_obj_set_style_text_font(labelReset, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineButtonBack = lv_btn_create(resetMachinePanelContent);
    lv_obj_set_width(resetMachineButtonBack, 116);
    lv_obj_set_height(resetMachineButtonBack, 60);
    lv_obj_align_to(resetMachineButtonBack, buttonReset, LV_ALIGN_OUT_LEFT_MID, -25, 0);
    lv_obj_add_flag(resetMachineButtonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(resetMachineButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(resetMachineButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(resetMachineButtonBack, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(resetMachineButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(resetMachineButtonBack, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(resetMachineButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(resetMachineButtonBack, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(resetMachineButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(resetMachineButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(resetMachineButtonBack, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(resetMachineButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(resetMachineButtonBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(resetMachineButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(resetMachineButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(resetMachineButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(resetMachineButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    resetMachineLabelBack = lv_label_create(resetMachineButtonBack);
    lv_obj_set_width(resetMachineLabelBack, lv_pct(100));
    lv_obj_set_height(resetMachineLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_align(resetMachineLabelBack, LV_ALIGN_CENTER);
    lv_label_set_text(resetMachineLabelBack, textBack[language]);
    lv_obj_set_style_text_font(resetMachineLabelBack, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(resetMachineLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(resetMachineButtonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonReset, ui_event_buttonReset, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(resetMachineImageHome, ui_event_imageHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(resetMachineImageAxisMove, ui_event_imageAxisMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(resetMachineImageFiles, ui_event_imageFiles, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(resetMachineImageSettings, ui_event_imageSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(resetMachineImageService, ui_event_imageService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_Screen_ResetMachine, ui_event_Screen_ResetMachine, LV_EVENT_ALL, NULL);
}

static void ui_event_Screen_ResetMachine(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ResetMachine.c:353", "load the resetmachine page");
        if (lv_obj_get_state(checkboxLogs) == LV_STATE_DEFAULT)
            lv_obj_add_state(checkboxLogs, LV_STATE_CHECKED);
        if (lv_obj_get_state(checkboxVideos) == LV_STATE_DEFAULT)
            lv_obj_add_state(checkboxVideos, LV_STATE_CHECKED);
        if (lv_obj_get_state(checkboxFiles) == LV_STATE_DEFAULT)
            lv_obj_add_state(checkboxFiles, LV_STATE_CHECKED);
        if (lv_obj_get_state(checkboxRecords) == LV_STATE_DEFAULT)
            lv_obj_add_state(checkboxRecords, LV_STATE_CHECKED);
        if (deviceModel == 1017) {
            lv_obj_add_flag(checkboxVideos, LV_OBJ_FLAG_HIDDEN);
            lv_obj_align_to(checkboxFiles, checkboxLogs, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
            lv_obj_align_to(checkboxRecords, checkboxFiles, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 30);
        }
    }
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
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_SETTINGS);
    }
}

static int ResetMachineHasSerialNumber(void)
{
    char ret = 0;
    struct json_object *info = json_object_from_file(FileManagerGetMachineProductionInfoPath());
    if (info != NULL) {
        struct json_object *productionSn = json_object_object_get(info, "productionSn");
        if (productionSn != NULL && json_object_get_string_len(productionSn) > 10)
            ret = 1;
    }
    if (info != NULL)
        json_object_put(info);
    return ret;
}

static void ResetMachineConfirm(void)
{
    PlayTouchTone(1);
    int options[4] = {0};
    options[0] = (lv_obj_get_state(checkboxLogs) & LV_STATE_CHECKED) != 0;
    options[1] = (lv_obj_get_state(checkboxVideos) & LV_STATE_CHECKED) != 0;
    options[2] = (lv_obj_get_state(checkboxFiles) & LV_STATE_CHECKED) != 0;
    options[3] = (lv_obj_get_state(checkboxRecords) & LV_STATE_CHECKED) != 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_ResetMachine.c:450", "reset options is %d%d%d%d.", options[0], options[1],
             options[2], options[3]);
    char text[6] = {0};
    snprintf(text, sizeof(text), "6%d%d%d%d", options[0], options[1], options[2], options[3]);
    SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, sizeof(text), text);
    SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 2, "91");
    CloseSelftestMsgbox();
    ShowMsgbox(textResettingToFactorySettingsDoNot[GetLanguage()], &ui_img_ResetMachine_30x30, 20000, lv_scr_act());
    SetMsgboxPictureColor(lv_color_hex(0x17CC5F));
}

static void ResetMachineCancel(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void ui_event_buttonReset(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (ColorBoxIsBusy()) {
            ShowMsgbox(textPreloadingOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (GetDeviceState().materialDetector[0] == 0) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_ResetMachine.c:482",
                     "There is material available, prompt to return the material， %d",
                     GetDeviceState().materialDetector[0]);
            ShowMsgbox(textFilamentDetectedInExtruderPleaseUnload_2[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
        unsigned char language = GetLanguage();
        MsgboxAction actions[2] = {ResetMachineCancel, ResetMachineConfirm};
        if (ResetMachineHasSerialNumber() != 0) {
            ShowSelftestMsgbox(textTips[language], textAreYouSureToFactoryReset[language], textCancel_2[language],
                               textOK_2[language], actions);
            return;
        }
        char text[100] = {0};
        snprintf(text, sizeof(text), "%s", textAreYouSureToFactoryReset[language]);
        ShowSelftestMsgbox(textTips[language], text, textCancel_2[language], textOK_2[language], actions);
    }
}

void ResetMachineShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (resetMachineLabelTitle != NULL)
        lv_label_set_text(resetMachineLabelTitle, textFactoryReset[language]);
    if (labelOptions != NULL)
        lv_label_set_text(labelOptions, textErasureOptions[language]);
    if (checkboxLogs != NULL)
        lv_checkbox_set_text(checkboxLogs, textLogs[language]);
    if (checkboxVideos != NULL)
        lv_checkbox_set_text(checkboxVideos, textTimeLapseVideos[language]);
    char text[30] __attribute__((unused)) = {0};
    if (checkboxFiles != NULL)
        lv_checkbox_set_text(checkboxFiles, textGCodeFiles[language]);
    if (checkboxRecords != NULL)
        lv_checkbox_set_text(checkboxRecords, textPrintRecords[language]);
    if (labelReset != NULL) {
        lv_label_set_text(labelReset, textReset_1[language]);
        FitLabel(labelReset, lv_font24.font, 0, 0, 240, 0);
        lv_obj_update_layout(buttonReset);
        FitButton(buttonReset, labelReset, 10, 0, 116, 60);
        lv_obj_align_to(resetMachineButtonBack, buttonReset, LV_ALIGN_OUT_LEFT_MID, -25, 0);
    }
    if (resetMachineLabelBack != NULL)
        lv_label_set_text(resetMachineLabelBack, textBack[language]);
}
