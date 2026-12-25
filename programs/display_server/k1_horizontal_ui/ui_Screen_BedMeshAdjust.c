/* k1_horizontal_ui/ui_Screen_BedMeshAdjust.c of display-server 1.1.8.0 (0x5d65c-0x605e4). GPLv3. The start button would measure the bed. */
#include "ui_Screen_BedMeshAdjust.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Settings.h"

lv_obj_t *ui_Screen_BedMeshAdjust = NULL;
static int side = 5;
static float steps[3] __attribute__((unused)) = {0.1f, 0.05f, 0.01f};
static void *unused1[9] __attribute__((unused));
static unsigned char listStyled;
static lv_style_t styleSelected;
static lv_style_t styleList;
static lv_style_t styleScrollbar;
lv_obj_t *bedMeshAdjustImageMove;
lv_obj_t *bedMeshAdjustPanelContent;
lv_obj_t *labelMethod;
lv_obj_t *bedMeshAdjustImageHome;
lv_obj_t *bedMeshAdjustLabelStart;
lv_obj_t *bedMeshAdjustLabelBack;
void *bedMeshAdjustUnused2;
lv_obj_t *labels[49];
lv_obj_t *bedMeshAdjustButtonBack;
lv_obj_t *bedMeshAdjustImageService;
lv_obj_t *buttonLeave;
void *bedMeshAdjustUnused3[2];
lv_obj_t *cells[49];
lv_obj_t *bedMeshAdjustImageSettings;
void *bedMeshAdjustUnused4[2];
lv_obj_t *panelMesh;
lv_obj_t *bedMeshAdjustImageFiles;
lv_obj_t *bedMeshAdjustPanelNavigation;
lv_obj_t *panelBox;
lv_obj_t *dropdownMethod;
lv_obj_t *labelLeave;
lv_obj_t *bedMeshAdjustButtonStart;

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

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED) {
        PlayTouchTone(1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:83", "exit bed mesh");
        ChangePage(PAGE_EXPERT_MODE);
    }
}

static void ui_event_buttonStart(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SHORT_CLICKED) {
        PlayTouchTone(1);
        SetPrinterItem(UI_SET_LEVELING_CONTROL, 2, "21");
        lv_obj_add_state(bedMeshAdjustButtonBack, LV_STATE_DISABLED);
        lv_obj_add_state(bedMeshAdjustButtonStart, LV_STATE_DISABLED);
        lv_obj_add_state(dropdownMethod, LV_STATE_DISABLED);
        for (int i = 0; i <= 48; i++) {
            if (labels[i] != NULL) {
                if ((i / side & 1) != 0) {
                    int point = side + i - (i - side * (i / side)) * 2 - 1;
                    lv_label_set_text_fmt(labels[i], "%d", point);
                } else {
                    lv_label_set_text_fmt(labels[i], "%d", i);
                }
                lv_obj_set_style_text_color(labels[i], lv_color_hex(0x6D7382), LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        }
    }
}

static void ui_event_cell(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    int cell = (int)lv_event_get_user_data(e);
    LV_UNUSED(cell);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:123", "exit bed mesh111111111");
    }
}

static void ui_event_dropdownMethod(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_VALUE_CHANGED) {
        PlayTouchTone(1);
        unsigned short selected = lv_dropdown_get_selected(dropdownMethod);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:136", "bed mesh method select %d", selected);
        switch (selected) {
        case 0:
            logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:140", "auto level\n");
            lv_obj_clear_flag(bedMeshAdjustButtonBack, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(bedMeshAdjustButtonStart, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonLeave, LV_OBJ_FLAG_HIDDEN);
            for (int i = 0; i <= 48; i++) {
                if (cells[i] != NULL) {
                    lv_obj_add_state(cells[i], LV_STATE_DISABLED);
                }
            }
            break;
        case 1:
            lv_obj_add_flag(bedMeshAdjustButtonBack, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(bedMeshAdjustButtonStart, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(buttonLeave, LV_OBJ_FLAG_HIDDEN);
            for (int i = 0; i <= 48; i++) {
                if (cells[i] != NULL) {
                    lv_obj_clear_state(cells[i], LV_STATE_DISABLED);
                }
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:159", "manuel level\n");
            break;
        }
    }
    if (code == LV_EVENT_READY) {
        if (listStyled != 0) {
            return;
        }
        lv_obj_t *list = lv_dropdown_get_list(target);
        if (list == NULL) {
            return;
        }
        listStyled++;
        if (styleSelected.prop_cnt > 1) {
            lv_style_reset(&styleSelected);
        } else {
            lv_style_init(&styleSelected);
        }
        lv_style_set_radius(&styleSelected, 0);
        lv_style_set_bg_color(&styleSelected, lv_color_hex(0x17CC5F));
        lv_style_set_bg_grad_dir(&styleSelected, LV_GRAD_DIR_NONE);
        lv_style_set_bg_opa(&styleSelected, 255);
        lv_style_set_border_color(&styleSelected, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleSelected, 0);
        lv_style_set_text_color(&styleSelected, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleSelected, lv_font25.font);
        lv_obj_add_style(list, &styleSelected, LV_PART_SELECTED | LV_STATE_FOCUSED);
        lv_obj_add_style(list, &styleSelected, LV_PART_SELECTED | LV_STATE_PRESSED);
        if (styleList.prop_cnt > 1) {
            lv_style_reset(&styleList);
        } else {
            lv_style_init(&styleList);
        }
        lv_style_set_radius(&styleList, 0);
        lv_style_set_bg_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_color(&styleList, lv_color_make(60, 62, 66));
        lv_style_set_bg_grad_dir(&styleList, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleList, 255);
        lv_style_set_border_color(&styleList, lv_color_make(225, 230, 238));
        lv_style_set_border_width(&styleList, 0);
        lv_style_set_text_color(&styleList, lv_color_make(255, 255, 255));
        lv_style_set_text_font(&styleList, lv_font25.font);
        lv_style_set_max_height(&styleList, 150);
        lv_obj_add_style(list, &styleList, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (styleScrollbar.prop_cnt > 1) {
            lv_style_reset(&styleScrollbar);
        } else {
            lv_style_init(&styleScrollbar);
        }
        lv_style_set_radius(&styleScrollbar, 3);
        lv_style_set_bg_grad_color(&styleScrollbar, lv_color_make(255, 255, 255));
        lv_style_set_bg_grad_dir(&styleScrollbar, LV_GRAD_DIR_VER);
        lv_style_set_bg_opa(&styleScrollbar, 0);
        lv_obj_add_style(list, &styleScrollbar, LV_PART_SCROLLBAR | LV_STATE_DEFAULT);
    }
}

static void CreateMesh(unsigned int points)
{
    if (ui_Screen_BedMeshAdjust == NULL) {
        return;
    }
    if (points == 0 || points > 49 || panelMesh == NULL) {
        logcImpl(2, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:230", "create_bed_mesh fail!!! count=%d\n", points);
    } else {
        lv_obj_clean(panelMesh);
        for (int i = 0; i <= 48; i++) {
            cells[i] = NULL;
            labels[i] = NULL;
        }
        switch (points) {
        case 9:
            side = 3;
            break;
        case 16:
            side = 4;
            break;
        case 25:
            side = 5;
            break;
        case 36:
            side = 6;
            break;
        case 49:
            side = 7;
            break;
        default:
            logcImpl(2, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:252", "level point count error:%d", points);
            break;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:255", "levelcount=%d \n", side);
        int selected = lv_dropdown_get_selected(dropdownMethod);
        for (int i = 0; (unsigned int)i < points; i++) {
            float width = (float)(390 / side);
            float height = (float)(390 / side);
            cells[i] = lv_obj_create(panelMesh);
            lv_obj_set_size(cells[i], width, height);
            lv_obj_clear_flag(cells[i], LV_OBJ_FLAG_SCROLLABLE);
            lv_obj_set_style_bg_color(cells[i], lv_color_hex(0x2F3238), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_bg_color(cells[i], lv_color_hex(0x181A1E), LV_PART_MAIN | LV_STATE_DISABLED);
            lv_obj_set_style_bg_color(cells[i], lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_CHECKED);
            lv_obj_set_style_border_width(cells[i], 1, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_color(cells[i], lv_color_hex(0x6D7382), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_radius(cells[i], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_add_flag(cells[i], LV_OBJ_FLAG_CHECKABLE);
            lv_obj_add_event_cb(cells[i], ui_event_cell, LV_EVENT_ALL, (void *)i);
            labels[i] = lv_label_create(cells[i]);
            lv_label_set_text_fmt(labels[i], "0.00");
            lv_obj_set_style_text_color(labels[i], lv_color_hex(0xFFD15B), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_add_flag(labels[i], LV_OBJ_FLAG_CHECKABLE);
            lv_obj_center(labels[i]);
            if (points > 25) {
                lv_obj_set_style_text_font(labels[i], lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            } else {
                lv_obj_set_style_text_font(labels[i], lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (selected == 0) {
                lv_obj_add_state(cells[i], LV_STATE_DISABLED);
            } else {
                lv_obj_clear_state(cells[i], LV_STATE_DISABLED);
            }
        }
        if (selected == 0) {
            lv_obj_clear_flag(bedMeshAdjustButtonBack, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(bedMeshAdjustButtonStart, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonLeave, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(bedMeshAdjustButtonBack, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(bedMeshAdjustButtonStart, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(buttonLeave, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void AddButton(lv_obj_t *parent, const char *text, lv_color_t color, lv_align_t align, lv_coord_t x,
                      lv_coord_t y, lv_obj_t **button, lv_obj_t **label)
{
    *button = lv_btn_create(parent);
    lv_obj_set_size(*button, 116, 60);
    lv_obj_set_style_pad_all(*button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(*button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(*button, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(*button, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(*button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(*button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(*button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(*button, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(*button, LV_OBJ_FLAG_FLOATING);
    lv_obj_align(*button, align, x, y);
    *label = lv_label_create(*button);
    lv_label_set_text(*label, text);
    lv_obj_set_size(*label, 110, 60);
    lv_obj_set_style_text_align(*label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(*label, LV_LABEL_LONG_DOT);
    lv_obj_align_to(*label, *button, LV_ALIGN_CENTER, 0, 15);
    lv_obj_set_style_text_color(*label, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(*label, lv_color_hex(0x8B8C8E), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_text_font(*label, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void ui_Screen_BedMeshAdjust_screen_init(void)
{
    unsigned char language = GetLanguage();
    if (ui_Screen_Settings == NULL) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:341", "get level data");
    GetPrinterItem(UI_GET_AUTO_LEVELING_DATA, 2, "7");
    ui_Screen_BedMeshAdjust = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_BedMeshAdjust, LV_OBJ_FLAG_SCROLLABLE);
    bedMeshAdjustPanelNavigation = lv_obj_create(ui_Screen_BedMeshAdjust);
    lv_obj_set_size(bedMeshAdjustPanelNavigation, 80, 480);
    lv_obj_align(bedMeshAdjustPanelNavigation, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_clear_flag(bedMeshAdjustPanelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(bedMeshAdjustPanelNavigation, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bedMeshAdjustPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(bedMeshAdjustPanelNavigation, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(bedMeshAdjustPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(bedMeshAdjustPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(bedMeshAdjustPanelNavigation, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(bedMeshAdjustPanelNavigation, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START,
                          LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_column(bedMeshAdjustPanelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    bedMeshAdjustImageHome = lv_img_create(bedMeshAdjustPanelNavigation);
    lv_img_set_src(bedMeshAdjustImageHome, &ui_img_shared_80x96_3);
    lv_obj_set_width(bedMeshAdjustImageHome, 80);
    lv_obj_set_height(bedMeshAdjustImageHome, 96);
    lv_obj_add_flag(bedMeshAdjustImageHome, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bedMeshAdjustImageHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(bedMeshAdjustImageHome, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    bedMeshAdjustImageMove = lv_img_create(bedMeshAdjustPanelNavigation);
    lv_img_set_src(bedMeshAdjustImageMove, &ui_img_shared_80x96_5);
    lv_obj_set_width(bedMeshAdjustImageMove, 80);
    lv_obj_set_height(bedMeshAdjustImageMove, 96);
    lv_obj_add_flag(bedMeshAdjustImageMove, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bedMeshAdjustImageMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(bedMeshAdjustImageMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bedMeshAdjustImageMove, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    bedMeshAdjustImageFiles = lv_img_create(bedMeshAdjustPanelNavigation);
    lv_img_set_src(bedMeshAdjustImageFiles, &ui_img_shared_80x96_1);
    lv_obj_set_width(bedMeshAdjustImageFiles, 80);
    lv_obj_set_height(bedMeshAdjustImageFiles, 96);
    lv_obj_add_flag(bedMeshAdjustImageFiles, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bedMeshAdjustImageFiles, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(bedMeshAdjustImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bedMeshAdjustImageFiles, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    bedMeshAdjustImageSettings = lv_img_create(bedMeshAdjustPanelNavigation);
    lv_img_set_src(bedMeshAdjustImageSettings, &ui_img_shared_80x96_10);
    lv_obj_set_width(bedMeshAdjustImageSettings, 80);
    lv_obj_set_height(bedMeshAdjustImageSettings, 96);
    lv_obj_add_flag(bedMeshAdjustImageSettings, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bedMeshAdjustImageSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(bedMeshAdjustImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bedMeshAdjustImageSettings, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    bedMeshAdjustImageService = lv_img_create(bedMeshAdjustPanelNavigation);
    lv_img_set_src(bedMeshAdjustImageService, &ui_img_shared_80x96_7);
    lv_obj_set_width(bedMeshAdjustImageService, 80);
    lv_obj_set_height(bedMeshAdjustImageService, 96);
    lv_obj_add_flag(bedMeshAdjustImageService, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(bedMeshAdjustImageService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(bedMeshAdjustImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bedMeshAdjustImageService, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(bedMeshAdjustImageHome, ui_event_navigation, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(bedMeshAdjustImageMove, ui_event_navigation, LV_EVENT_CLICKED, (void *)1);
    lv_obj_add_event_cb(bedMeshAdjustImageFiles, ui_event_navigation, LV_EVENT_CLICKED, (void *)2);
    lv_obj_add_event_cb(bedMeshAdjustImageSettings, ui_event_navigation, LV_EVENT_CLICKED, (void *)3);
    lv_obj_add_event_cb(bedMeshAdjustImageService, ui_event_navigation, LV_EVENT_CLICKED, (void *)4);
    bedMeshAdjustPanelContent = lv_obj_create(ui_Screen_BedMeshAdjust);
    lv_obj_set_size(bedMeshAdjustPanelContent, 720, 480);
    lv_obj_align(bedMeshAdjustPanelContent, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_clear_flag(bedMeshAdjustPanelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(bedMeshAdjustPanelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(bedMeshAdjustPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(bedMeshAdjustPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(bedMeshAdjustPanelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(bedMeshAdjustPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(bedMeshAdjustPanelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBox = lv_obj_create(bedMeshAdjustPanelContent);
    lv_obj_set_size(panelBox, 696, 456);
    lv_obj_align(panelBox, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelBox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelBox, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_opa(panelBox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelMesh = lv_obj_create(panelBox);
    lv_obj_set_style_pad_row(panelMesh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(panelMesh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(panelMesh, 390, 390);
    lv_obj_clear_flag(panelMesh, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelMesh, lv_color_hex(0x2F3238), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMesh, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelMesh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelMesh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(panelMesh, LV_ALIGN_DEFAULT, 15, 15);
    lv_obj_set_flex_flow(panelMesh, LV_FLEX_FLOW_ROW_WRAP_REVERSE);
    lv_obj_set_style_base_dir(panelMesh, LV_BASE_DIR_RTL, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelMethod = lv_label_create(panelBox);
    lv_label_set_text(labelMethod, textLevelingMethod[language]);
    lv_obj_set_size(labelMethod, LV_SIZE_CONTENT, 60);
    lv_obj_set_style_text_align(labelMethod, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelMethod, LV_LABEL_LONG_WRAP);
    lv_obj_align_to(labelMethod, panelMesh, LV_ALIGN_OUT_RIGHT_TOP, 5, 0);
    lv_obj_set_style_text_color(labelMethod, lv_color_white(), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMethod, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[150] = {0};
    snprintf(text, sizeof(text), "%s", textAutomatic[language]);
    dropdownMethod = lv_dropdown_create(panelBox);
    lv_dropdown_set_options(dropdownMethod, text);
    lv_obj_set_width(dropdownMethod, 250);
    lv_obj_set_height(dropdownMethod, 50);
    lv_obj_align_to(dropdownMethod, panelBox, LV_ALIGN_TOP_RIGHT, -30, 63);
    lv_obj_add_flag(dropdownMethod, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(dropdownMethod, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownMethod, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(dropdownMethod, LV_TEXT_ALIGN_AUTO, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownMethod, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(dropdownMethod, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(dropdownMethod, lv_color_hex(0x252729), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(dropdownMethod, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(dropdownMethod, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(dropdownMethod, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(dropdownMethod, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(dropdownMethod, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(dropdownMethod, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(dropdownMethod, lv_font25.font, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_clear_flag(dropdownMethod, LV_OBJ_FLAG_SCROLLABLE);
    lv_dropdown_set_symbol(dropdownMethod, &ui_img_shared_21x18);
    AddButton(panelBox, textBack[language], lv_color_hex(0x28292D), LV_ALIGN_BOTTOM_RIGHT, -154, -15,
              &bedMeshAdjustButtonBack, &bedMeshAdjustLabelBack);
    lv_obj_remove_style(bedMeshAdjustButtonBack, NULL, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_color(bedMeshAdjustButtonBack, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_width(bedMeshAdjustButtonBack, 1, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(bedMeshAdjustButtonBack, lv_color_hex(0x2C2D30), LV_PART_MAIN | LV_STATE_DISABLED);
    AddButton(panelBox, textStart_1[language], lv_color_hex(0x17CC5F), LV_ALIGN_BOTTOM_RIGHT, -14, -15,
              &bedMeshAdjustButtonStart, &bedMeshAdjustLabelStart);
    lv_obj_remove_style(bedMeshAdjustButtonStart, NULL, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_color(bedMeshAdjustButtonStart, lv_color_hex(0x4A4E57), LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_border_width(bedMeshAdjustButtonStart, 1, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(bedMeshAdjustButtonStart, lv_color_hex(0x366E7C), LV_PART_MAIN | LV_STATE_DISABLED);
    AddButton(panelBox, textBack[language], lv_color_hex(0x17CC5F), LV_ALIGN_BOTTOM_RIGHT, -14, -15, &buttonLeave,
              &labelLeave);
    int selected = lv_dropdown_get_selected(dropdownMethod);
    if (selected == 0) {
        lv_obj_add_flag(buttonLeave, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(bedMeshAdjustButtonBack, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(bedMeshAdjustButtonStart, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_event_cb(dropdownMethod, ui_event_dropdownMethod, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(bedMeshAdjustButtonBack, ui_event_buttonBack, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonLeave, ui_event_buttonBack, LV_EVENT_SHORT_CLICKED, NULL);
    lv_obj_add_event_cb(bedMeshAdjustButtonStart, ui_event_buttonStart, LV_EVENT_SHORT_CLICKED, NULL);
    if (deviceModel == 1003 || deviceModel == 1004 || deviceModel == 1013 || deviceModel == 1016 ||
        deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1017 || deviceModel == 1018) {
        CreateMesh(49);
    }
}

void BedMeshAdjustShowMesh(int length, char *text)
{
    (void)length;
    if (ui_Screen_BedMeshAdjust == NULL) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:589", "refresh the bed mesh data:%s", text);
    if (panelMesh == NULL) {
        return;
    }
    char values[1024] = {0};
    char values2[1024] = {0};
    if (text != NULL) {
        memcpy(values, &text[1], strlen(text));
        memcpy(values2, &text[1], strlen(text));
    }
    char *word = strtok(values, "\t");
    int points = 0;
    while (word != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:604", "single level data : %s,count: %d", word, points);
        points++;
        word = strtok(NULL, "\t");
    }
    switch (points) {
    case 9:
        side = 3;
        break;
    case 16:
        side = 4;
        break;
    case 25:
        side = 5;
        break;
    case 36:
        side = 6;
        break;
    case 49:
        side = 7;
        break;
    default:
        logcImpl(2, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:622", "level point count:%d", points);
        if (points > 49) {
            side = 7;
            points = 49;
        }
        break;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:629", "bed mesh count=%d\n", points);
    CreateMesh(points);
    char *word2 = strtok(values2, "\t");
    int point = 0;
    while (word2 != NULL) {
        char wordText[64] = {0};
        logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:637", "single level data : %s,count: %d\n", word2,
                 point);
        snprintf(wordText, sizeof(wordText), "%s", word2);
        if (labels[point] != NULL) {
            lv_label_set_text(labels[point], wordText);
        }
        point++;
        if (point > 48) {
            return;
        }
        word2 = strtok(NULL, "\t");
    }
}

void BedMeshAdjustShowPoint(unsigned int length, char *text)
{
    if (ui_Screen_BedMeshAdjust == NULL) {
        return;
    }
    char number[32] = {0};
    unsigned char i;
    unsigned char n = 0;
    int point = 0;
    for (i = 0; i < length; i++) {
        if (text[i + 1] == 0) {
            number[n++] = 0;
            break;
        }
        if (text[i + 1] == 9) {
            number[n++] = 0;
            point = atoi(number);
            n = 0;
        } else {
            number[n++] = text[i + 1];
        }
    }
    int index = point - 1;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:678", "singlepoint:%s,point:%d", number, point);
    if (index <= 48) {
        if ((index / side & 1) != 0) {
            int mirrored = side + index - (index - side * (index / side)) * 2 - 1;
            if (labels[mirrored] != NULL) {
                lv_label_set_text_fmt(labels[mirrored], "%s", number);
                lv_obj_set_style_text_color(labels[mirrored], lv_color_hex(0xFFD15B), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_clear_state(cells[mirrored], LV_STATE_DISABLED);
            }
        } else if (labels[index] != NULL) {
            lv_label_set_text_fmt(labels[index], "%s", number);
            lv_obj_set_style_text_color(labels[index], lv_color_hex(0xFFD15B), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_state(cells[index], LV_STATE_DISABLED);
        }
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:699", "data=%s len=%d\n", text, length);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:700", "index=%d\n", point);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_BedMeshAdjust.c:701", "point=%s\n", number);
}

void BedMeshAdjustFreeButtons(void)
{
    if (ui_Screen_BedMeshAdjust == NULL) {
        return;
    }
    lv_obj_clear_state(bedMeshAdjustButtonBack, LV_STATE_DISABLED);
    lv_obj_clear_state(bedMeshAdjustButtonStart, LV_STATE_DISABLED);
    lv_obj_clear_state(dropdownMethod, LV_STATE_DISABLED);
}

void BedMeshAdjustOpen(void)
{
    if (ui_Screen_BedMeshAdjust == NULL) {
        return;
    }
    ChangePage(PAGE_BED_MESH_ADJUST);
}

void BedMeshAdjustChoose(lv_event_t *e)
{
    uint32_t *chosen = lv_event_get_user_data(e);
    lv_obj_t *group = lv_event_get_current_target(e);
    lv_obj_t *target = lv_event_get_target(e);
    lv_obj_t *before = lv_obj_get_child(group, *chosen);
    if (target == group) {
        return;
    }
    lv_obj_clear_state(before, LV_STATE_CHECKED);
    lv_obj_add_state(target, LV_STATE_CHECKED);
    *chosen = lv_obj_get_index(target);
    lv_obj_add_flag(lv_obj_get_child(before, 0), LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(lv_obj_get_child(target, 0), LV_OBJ_FLAG_HIDDEN);
}

void BedMeshAdjustEmpty(int unused)
{
    (void)unused;
}

void BedMeshAdjustShowLanguage(void)
{
    if (ui_Screen_BedMeshAdjust == NULL) {
        return;
    }
    unsigned char language = GetLanguage();
    if (bedMeshAdjustLabelBack != NULL) {
        lv_label_set_text(bedMeshAdjustLabelBack, textBack[language]);
    }
    if (labelLeave != NULL) {
        lv_label_set_text(labelLeave, textBack[language]);
    }
    if (bedMeshAdjustLabelStart != NULL) {
        lv_label_set_text(bedMeshAdjustLabelStart, textStart_1[language]);
    }
    if (labelMethod != NULL) {
        lv_label_set_text(labelMethod, textLevelingMethod[language]);
    }
    if (dropdownMethod != NULL) {
        char text[150] = {0};
        snprintf(text, sizeof(text), "%s", textAutomatic[language]);
        lv_dropdown_set_options(dropdownMethod, text);
    }
}
