/* k1_horizontal_ui/ui_Screen_ExcludeObject.c of display-server 1.1.8.0 (0x74b48-0x79910). GPLv3. Skips objects of a running print. */
#include "ui_Screen_ExcludeObject.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "multiColor.h"
#include "mystyle.h"
#include "return_nothing.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

/* What an object of the print is; nobody sets ITEM_PRINTING. */
enum { ITEM_NORMAL = 1, ITEM_EXCLUDED, ITEM_PRINTING, ITEM_SELECTED };

typedef struct ExcludeItem {
    lv_point_t *points;
    int centerX; /* on the canvas */
    int centerY;
    int state;
    int index;
    int pointCount;
    char name[64];
} ExcludeItem;

typedef struct ObjectState {
    int count;
    int current;
} ObjectState;

lv_obj_t *ui_Screen_ExcludeObject;
static int excludedCount = -1;
static bool isOutdated = true;
static ObjectState objects;
static ExcludeItem *items;
static char canvasBuffer[1440000];
lv_draw_rect_dsc_t styleNormal;
lv_obj_t *excludeObjectPanelLine;
lv_obj_t *excludeObjectLabelHint;
lv_obj_t *excludeObjectImageService;
lv_obj_t *listObjects;
lv_obj_t *excludeObjectPanelNavigation;
lv_obj_t *excludeObjectButtonBack;
lv_obj_t *excludeObjectLabelTitle;
lv_obj_t *panelButtons;
lv_obj_t *panelPage;
lv_obj_t *canvasObjects;
lv_draw_rect_dsc_t styleExcluded;
lv_obj_t *panelLayers;
lv_obj_t *excludeObjectImageMove;
lv_obj_t *labelExclude;
lv_draw_rect_dsc_t styleCurrent;
lv_obj_t *panelBed;
lv_obj_t *excludeObjectLabelBack;
lv_obj_t *excludeObjectImageHome;
lv_obj_t *labelSelected;
lv_obj_t *imageLayers;
lv_obj_t *labelLayers;
lv_draw_line_dsc_t excludeObjectStyleLine;
lv_obj_t *excludeObjectImageSettings;
lv_draw_img_dsc_t excludeObjectStyleImage;
lv_obj_t *buttonExclude;
lv_obj_t *excludeObjectImageFiles;
lv_obj_t *excludeObjectPanelContent;
lv_draw_rect_dsc_t styleSelected;

static void ui_event_buttonObject(lv_event_t *e);
static void ui_event_rowObject(lv_event_t *e);
static void ui_event_buttonExclude(lv_event_t *e);
static void ui_event_navigation(lv_event_t *e);
static void ui_event_Screen_ExcludeObject(lv_event_t *e);
static bool IsExcludePageShown(void);
static void EnableExclude(unsigned char on);
static void DrawObject(const lv_point_t *points, int count, lv_draw_rect_dsc_t *style, int state, unsigned short index);
static void ShowSelectedCount(unsigned short count);
static unsigned short CountSelected(void);
static void ExcludeDeclined(void);
static void ExcludeAccepted(void);

static lv_obj_t *CreateObjectRow(lv_obj_t *parent, const char *name, int index)
{
    (void)index;
    if (parent == NULL || name == NULL) {
        return NULL;
    }
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL) {
        return NULL;
    }
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_height(panel, 40);
    lv_obj_set_width(panel, lv_pct(100));
    lv_obj_t *label = lv_label_create(panel);
    if (label != NULL) {
        lv_obj_set_width(label, 227);
        lv_obj_set_height(label, 24);
        lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(label, lv_color_hex(0x75767B), LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_text_color(label, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_CHECKED);
        lv_obj_set_style_text_font(label, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
        lv_label_set_text(label, name);
    }
    lv_obj_t *checkbox = lv_checkbox_create(panel);
    if (checkbox != NULL) {
        lv_checkbox_set_text(checkbox, "");
        lv_obj_set_width(checkbox, 30);
        lv_obj_set_height(checkbox, 30);
        lv_obj_set_align(checkbox, LV_ALIGN_RIGHT_MID);
        lv_obj_set_x(checkbox, 0);
        lv_obj_add_flag(checkbox, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(checkbox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(checkbox, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(checkbox, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(checkbox, lv_color_hex(0x83868B), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(checkbox, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_radius(checkbox, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_radius(checkbox, 0, LV_PART_INDICATOR | LV_STATE_DISABLED);
        lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DISABLED);
        lv_obj_set_style_bg_opa(checkbox, 0, LV_PART_INDICATOR | LV_STATE_DISABLED);
        lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DISABLED);
        lv_obj_set_style_bg_img_src(checkbox, &ui_img_ExcludeObject_17x17, LV_PART_INDICATOR | LV_STATE_DISABLED);
        lv_obj_set_style_border_width(checkbox, 0, LV_PART_INDICATOR | LV_STATE_DISABLED);
        lv_obj_add_flag(checkbox, LV_OBJ_FLAG_EVENT_BUBBLE | LV_OBJ_FLAG_GESTURE_BUBBLE);
        lv_obj_add_flag(checkbox, LV_OBJ_FLAG_CLICKABLE);
    }
    if (checkbox == NULL || label == NULL) {
        lv_obj_del(panel);
        panel = NULL;
    }
    return panel;
}

static void SetRowState(lv_obj_t *row, int state)
{
    if (row == NULL || lv_obj_get_child_cnt(row) <= 1) {
        return;
    }
    lv_obj_t *label = lv_obj_get_child(row, 0);
    lv_obj_t *checkbox = lv_obj_get_child(row, 1);
    if (label == NULL || checkbox == NULL) {
        return;
    }
    switch (state) {
    case ITEM_EXCLUDED:
        lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_state(checkbox, LV_STATE_CHECKED);
        lv_obj_add_state(checkbox, LV_STATE_DISABLED);
        lv_obj_clear_state(label, LV_STATE_CHECKED);
        lv_obj_add_state(label, LV_STATE_DISABLED);
        break;
    case ITEM_SELECTED:
        lv_obj_clear_state(checkbox, LV_STATE_DEFAULT);
        lv_obj_add_state(checkbox, LV_STATE_CHECKED);
        lv_obj_clear_state(label, LV_STATE_DEFAULT);
        lv_obj_add_state(label, LV_STATE_CHECKED);
        break;
    default:
        lv_obj_clear_state(checkbox, LV_STATE_CHECKED);
        lv_obj_add_state(checkbox, LV_STATE_DEFAULT);
        lv_obj_clear_state(label, LV_STATE_CHECKED);
        lv_obj_add_state(label, LV_STATE_DEFAULT);
        break;
    }
}

void ui_Screen_ExcludeObject_screen_init(void)
{
    ui_Screen_ExcludeObject = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_ExcludeObject, LV_OBJ_FLAG_SCROLLABLE);
    excludeObjectPanelNavigation = lv_obj_create(ui_Screen_ExcludeObject);
    lv_obj_set_width(excludeObjectPanelNavigation, 80);
    lv_obj_set_height(excludeObjectPanelNavigation, 480);
    lv_obj_clear_flag(excludeObjectPanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(excludeObjectPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(excludeObjectPanelNavigation, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(excludeObjectPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(excludeObjectPanelNavigation, lv_color_hex(0x000000),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(excludeObjectPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(excludeObjectPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(excludeObjectPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    excludeObjectImageHome = lv_img_create(excludeObjectPanelNavigation);
    lv_img_set_src(excludeObjectImageHome, &ui_img_shared_80x96_4);
    lv_obj_set_width(excludeObjectImageHome, 80);
    lv_obj_set_height(excludeObjectImageHome, 96);
    lv_obj_add_flag(excludeObjectImageHome, LV_OBJ_FLAG_CLICKABLE);
    excludeObjectImageMove = lv_img_create(excludeObjectPanelNavigation);
    lv_img_set_src(excludeObjectImageMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(excludeObjectImageMove, 80);
    lv_obj_set_height(excludeObjectImageMove, 96);
    lv_obj_set_x(excludeObjectImageMove, 0);
    lv_obj_set_y(excludeObjectImageMove, 96);
    lv_obj_add_flag(excludeObjectImageMove, LV_OBJ_FLAG_CLICKABLE);
    excludeObjectImageFiles = lv_img_create(excludeObjectPanelNavigation);
    lv_img_set_src(excludeObjectImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(excludeObjectImageFiles, 80);
    lv_obj_set_height(excludeObjectImageFiles, 96);
    lv_obj_set_x(excludeObjectImageFiles, 0);
    lv_obj_set_y(excludeObjectImageFiles, 192);
    lv_obj_add_flag(excludeObjectImageFiles, LV_OBJ_FLAG_CLICKABLE);
    excludeObjectImageSettings = lv_img_create(excludeObjectPanelNavigation);
    lv_img_set_src(excludeObjectImageSettings, &ui_img_shared_80x96_9);
    lv_obj_set_width(excludeObjectImageSettings, 80);
    lv_obj_set_height(excludeObjectImageSettings, 96);
    lv_obj_set_x(excludeObjectImageSettings, 0);
    lv_obj_set_y(excludeObjectImageSettings, 288);
    lv_obj_add_flag(excludeObjectImageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(excludeObjectImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    excludeObjectImageService = lv_img_create(excludeObjectPanelNavigation);
    lv_img_set_src(excludeObjectImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(excludeObjectImageService, 80);
    lv_obj_set_height(excludeObjectImageService, 96);
    lv_obj_set_x(excludeObjectImageService, 0);
    lv_obj_set_y(excludeObjectImageService, 384);
    lv_obj_add_flag(excludeObjectImageService, LV_OBJ_FLAG_CLICKABLE);
    panelPage = lv_obj_create(ui_Screen_ExcludeObject);
    lv_obj_set_width(panelPage, 720);
    lv_obj_set_height(panelPage, 480);
    lv_obj_align(panelPage, LV_ALIGN_TOP_LEFT, 80, 0);
    lv_obj_clear_flag(panelPage, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPage, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPage, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    excludeObjectPanelContent = lv_obj_create(panelPage);
    lv_obj_set_width(excludeObjectPanelContent, 696);
    lv_obj_set_height(excludeObjectPanelContent, 456);
    lv_obj_center(excludeObjectPanelContent);
    lv_obj_clear_flag(excludeObjectPanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(excludeObjectPanelContent, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(excludeObjectPanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(excludeObjectPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(excludeObjectPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(excludeObjectPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    excludeObjectLabelTitle = lv_label_create(excludeObjectPanelContent);
    lv_obj_set_width(excludeObjectLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(excludeObjectLabelTitle, LV_SIZE_CONTENT);
    lv_obj_align(excludeObjectLabelTitle, LV_ALIGN_TOP_LEFT, 26, 26);
    lv_label_set_text(excludeObjectLabelTitle, textExcludeObjects[GetLanguage()]);
    lv_obj_set_style_text_color(excludeObjectLabelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(excludeObjectLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(excludeObjectLabelTitle, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    excludeObjectPanelLine = lv_obj_create(excludeObjectPanelContent);
    lv_obj_set_width(excludeObjectPanelLine, 660);
    lv_obj_set_height(excludeObjectPanelLine, 1);
    lv_obj_align(excludeObjectPanelLine, LV_ALIGN_TOP_LEFT, 18, 67);
    lv_obj_set_style_radius(excludeObjectPanelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(excludeObjectPanelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(excludeObjectPanelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(excludeObjectPanelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBed = lv_obj_create(excludeObjectPanelContent);
    lv_obj_set_width(panelBed, 366);
    lv_obj_set_height(panelBed, 357);
    lv_obj_align(panelBed, LV_ALIGN_TOP_LEFT, 26, 80);
    lv_obj_clear_flag(panelBed, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBed, lv_color_hex(0x505156), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBed, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    int width = 300;
    int height = 300;
    canvasObjects = lv_canvas_create(panelBed);
    lv_canvas_set_buffer(canvasObjects, canvasBuffer, 300, 300, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(canvasObjects, LV_ALIGN_TOP_MID, 0, 12);
    lv_canvas_fill_bg(canvasObjects, lv_color_hex(0x505156), 255);
    panelButtons = lv_obj_create(panelBed);
    lv_obj_set_width(panelButtons, width);
    lv_obj_set_height(panelButtons, height);
    lv_obj_align(panelButtons, LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_clear_flag(panelButtons, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelButtons, lv_color_hex(0x505156), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *panelSelected = lv_obj_create(panelBed);
    lv_obj_set_width(panelSelected, lv_pct(100));
    lv_obj_set_height(panelSelected, 32);
    lv_obj_align(panelSelected, LV_ALIGN_BOTTOM_LEFT, 0, 0);
    lv_obj_clear_flag(panelSelected, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelSelected, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSelected, lv_color_hex(0x83858B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSelected, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSelected, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSelected, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSelected = lv_label_create(panelSelected);
    lv_obj_set_width(labelSelected, lv_pct(100));
    lv_obj_set_height(labelSelected, 25);
    lv_obj_align(labelSelected, LV_ALIGN_LEFT_MID, 8, 2);
    lv_label_set_text(labelSelected, "");
    lv_label_set_recolor(labelSelected, 1);
    lv_obj_set_style_text_color(labelSelected, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSelected, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    listObjects = lv_obj_create(excludeObjectPanelContent);
    lv_obj_set_width(listObjects, 275);
    lv_obj_set_height(listObjects, 260);
    lv_obj_set_style_radius(listObjects, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(listObjects, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(listObjects, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(listObjects, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(listObjects, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(listObjects, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(listObjects, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(listObjects, LV_ALIGN_TOP_RIGHT, -17, 90);
    lv_obj_add_flag(listObjects, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_row(listObjects, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(listObjects, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(listObjects, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_scrollbar_mode(listObjects, LV_SCROLLBAR_MODE_OFF);
    excludeObjectLabelHint = lv_label_create(excludeObjectPanelContent);
    lv_obj_set_width(excludeObjectLabelHint, 300);
    lv_obj_set_height(excludeObjectLabelHint, LV_SIZE_CONTENT);
    lv_obj_align(excludeObjectLabelHint, LV_ALIGN_TOP_LEFT, 386, 85);
    lv_label_set_text(excludeObjectLabelHint, textAfterSelectingTapExcludeToStop[GetLanguage()]);
    lv_obj_set_style_text_color(excludeObjectLabelHint, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(excludeObjectLabelHint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(excludeObjectLabelHint, LV_OBJ_FLAG_HIDDEN);
    panelLayers = lv_obj_create(excludeObjectPanelContent);
    lv_obj_set_width(panelLayers, 270);
    lv_obj_set_height(panelLayers, 100);
    lv_obj_align(panelLayers, LV_ALIGN_TOP_LEFT, 412, 85);
    lv_obj_clear_flag(panelLayers, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLayers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelLayers, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelLayers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLayers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelLayers, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelLayers, LV_OBJ_FLAG_HIDDEN);
    imageLayers = lv_img_create(panelLayers);
    lv_obj_set_width(imageLayers, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLayers, LV_SIZE_CONTENT);
    lv_obj_align(imageLayers, LV_ALIGN_TOP_LEFT, 0, 0);
    char picture[256] = {0};
    snprintf(picture, sizeof(picture), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "layers.png");
    lv_img_set_src(imageLayers, picture);
    labelLayers = lv_label_create(panelLayers);
    lv_obj_set_width(labelLayers, 270);
    lv_obj_set_height(labelLayers, LV_SIZE_CONTENT);
    lv_obj_align_to(labelLayers, imageLayers, LV_ALIGN_OUT_RIGHT_MID, 10, -10);
    lv_label_set_text(labelLayers, "");
    lv_obj_set_style_text_color(labelLayers, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLayers, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    excludeObjectButtonBack = lv_btn_create(excludeObjectPanelContent);
    lv_obj_set_width(excludeObjectButtonBack, 116);
    lv_obj_set_height(excludeObjectButtonBack, 60);
    lv_obj_set_x(excludeObjectButtonBack, 406);
    lv_obj_set_y(excludeObjectButtonBack, 381);
    lv_obj_clear_flag(excludeObjectButtonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(excludeObjectButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(excludeObjectButtonBack, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(excludeObjectButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(excludeObjectButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(excludeObjectButtonBack, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(excludeObjectButtonBack, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(excludeObjectButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(excludeObjectButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(excludeObjectButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(excludeObjectButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    excludeObjectLabelBack = lv_label_create(excludeObjectButtonBack);
    lv_obj_set_width(excludeObjectLabelBack, LV_SIZE_CONTENT);
    lv_obj_set_height(excludeObjectLabelBack, 30);
    lv_obj_set_align(excludeObjectLabelBack, LV_ALIGN_CENTER);
    lv_label_set_text(excludeObjectLabelBack, textBack[GetLanguage()]);
    lv_obj_set_style_text_align(excludeObjectLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(excludeObjectLabelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonExclude = lv_btn_create(excludeObjectPanelContent);
    lv_obj_set_width(buttonExclude, 146);
    lv_obj_set_height(buttonExclude, 60);
    lv_obj_align(buttonExclude, LV_ALIGN_TOP_RIGHT, -14, 381);
    lv_obj_clear_flag(buttonExclude, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonExclude, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonExclude, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonExclude, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonExclude, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonExclude, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelExclude = lv_label_create(buttonExclude);
    lv_obj_set_width(labelExclude, LV_SIZE_CONTENT);
    lv_obj_set_height(labelExclude, 30);
    lv_obj_set_align(labelExclude, LV_ALIGN_CENTER);
    lv_label_set_text(labelExclude, textExclude[GetLanguage()]);
    lv_obj_set_style_text_align(labelExclude, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelExclude, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(excludeObjectButtonBack, buttonExclude, LV_ALIGN_OUT_LEFT_MID, -14, 0);
    lv_obj_add_event_cb(buttonExclude, ui_event_buttonExclude, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(excludeObjectButtonBack, ui_event_buttonExclude, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(excludeObjectImageMove, ui_event_navigation, LV_EVENT_ALL, (void *)1);
    lv_obj_add_event_cb(excludeObjectImageFiles, ui_event_navigation, LV_EVENT_ALL, (void *)2);
    lv_obj_add_event_cb(excludeObjectImageSettings, ui_event_navigation, LV_EVENT_ALL, (void *)3);
    lv_obj_add_event_cb(excludeObjectImageService, ui_event_navigation, LV_EVENT_ALL, (void *)4);
    lv_obj_add_event_cb(ui_Screen_ExcludeObject, ui_event_Screen_ExcludeObject, LV_EVENT_ALL, NULL);
    lv_draw_line_dsc_init(&excludeObjectStyleLine);
    excludeObjectStyleLine.color = lv_color_hex(0xC9C9C9);
    excludeObjectStyleLine.width = 2;
    lv_draw_rect_dsc_init(&styleNormal);
    styleNormal.bg_opa = LV_OPA_COVER;
    styleNormal.bg_color = lv_color_hex(0xFFFFFF);
    lv_draw_rect_dsc_init(&styleExcluded);
    styleExcluded.bg_opa = LV_OPA_COVER;
    styleExcluded.bg_color = lv_color_hex(0x898B92);
    lv_draw_rect_dsc_init(&styleCurrent);
    styleCurrent.bg_opa = LV_OPA_COVER;
    styleCurrent.bg_color = lv_color_hex(0x49FABE);
    lv_draw_rect_dsc_init(&styleSelected);
    styleSelected.bg_opa = LV_OPA_COVER;
    styleSelected.bg_color = lv_color_hex(0x17CC5F);
    lv_draw_img_dsc_init(&excludeObjectStyleImage);
}

static void DrawObjects(ExcludeItem *list, int count)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:488",
             "refresh the excludeobject number page, count number:%d", count);
    int oldCount = objects.count;
    objects.count = count;
    if (oldCount != count) {
        EnableExclude(0);
    }
    if (!IsExcludePageShown()) {
        return;
    }
    isOutdated = false;
    if (panelButtons != NULL) {
        lv_obj_clean(panelButtons);
    }
    if (listObjects != NULL) {
        lv_obj_clean(listObjects);
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:513", "clear the lv_canvas bg");
    lv_canvas_fill_bg(canvasObjects, lv_color_hex(0x505156), 255);
    for (int i = 0; i < count; i++) {
        lv_draw_rect_dsc_t style;
        lv_draw_rect_dsc_init(&style);
        if (list[i].state == ITEM_NORMAL) {
            memcpy(&style, &styleNormal, 100);
        } else if (list[i].state == ITEM_EXCLUDED) {
            memcpy(&style, &styleExcluded, 100);
        } else if (list[i].state == ITEM_SELECTED) {
            memcpy(&style, &styleSelected, 100);
        } else {
            memcpy(&style, &styleNormal, 100);
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:548", "polygonCount number:%d", list[i].pointCount);
        lv_canvas_draw_polygon(canvasObjects, list[i].points, list[i].pointCount, &style);
        lv_obj_t *button = lv_btn_create(panelButtons);
        if (button != NULL) {
            lv_obj_set_width(button, 50);
            lv_obj_set_height(button, 50);
            lv_obj_align(button, LV_ALIGN_TOP_LEFT, list[i].centerX - 22, list[i].centerY - 22);
            lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_color(button, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_opa(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_shadow_color(button, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_shadow_opa(button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            list[i].index = i;
            lv_obj_add_event_cb(button, ui_event_buttonObject, LV_EVENT_ALL, (void *)i);
        }
        lv_obj_t *row = CreateObjectRow(listObjects, list[i].name, i);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:577", "----------create item : %p, index %d", row, i);
        if (row != NULL) {
            SetRowState(row, list[i].state);
            lv_obj_add_event_cb(row, ui_event_rowObject, LV_EVENT_ALL, (void *)i);
        }
    }
    ShowSelectedCount(0);
}

static void ui_event_buttonObject(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    int index = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (items == NULL) {
            return;
        }
        if (index >= objects.count) {
            return;
        }
        if (items[index].state == ITEM_EXCLUDED) {
            return;
        }
        int left = 0;
        lv_canvas_fill_bg(canvasObjects, lv_color_hex(0x505156), 255);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:612", "-------start cur item %d, state : %d", index,
                 items[index].state);
        if (items[index].state == ITEM_SELECTED) {
            items[index].state = ITEM_NORMAL;
        } else if (items[index].state == ITEM_NORMAL) {
            items[index].state = ITEM_SELECTED;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:622", "-------end cur item %d, state : %d", index,
                 items[index].state);
        int selected = 0;
        for (int i = 0; i < objects.count; i++) {
            lv_draw_rect_dsc_t style;
            lv_draw_rect_dsc_init(&style);
            if (items[i].state == ITEM_EXCLUDED) {
                memcpy(&style, &styleExcluded, 100);
            } else if (items[i].state == ITEM_SELECTED) {
                memcpy(&style, &styleSelected, 100);
                selected++;
            } else {
                memcpy(&style, &styleNormal, 100);
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:640", "-------item %d, state : %d", i,
                     items[i].state);
            DrawObject(items[i].points, items[i].pointCount, &style, items[i].state, i);
            if (items[i].state == ITEM_NORMAL || items[i].state == ITEM_PRINTING) {
                left++;
            }
        }
        if (left <= 0) {
            ShowMsgbox(textExclusionCannotBeDoneWithOnly[GetLanguage()], NULL, 2000, lv_scr_act());
            items[index].state = ITEM_NORMAL;
            DrawObject(items[index].points, items[index].pointCount, &styleNormal, items[index].state, index);
        } else {
            if (selected <= 0) {
                EnableExclude(0);
            } else {
                EnableExclude(1);
            }
            ShowSelectedCount(selected);
        }
    }
}

static void ui_event_rowObject(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    int index = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:685", "----------------exclude objs : %p", items);
        if (items == NULL) {
            return;
        }
        if (index >= objects.count) {
            return;
        }
        if (items[index].state == ITEM_EXCLUDED) {
            return;
        }
        int left = 0;
        lv_canvas_fill_bg(canvasObjects, lv_color_hex(0x505156), 255);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:702", "-------start cur item %d, state : %d", index,
                 items[index].state);
        if (items[index].state == ITEM_SELECTED) {
            items[index].state = ITEM_NORMAL;
        } else if (items[index].state == ITEM_NORMAL) {
            items[index].state = ITEM_SELECTED;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:712", "-------end cur item %d, state : %d", index,
                 items[index].state);
        int selected = 0;
        for (int i = 0; i < objects.count; i++) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:717", "item %d, state : %d", i, items[i].state);
            lv_draw_rect_dsc_t style;
            lv_draw_rect_dsc_init(&style);
            if (items[i].state == ITEM_EXCLUDED) {
                memcpy(&style, &styleExcluded, 100);
            } else if (items[i].state == ITEM_SELECTED) {
                memcpy(&style, &styleSelected, 100);
                selected++;
            } else {
                memcpy(&style, &styleNormal, 100);
            }
            DrawObject(items[i].points, items[i].pointCount, &style, items[i].state, i);
            if (items[i].state == ITEM_NORMAL || items[i].state == ITEM_PRINTING) {
                left++;
            }
        }
        if (left <= 0) {
            ShowMsgbox(textExclusionCannotBeDoneWithOnly[GetLanguage()], NULL, 2000, lv_scr_act());
            items[index].state = ITEM_NORMAL;
            DrawObject(items[index].points, items[index].pointCount, &styleNormal, items[index].state, index);
        } else {
            if (selected <= 0) {
                EnableExclude(0);
            } else {
                EnableExclude(1);
            }
            ShowSelectedCount(selected);
        }
    }
}

static void ParseObjects(const char *json)
{
    if (json == NULL) {
        return;
    }
    struct json_object *root = json_tokener_parse(json);
    if (root == NULL) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:777", "get file info obj fail\n");
        json_object_put(root);
    } else {
        struct json_object *list = SystemCmdJsonGet(root, "objects", json_type_array);
        if (list == NULL) {
            logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:785", "get file id obj fail\n");
            PrintHomeShowExclude(0);
            json_object_put(root);
        } else {
            int count = json_object_array_length(list);
            if (count <= 0) {
                logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:796", "get obj count is :%d\n", count);
                PrintHomeShowExclude(0);
                json_object_put(root);
            } else {
                if (count != objects.count) {
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:805", "get count is change :%d\n", count);
                    if (items == NULL) {
                        items = lv_mem_alloc(count * sizeof(ExcludeItem));
                    } else {
                        int last __attribute__((unused)) = 0;
                        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:814", "last exclueObjects count:%d\n",
                                 objects.count);
                        for (int i = 0; i < objects.count; i++) {
                            lv_mem_free(items[i].points);
                            items[i].points = NULL;
                        }
                        items = lv_mem_realloc(items, count * sizeof(ExcludeItem));
                    }
                    memset(items, 0, count * sizeof(ExcludeItem));
                    logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:823", "lv_mem_alloc length: %d\n",
                             count * sizeof(ExcludeItem));
                    for (int i = 0; i < count; i++) {
                        struct json_object *item = json_object_array_get_idx(list, i);
                        const char *name = json_object_get_string(json_object_object_get(item, "name"));
                        if (name == NULL) {
                            logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:833",
                                     "get objectName object fail\n");
                            json_object_put(list);
                            return;
                        }
                        if (strlen(name) <= 63) {
                            strcpy(items[i].name, name);
                        } else {
                            strncpy(items[i].name, name, 64);
                            items[i].name[63] = 0;
                            logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:846",
                                     "singeObjectName lenth is too long:%s", name);
                        }
                        struct json_object *center = json_object_object_get(item, "center");
                        if (center == NULL) {
                            logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:852",
                                     "get objectCenter object fail\n");
                            json_object_put(list);
                            return;
                        }
                        float scale = 1.0f;
                        scale = (float)lv_obj_get_height(canvasObjects) / (float)GetUpdataPara().bedSizeX;
                        items[i].centerX = ((float)json_object_get_int(json_object_array_get_idx(center, 0)) * scale);
                        items[i].centerY = ((float)lv_obj_get_height(canvasObjects) -
                                            (float)json_object_get_int(json_object_array_get_idx(center, 1)) * scale);
                        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:864",
                                 "singeObjectName centerX:%d, singeObjectName centerY:%d", items[i].centerX,
                                 items[i].centerY);
                        struct json_object *polygon = json_object_object_get(item, "polygon");
                        if (polygon == NULL) {
                            logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:869",
                                     "get objectPolygon object fail\n");
                            json_object_put(list);
                            return;
                        }
                        int pointCount = json_object_array_length(polygon);
                        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:876", "temppolygonCount:%d",
                                 pointCount);
                        lv_point_t *points = malloc(pointCount * sizeof(lv_point_t));
                        memset(points, 0, pointCount * sizeof(lv_point_t));
                        lv_point_t *unique = malloc(pointCount * sizeof(lv_point_t));
                        memset(unique, 0, pointCount * sizeof(lv_point_t));
                        int uniqueCount = 0;
                        for (int j = 0; j < pointCount; j++) {
                            points[j].x = ((float)json_object_get_int(
                                               json_object_array_get_idx(json_object_array_get_idx(polygon, j), 0)) *
                                           scale);
                            points[j].y = ((float)lv_obj_get_height(canvasObjects) -
                                           (float)json_object_get_int(
                                               json_object_array_get_idx(json_object_array_get_idx(polygon, j), 1)) *
                                               scale);
                        }
                        for (int j = 0; j < pointCount; j++) {
                            int isKnown = 0;
                            for (int k = 0; k < uniqueCount; k++) {
                                if (unique[k].x == points[j].x && unique[k].y == points[j].y) {
                                    isKnown = 1;
                                    break;
                                }
                            }
                            if (isKnown == 0) {
                                unique[uniqueCount] = points[j];
                                uniqueCount++;
                            }
                        }
                        items[i].pointCount = uniqueCount;
                        int step = 0;
                        int most = 100;
                        float rest = 0.0f;
                        if (uniqueCount > most) {
                            step = uniqueCount / most;
                            rest = (float)uniqueCount / (float)most - (float)step;
                            items[i].pointCount = most;
                        }
                        if (items[i].points == NULL) {
                            items[i].points = lv_mem_alloc(items[i].pointCount * sizeof(lv_point_t));
                            logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:927",
                                     "1exclueObjects polygon address:%p", items[i].points);
                        } else {
                            logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:931",
                                     "2exclueObjects polygon address:%p", items[i].points);
                            items[i].points = lv_mem_realloc(items[i].points, items[i].pointCount * sizeof(lv_point_t));
                        }
                        memset(items[i].points, 0, items[i].pointCount * sizeof(lv_point_t));
                        for (int j = 0; j < items[i].pointCount; j++) {
                            int from = j;
                            if (step != 0) {
                                from = (int)(j * (step + rest) + 0.5) % uniqueCount;
                            }
                            items[i].points[j].x = unique[from].x;
                            items[i].points[j].y = unique[from].y;
                        }
                        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:950", "the filter polygonCount : %d\n",
                                 items[i].pointCount);
                        free(points);
                        free(unique);
                        points = NULL;
                        items[i].state = ITEM_NORMAL;
                    }
                }
                struct json_object *excludedObjects = json_object_object_get(root, "excluded_objects");
                if (excludedObjects == NULL) {
                    logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:965", "get disableObject object fail\n");
                    json_object_put(root);
                } else {
                    int nowExcluded = 0;
                    if (json_object_is_type(excludedObjects, json_type_array)) {
                        nowExcluded = json_object_array_length(excludedObjects);
                    }
                    if (nowExcluded != excludedCount) {
                        for (int i = 0; i < nowExcluded; i++) {
                            const char *name = json_object_get_string(json_object_array_get_idx(excludedObjects, i));
                            for (int j = 0; j < count; j++) {
                                if (strcmp(items[j].name, name) == 0) {
                                    items[j].state = ITEM_EXCLUDED;
                                    logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:987",
                                             "exclude Objects Name:%s", items[j].name);
                                    break;
                                }
                            }
                        }
                    }
                    struct json_object *currentObject = json_object_object_get(root, "current_object");
                    if (currentObject != NULL) {
                        const char *name = json_object_get_string(currentObject);
                        for (int i = 0; i < count; i++) {
                            if (strcmp(items[i].name, name) == 0 && items[i].state != ITEM_EXCLUDED) {
                                objects.current = i;
                                logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1017", "current_object Name:%s",
                                         name);
                                break;
                            }
                        }
                    } else {
                        logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1024",
                                 "get currentObject object fail\n");
                    }
                    if (nowExcluded != excludedCount || count != objects.count) {
                        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1031",
                                 "exclude Objects count change,refresh the page: old count %d, new count %d",
                                 excludedCount, nowExcluded);
                        excludedCount = nowExcluded;
                        isOutdated = true;
                        DrawObjects(items, count);
                        if (objects.count > 1) {
                            PrintHomeShowExclude(1);
                        }
                    }
                    json_object_put(root);
                }
            }
        }
    }
}

void ExcludeObjectClear(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1046", "clean the object info");
    excludedCount = -1;
    if (items != NULL) {
        for (int i = 0; i < objects.count; i++) {
            lv_mem_free(items[i].points);
            items[i].points = NULL;
        }
        lv_mem_free(items);
        items = NULL;
    }
    objects.count = 0;
    objects.current = -1;
    if (panelButtons != NULL) {
        lv_obj_clean(panelButtons);
    }
    if (listObjects != NULL) {
        lv_obj_clean(listObjects);
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1068", "clear the lv_canvas bg");
    if (canvasObjects != NULL) {
        lv_canvas_fill_bg(canvasObjects, lv_color_hex(0x505156), 255);
    }
}

static void ExcludeDeclined(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void ExcludeAccepted(void)
{
    if (items != NULL) {
        EnableExclude(0);
        short count = 0;
        int current = objects.current;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1090", "---------删除对象:");
        char isCurrent = 0;
        for (int i = 0; i < objects.count; i++) {
            if (items[i].state == ITEM_SELECTED) {
                items[i].state = ITEM_NORMAL;
                if (i == current) {
                    isCurrent = 1;
                }
                count++;
                char command[256] = {0};
                snprintf(&command[strlen(command)], 256 - strlen(command), "c%s", items[i].name);
                logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1115", "---------删除对象:%d, name : %s", i,
                         command);
                SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, strlen(command), command);
            }
        }
        if (current == objects.current) {
            if (isCurrent != 0) {
                ShowMsgbox(textModelBeingPrintedNowCannotBe[GetLanguage()], NULL, 1000, lv_scr_act());
                logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1127",
                         "------exclude obj include cur print obj");
            }
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1133",
                     "------cur print obj changed durning exclude obj");
        }
        ShowSelectedCount(0);
    }
    CloseSelftestMsgbox();
}

static void ui_event_buttonExclude(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *action = lv_event_get_user_data(e);
    switch (code) {
    case LV_EVENT_CLICKED:
        switch (*action) {
        case '1': {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1151", "Ask users to confirm again");
            MsgboxAction actions[2] = {ExcludeDeclined, ExcludeAccepted};
            ShowSelftestMsgbox(textConfirmThisAction_2[GetLanguage()], textSkipPrintingTheSelected[GetLanguage()],
                               textCancel_1[GetLanguage()], textOK_3[GetLanguage()], actions);
            break;
        }
        case '2':
            ChangePage(PAGE_PRINT_HOME);
        }
        break;
    default:
        break;
    }
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int page = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (page) {
        case 0:
            ChangePage(PAGE_PRINT_HOME);
            break;
        case 1:
            ChangePage(PAGE_AXIS_MOVE);
            break;
        case 2:
            ChangePage(PAGE_FILE_MANAGE);
            break;
        case 3:
            ChangePage(PAGE_SETTINGS);
            break;
        case 4:
            ChangePage(PAGE_CUSTOMER_SERVICE);
            break;
        default:
            break;
        }
    }
}

static void ForgetSelection(lv_timer_t *timer)
{
    (void)timer;
    if (items != NULL) {
        for (int i = 0; i < objects.count; i++) {
            if (items[i].state == ITEM_SELECTED) {
                isOutdated = true;
                items[i].state = ITEM_NORMAL;
            }
        }
    }
    EnableExclude(0);
}

static void ui_event_Screen_ExcludeObject(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1208", "load ExcludeObject page");
        if (isOutdated) {
            DrawObjects(items, objects.count);
        }
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        lv_timer_t *timer = lv_timer_create(ForgetSelection, 400, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

static bool IsExcludePageShown(void)
{
    return lv_scr_act() == ui_Screen_ExcludeObject;
}

void ExcludeObjectShowObjects(const char *json)
{
    if (json == NULL) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1228", "excluedeobject data is null");
        return;
    }
    ParseObjects(json);
    char layers[100] = {0};
    snprintf(layers, sizeof(layers), "%s %d/%d", textLayers[GetLanguage()], currentPrint.layers, currentPrint.layer);
    lv_label_set_text(labelLayers, layers);
}

void ExcludeObjectShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (excludeObjectLabelTitle != NULL) {
        lv_label_set_text(excludeObjectLabelTitle, textExcludeObjects[language]);
    }
    if (excludeObjectLabelBack != NULL) {
        lv_label_set_text(excludeObjectLabelBack, textBack[language]);
        lv_obj_update_layout(excludeObjectButtonBack);
        FitButton(excludeObjectButtonBack, excludeObjectLabelBack, 4, 0, 100, 60);
    }
    if (labelExclude != NULL) {
        lv_label_set_text(labelExclude, textExclude[language]);
        lv_obj_update_layout(labelExclude);
        lv_coord_t width = lv_obj_get_width(labelExclude);
        if (width > 136) {
            lv_obj_set_width(buttonExclude, width + 10);
        } else {
            lv_obj_set_width(buttonExclude, 146);
        }
    }
    if (excludeObjectLabelHint != NULL) {
        lv_label_set_text(excludeObjectLabelHint, textAfterSelectingTapExcludeToStop[language]);
    }
    ShowSelectedCount(CountSelected());
}

static void EnableExclude(unsigned char on)
{
    if (on != 0) {
        lv_obj_add_flag(buttonExclude, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(buttonExclude, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExcludeObject.c:1291", "clear the button bg");
        lv_obj_clear_flag(buttonExclude, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(buttonExclude, lv_color_hex(0x58595C), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void DrawObject(const lv_point_t *points, int count, lv_draw_rect_dsc_t *style, int state, unsigned short index)
{
    if (points == NULL || style == NULL || count <= 1 || canvasObjects == NULL || listObjects == NULL) {
        return;
    }
    lv_obj_t *child = lv_obj_get_child(listObjects, index);
    if (child != NULL) {
        SetRowState(child, state);
    }
    lv_canvas_draw_polygon(canvasObjects, points, count, style);
}

static void ShowSelectedCount(unsigned short count)
{
    if (labelSelected != NULL) {
        lv_label_set_text_fmt(labelSelected, textModelSelected[GetLanguage()], count);
    }
}

static unsigned short CountSelected(void)
{
    if (items == NULL || objects.count <= 0) {
        RETURN_NOTHING;
    }
    unsigned short count = 0;
    for (unsigned int i = 0; i < (unsigned int)objects.count; i++) {
        if (items[i].state == ITEM_SELECTED) {
            count++;
        }
    }
    return count;
}
