/* The way to the expert pages.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_ExpertMode.c (0x79910-0x7b078), 1:1 reference. GPLv3. */
#include "ui_Screen_ExpertMode.h"

#include <stdlib.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_BedMeshAdjust.h"
#include "ui_screen_ExpertBedPid.h"
#include "ui_screen_ExpertHotPid.h"
#include "ui_screen_ExpertTraffic.h"
#include "ui_screen_ExpertZoffset.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_Screen_ExpertModeParts;
lv_obj_t *ui_Screen_ExpertMode;
static int shownPart = 5;
lv_obj_t *expertModeImageHome;
lv_obj_t *expertModePanelLine;
lv_obj_t *expertModeImageAxisMove;
lv_obj_t *expertModePanelNavigation;
lv_obj_t *panelParts;
lv_obj_t *expertModeImageFiles;
lv_obj_t *expertModeLabelBack;
lv_obj_t *expertModeImageSettings;
lv_obj_t *expertModeButtonBack;
lv_obj_t *expertModeImageService;
lv_obj_t *expertModePanelContent;
lv_obj_t *expertModeLabelExpertMode;

static void HideParts(void)
{
    if (ui_Screen_ExpertModeParts != NULL) {
        lv_obj_clear_flag(ui_Screen_ExpertModeParts, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui_screen_ExpertHotPid != NULL) {
        lv_obj_add_flag(ui_screen_ExpertHotPid, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui_screen_ExpertBedPid != NULL) {
        lv_obj_add_flag(ui_screen_ExpertBedPid, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ui_event_Screen_ExpertMode(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *data = lv_event_get_user_data(e);
    LV_UNUSED(data);
    char text[32] = {0};
    LV_UNUSED(text);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_ExpertMode.c:61", "------------cur page %d", shownPart);
        ExpertModeCloseParts();
    }
}

static void PartPressed(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    char *part = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (atoi(part) == 0 || atoi(part) == 1) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_ExpertMode.c:91", "print state:%d, %d", systemState.printState,
                     IsPrintActive());
            if (!IsPrintActive()) {
                ShowMsgbox(textThisOperationCanOnlyBePerformed[GetLanguage()], NULL, 2000, lv_scr_act());
                return;
            }
        }
        switch (atoi(part)) {
        case 0:
            ExpertZoffsetOpen();
            shownPart = 0;
            break;
        case 1:
            ExpertTrafficOpen();
            shownPart = 1;
            break;
        case 2:
            GetPrinterItem(UI_GET_AUTO_LEVELING_DATA, 2, "7");
            BedMeshAdjustOpen();
            shownPart = 2;
            break;
        case 3:
            ExpertHotPidRefreshButton();
            shownPart = 3;
            break;
        case 4:
            ExpertBedPidRefreshButton();
            shownPart = 4;
            break;
        default:
            shownPart = 5;
            break;
        }
    }
}

static void ui_event_navigation(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    int userData = (int)lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        switch (userData) {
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

static lv_obj_t *CreateRow(lv_obj_t *parent, const char *text, void (*handler)(lv_event_t *), void *data)
{
    lv_obj_t *panel = lv_obj_create(parent);
    lv_obj_set_width(panel, 685);
    lv_obj_set_height(panel, 75);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panel, handler, LV_EVENT_CLICKED, data);
    lv_obj_t *image = lv_img_create(panel);
    lv_img_set_src(image, &ui_img_shared_14x28);
    lv_obj_set_width(image, 14);
    lv_obj_set_height(image, 28);
    lv_obj_set_x(image, -25);
    lv_obj_set_y(image, 0);
    lv_obj_set_align(image, LV_ALIGN_RIGHT_MID);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(image, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *label = lv_label_create(panel);
    lv_obj_set_width(label, 500);
    lv_obj_set_height(label, 24);
    lv_obj_set_x(label, 24);
    lv_obj_set_y(label, 0);
    lv_obj_set_align(label, LV_ALIGN_LEFT_MID);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    return panel;
}

void ui_Screen_ExpertMode_screen_init(void)
{
    unsigned char language = GetLanguage();
    ui_Screen_ExpertMode = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_ExpertMode, LV_OBJ_FLAG_SCROLLABLE);
    ui_Screen_ExpertModeParts = lv_obj_create(ui_Screen_ExpertMode);
    lv_obj_set_size(ui_Screen_ExpertModeParts, 720, 480);
    lv_obj_align(ui_Screen_ExpertModeParts, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_clear_flag(ui_Screen_ExpertModeParts, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_ExpertModeParts, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_ExpertModeParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ui_Screen_ExpertModeParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(ui_Screen_ExpertModeParts, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ui_Screen_ExpertModeParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(ui_Screen_ExpertModeParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModePanelNavigation = lv_obj_create(ui_Screen_ExpertMode);
    lv_obj_set_size(expertModePanelNavigation, 80, 480);
    lv_obj_align(expertModePanelNavigation, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(expertModePanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(expertModePanelNavigation, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(expertModePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(expertModePanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(expertModePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(expertModePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(expertModePanelNavigation, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(expertModePanelNavigation, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(expertModePanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModeImageHome = lv_img_create(expertModePanelNavigation);
    lv_img_set_src(expertModeImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(expertModeImageHome, 80);
    lv_obj_set_height(expertModeImageHome, 96);
    lv_obj_add_flag(expertModeImageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(expertModeImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(expertModeImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModeImageAxisMove = lv_img_create(expertModePanelNavigation);
    lv_img_set_src(expertModeImageAxisMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(expertModeImageAxisMove, 80);
    lv_obj_set_height(expertModeImageAxisMove, 96);
    lv_obj_add_flag(expertModeImageAxisMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(expertModeImageAxisMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(expertModeImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(expertModeImageAxisMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModeImageFiles = lv_img_create(expertModePanelNavigation);
    lv_img_set_src(expertModeImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(expertModeImageFiles, 80);
    lv_obj_set_height(expertModeImageFiles, 96);
    lv_obj_add_flag(expertModeImageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(expertModeImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(expertModeImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(expertModeImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModeImageSettings = lv_img_create(expertModePanelNavigation);
    lv_img_set_src(expertModeImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(expertModeImageSettings, 80);
    lv_obj_set_height(expertModeImageSettings, 96);
    lv_obj_add_flag(expertModeImageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(expertModeImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(expertModeImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(expertModeImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModeImageService = lv_img_create(expertModePanelNavigation);
    lv_img_set_src(expertModeImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(expertModeImageService, 80);
    lv_obj_set_height(expertModeImageService, 96);
    lv_obj_add_flag(expertModeImageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(expertModeImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(expertModeImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(expertModeImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(expertModeImageHome, ui_event_navigation, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(expertModeImageAxisMove, ui_event_navigation, LV_EVENT_CLICKED, (void *)1);
    lv_obj_add_event_cb(expertModeImageFiles, ui_event_navigation, LV_EVENT_CLICKED, (void *)2);
    lv_obj_add_event_cb(expertModeImageSettings, ui_event_navigation, LV_EVENT_CLICKED, (void *)3);
    lv_obj_add_event_cb(expertModeImageService, ui_event_navigation, LV_EVENT_CLICKED, (void *)4);
    expertModePanelContent = lv_obj_create(ui_Screen_ExpertModeParts);
    lv_obj_set_size(expertModePanelContent, 696, 456);
    lv_obj_align(expertModePanelContent, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(expertModePanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(expertModePanelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(expertModePanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(expertModePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(expertModePanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(expertModePanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(expertModePanelContent, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModeLabelExpertMode = lv_label_create(expertModePanelContent);
    lv_label_set_text(expertModeLabelExpertMode, textExpertMode[language]);
    lv_obj_set_size(expertModeLabelExpertMode, LV_SIZE_CONTENT, 110);
    lv_obj_set_style_text_align(expertModeLabelExpertMode, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(expertModeLabelExpertMode, LV_ALIGN_TOP_LEFT, 20, 20);
    lv_obj_set_style_text_color(expertModeLabelExpertMode, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(expertModeLabelExpertMode, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    expertModePanelLine = lv_obj_create(expertModePanelContent);
    lv_obj_set_size(expertModePanelLine, 660, 1);
    lv_obj_align(expertModePanelLine, LV_ALIGN_TOP_MID, 0, 65);
    lv_obj_clear_flag(expertModePanelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(expertModePanelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(expertModePanelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(expertModePanelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(expertModePanelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelParts = lv_obj_create(expertModePanelContent);
    lv_obj_set_size(panelParts, 696, 390);
    lv_obj_align(panelParts, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(panelParts, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_scrollbar_mode(panelParts, LV_SCROLLBAR_MODE_AUTO);
    lv_obj_set_style_pad_left(panelParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelParts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_row(panelParts, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelParts, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_top(panelParts, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelParts, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    CreateRow(panelParts, textZOffset[language], PartPressed, "0");
    CreateRow(panelParts, textFlow[language], PartPressed, "1");
    CreateRow(panelParts, textNozzlePIDDetection[language], PartPressed, "3");
    expertModeButtonBack = lv_btn_create(panelParts);
    lv_obj_set_size(expertModeButtonBack, 116, 60);
    lv_obj_set_style_pad_all(expertModeButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(expertModeButtonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(expertModeButtonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(expertModeButtonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(expertModeButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(expertModeButtonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(expertModeButtonBack, LV_OBJ_FLAG_FLOATING);
    lv_obj_align(expertModeButtonBack, LV_ALIGN_BOTTOM_RIGHT, -18, -10);
    lv_obj_add_event_cb(expertModeButtonBack, ui_event_navigation, LV_EVENT_CLICKED, (void *)3);
    expertModeLabelBack = lv_label_create(expertModeButtonBack);
    lv_label_set_text(expertModeLabelBack, textBack[language]);
    lv_obj_set_size(expertModeLabelBack, 110, 60);
    lv_obj_set_style_text_align(expertModeLabelBack, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(expertModeLabelBack, LV_LABEL_LONG_DOT);
    lv_obj_align_to(expertModeLabelBack, expertModeButtonBack, LV_ALIGN_CENTER, 0, 15);
    lv_obj_set_style_text_color(expertModeLabelBack, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(expertModeLabelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(ui_Screen_ExpertMode, ui_event_Screen_ExpertMode, LV_EVENT_ALL, NULL);
}

void ExpertModeShowLanguage(void)
{
    unsigned char language = GetLanguage();
    lv_label_set_text(expertModeLabelExpertMode, textExpertMode[language]);
    lv_label_set_text(expertModeLabelBack, textBack[language]);
    lv_label_set_text(lv_obj_get_child(lv_obj_get_child(panelParts, 0), 1), textZOffset[language]);
    lv_label_set_text(lv_obj_get_child(lv_obj_get_child(panelParts, 1), 1), textFlow[language]);
    lv_label_set_text(lv_obj_get_child(lv_obj_get_child(panelParts, 2), 1), textNozzlePIDDetection[language]);
    ExpertZoffsetShowLanguage();
    ExpertTrafficShowLanguage();
    BedMeshAdjustShowLanguage();
    ExpertHotPidShowLanguage();
    ExpertBedPidShowLanguage();
}

void ExpertModeCloseParts(void)
{
    shownPart = 5;
    HideParts();
}
