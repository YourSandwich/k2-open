/* The list of one folder, internal memory or USB stick: sort, choose, copy, delete. Nothing prints here.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_SubDir.c (0x1836d4-0x189178), 1:1 reference. GPLv3. */
#include "ui_screen_SubDir.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "mystyle.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_custom_file_entry.h"
#include "ui_screen_FileManage.h"
#include "ui_screen_Preview.h"
#include "ui_Screen_Widgets.h"

lv_obj_t *ui_screen_SubDir = NULL;
static bool showsLocal = 1;
static char sortMode = 50;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *buttonMove;
static lv_obj_t *imageFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonService;
static lv_obj_t *panelContent;
static lv_obj_t *panelFrame;
static lv_obj_t *buttonRoot;
static lv_obj_t *labelRoot;
static lv_obj_t *buttonParent;
static lv_obj_t *labelPath;
static lv_obj_t *panelLine;
static FileEntry *entries[8];
static lv_obj_t *labelNothingHere;
static lv_obj_t *panelActions;
static lv_obj_t *buttonCopy;
static lv_obj_t *labelCopy;
static lv_obj_t *buttonDelete;
static lv_obj_t *labelDelete;
static lv_obj_t *panelPrevious;
static void *unused1 __attribute__((unused));
static lv_obj_t *panelNext;
static void *unused2 __attribute__((unused));
static lv_obj_t *imageSort;
static lv_obj_t *panelSort;
static lv_obj_t *panelSortBox;
static lv_obj_t *panelSortModes;
static lv_obj_t *labelSearch;
static lv_obj_t *checkboxSize;
static lv_obj_t *checkboxTime;
static lv_obj_t *checkboxName;
static lv_obj_t *imageSizeArrow;
static lv_obj_t *imageTimeArrow;
static bool selecting;
static unsigned short fileCount;
static unsigned short firstFile;
static char path[256];
static bool hasCopyBox;
static bool keepFiles;

static void HomePressed(lv_event_t *e);
static void MovePressed(lv_event_t *e);
static void SettingsPressed(lv_event_t *e);
static void ServicePressed(lv_event_t *e);
static void RootPressed(lv_event_t *e);
static void ParentPressed(lv_event_t *e);
static void EntryPressed(lv_event_t *e);
static void ShowCheckboxes(bool show);
static void ShowActions(bool show, bool local);
static void EntryHeld(lv_event_t *e);
static void CopyPressed(lv_event_t *e);
static void DeletePressed(lv_event_t *e);
static void PreviousPressed(lv_event_t *e);
static void NextPressed(lv_event_t *e);
static void BackToRoot(void);
static void ui_event_sort(lv_event_t *e);
static void ui_event_imageSort(lv_event_t *e);
static void ShowSortPanel(bool show);

static void ui_event_buttonHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        HomePressed(e);
    }
}

static void ui_event_buttonMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        MovePressed(e);
    }
}

static void ui_event_buttonSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        SettingsPressed(e);
    }
}

static void ui_event_buttonService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ServicePressed(e);
    }
}

static void ui_event_buttonRoot(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        RootPressed(e);
    }
}

static void ui_event_buttonParent(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        ParentPressed(e);
    }
}

static void ui_event_entry(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SHORT_CLICKED) {
        EntryPressed(e);
    }
    if (code == LV_EVENT_LONG_PRESSED) {
        EntryHeld(e);
    }
}

static void ui_event_buttonCopy(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        CopyPressed(e);
    }
}

static void ui_event_buttonDelete(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        DeletePressed(e);
    }
}

static void ui_event_panelPrevious(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PreviousPressed(e);
    }
}

static void ui_event_panelNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        NextPressed(e);
    }
}

static void ui_event_screen_SubDir(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        if (selecting) {
            ShowActions(0, 0);
            ShowCheckboxes(0);
            selecting = false;
        }
        if (!keepFiles) {
            CmdListSorted(sortMode - 48);
        }
        keepFiles = 0;
    }
}

void ui_screen_SubDir_screen_init(void)
{
    ui_screen_SubDir = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_SubDir, LV_OBJ_FLAG_SCROLLABLE);
    int language = GetLanguage();
    panelNavigation = lv_obj_create(ui_screen_SubDir);
    lv_obj_set_width(panelNavigation, 80);
    lv_obj_set_height(panelNavigation, 480);
    lv_obj_clear_flag(panelNavigation, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNavigation, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNavigation, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonHome = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonHome, 80);
    lv_obj_set_height(buttonHome, 96);
    lv_obj_set_x(buttonHome, -22);
    lv_obj_set_y(buttonHome, -22);
    lv_obj_add_flag(buttonHome, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonHome, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonHome, &ui_img_shared_80x96_3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonHome, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHome, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHome, 0, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonMove = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonMove, 80);
    lv_obj_set_height(buttonMove, 96);
    lv_obj_set_x(buttonMove, -22);
    lv_obj_set_y(buttonMove, 74);
    lv_obj_add_flag(buttonMove, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonMove, &ui_img_shared_80x96_5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonMove, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonMove, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonMove, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    imageFiles = lv_img_create(panelNavigation);
    lv_img_set_src(imageFiles, &ui_img_shared_80x96_2);
    lv_obj_set_width(imageFiles, 80);
    lv_obj_set_height(imageFiles, 96);
    lv_obj_set_x(imageFiles, -22);
    lv_obj_set_y(imageFiles, 170);
    lv_obj_add_flag(imageFiles, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageFiles, LV_OBJ_FLAG_SCROLLABLE);
    buttonSettings = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonSettings, 80);
    lv_obj_set_height(buttonSettings, 96);
    lv_obj_set_x(buttonSettings, -22);
    lv_obj_set_y(buttonSettings, 266);
    lv_obj_add_flag(buttonSettings, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonSettings, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonSettings, &ui_img_shared_80x96_9, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonSettings, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonSettings, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    buttonService = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonService, 80);
    lv_obj_set_height(buttonService, 96);
    lv_obj_set_x(buttonService, -22);
    lv_obj_set_y(buttonService, 362);
    lv_obj_add_flag(buttonService, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonService, &ui_img_shared_80x96_7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonService, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonService, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonService, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    panelContent = lv_obj_create(ui_screen_SubDir);
    lv_obj_set_width(panelContent, 720);
    lv_obj_set_height(panelContent, 480);
    lv_obj_set_x(panelContent, 80);
    lv_obj_set_y(panelContent, 0);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelFrame = lv_obj_create(panelContent);
    lv_obj_set_width(panelFrame, 696);
    lv_obj_set_height(panelFrame, 456);
    lv_obj_set_align(panelFrame, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelFrame, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelFrame, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelFrame, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelFrame, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelFrame, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_pad_all(panelFrame, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelFrame, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonRoot = lv_btn_create(panelFrame);
    lv_obj_set_width(buttonRoot, 80);
    lv_obj_set_height(buttonRoot, 50);
    lv_obj_set_x(buttonRoot, -8);
    lv_obj_set_y(buttonRoot, -9);
    lv_obj_add_flag(buttonRoot, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonRoot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonRoot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonRoot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonRoot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonRoot, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonRoot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonRoot, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonRoot, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonRoot, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(buttonRoot, LV_OBJ_FLAG_HIDDEN);
    labelRoot = lv_label_create(panelFrame);
    lv_obj_set_width(labelRoot, LV_SIZE_CONTENT);
    lv_obj_set_height(labelRoot, 35);
    lv_obj_set_x(labelRoot, 7);
    lv_obj_set_y(labelRoot, 5);
    lv_label_set_text(labelRoot, textUSB[language]);
    lv_obj_set_style_text_align(labelRoot, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelRoot, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRoot, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRoot, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelRoot, LV_OBJ_FLAG_CLICKABLE);
    buttonParent = lv_btn_create(panelFrame);
    lv_obj_set_width(buttonParent, 600);
    lv_obj_set_height(buttonParent, 30);
    lv_obj_add_flag(buttonParent, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonParent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonParent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonParent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonParent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonParent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonParent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonParent, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(buttonParent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(buttonParent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonParent, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonParent, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonParent, 1, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_all(buttonParent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(buttonParent, labelRoot, LV_ALIGN_OUT_RIGHT_MID, 5, -3);
    labelPath = lv_label_create(buttonParent);
    lv_obj_set_width(labelPath, lv_pct(100));
    lv_obj_set_height(labelPath, 28);
    lv_obj_set_y(labelPath, 0);
    lv_obj_set_align(labelPath, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelPath, LV_LABEL_LONG_DOT);
    lv_label_set_text(labelPath, "");
    lv_obj_set_style_text_align(labelPath, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelPath, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelPath, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPath, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelLine = lv_obj_create(panelFrame);
    lv_obj_set_width(panelLine, 680);
    lv_obj_set_height(panelLine, 1);
    lv_obj_set_y(panelLine, 45);
    lv_obj_set_align(panelLine, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    signed char n = 0;
    entries[n++] = FileEntryCreate(panelFrame, 12, 57, ui_event_entry);
    entries[n++] = FileEntryCreate(panelFrame, 182, 57, ui_event_entry);
    entries[n++] = FileEntryCreate(panelFrame, 352, 57, ui_event_entry);
    entries[n++] = FileEntryCreate(panelFrame, 523, 57, ui_event_entry);
    entries[n++] = FileEntryCreate(panelFrame, 12, 256, ui_event_entry);
    entries[n++] = FileEntryCreate(panelFrame, 182, 256, ui_event_entry);
    entries[n++] = FileEntryCreate(panelFrame, 352, 256, ui_event_entry);
    entries[n++] = FileEntryCreate(panelFrame, 533, 256, ui_event_entry);
    labelNothingHere = lv_label_create(panelFrame);
    lv_obj_set_width(labelNothingHere, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNothingHere, LV_SIZE_CONTENT);
    lv_obj_set_y(labelNothingHere, 25);
    lv_obj_set_align(labelNothingHere, LV_ALIGN_CENTER);
    lv_label_set_text(labelNothingHere, textNothingHere_1[language]);
    lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(labelNothingHere, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNothingHere, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNothingHere, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNothingHere, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelNothingHere, LV_LABEL_LONG_SCROLL_CIRCULAR);
    imageSort = lv_img_create(panelContent);
    lv_obj_set_width(imageSort, 68);
    lv_obj_set_height(imageSort, 68);
    lv_obj_align(imageSort, LV_ALIGN_TOP_LEFT, 645, 108);
    lv_obj_add_flag(imageSort, LV_OBJ_FLAG_CLICKABLE);
    char pathSort[256] = {0};
    snprintf(pathSort, sizeof(pathSort), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortIcon.png");
    lv_img_set_src(imageSort, pathSort);
    panelSort = lv_obj_create(ui_screen_SubDir);
    lv_obj_set_width(panelSort, 800);
    lv_obj_set_height(panelSort, 480);
    lv_obj_align(panelSort, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(panelSort, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(panelSort, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(panelSort, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSort, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSort, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSort, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSortBox = lv_obj_create(panelSort);
    lv_obj_set_width(panelSortBox, 462);
    lv_obj_set_height(panelSortBox, 480);
    lv_obj_align(panelSortBox, LV_ALIGN_TOP_LEFT, 338, 0);
    lv_obj_set_style_radius(panelSortBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSortBox, 204, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSortBox, lv_color_hex(0x050505), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSortBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSortBox, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelSortModes = lv_obj_create(panelSortBox);
    lv_obj_set_width(panelSortModes, 370);
    lv_obj_set_height(panelSortModes, 430);
    lv_obj_align(panelSortModes, LV_ALIGN_TOP_LEFT, 52, 25);
    lv_obj_set_style_radius(panelSortModes, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelSortModes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelSortModes, lv_color_hex(0x4C5057), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelSortModes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelSortModes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSearch = lv_label_create(panelSortModes);
    lv_obj_set_width(labelSearch, LV_SIZE_CONTENT);
    lv_obj_set_height(labelSearch, 35);
    lv_label_set_text(labelSearch, textSearch[language]);
    lv_obj_align(labelSearch, LV_ALIGN_TOP_MID, 0, 19);
    lv_obj_set_style_text_color(labelSearch, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSearch, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    checkboxSize = lv_checkbox_create(panelSortModes);
    lv_checkbox_set_text(checkboxSize, "按大小排序");
    lv_obj_set_width(checkboxSize, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxSize, LV_SIZE_CONTENT);
    lv_obj_align(checkboxSize, LV_ALIGN_TOP_LEFT, 48, 84);
    lv_obj_set_style_text_color(checkboxSize, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxSize, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxSize, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxSize, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxSize, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxSize, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkboxSize, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxSize, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxSize, lv_color_hex(0x9B9FA5), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxSize, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxSize, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxSize, lv_color_hex(0x4C5057), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxSize, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(checkboxSize, 20);
    imageSizeArrow = lv_img_create(panelSortModes);
    lv_obj_set_width(imageSizeArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageSizeArrow, LV_SIZE_CONTENT);
    lv_obj_align(imageSizeArrow, LV_ALIGN_TOP_LEFT, 241, 84);
    lv_obj_add_flag(imageSizeArrow, LV_OBJ_FLAG_CLICKABLE);
    char pathSizeArrow[256] = {0};
    snprintf(pathSizeArrow, sizeof(pathSizeArrow), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "SortSelect.png");
    lv_img_set_src(imageSizeArrow, pathSizeArrow);
    checkboxTime = lv_checkbox_create(panelSortModes);
    lv_checkbox_set_text(checkboxTime, "按时间排序");
    lv_obj_set_width(checkboxTime, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxTime, LV_SIZE_CONTENT);
    lv_obj_align(checkboxTime, LV_ALIGN_TOP_LEFT, 48, 223);
    lv_obj_set_style_text_color(checkboxTime, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxTime, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxTime, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxTime, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxTime, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkboxTime, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxTime, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxTime, lv_color_hex(0x9B9FA5), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxTime, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxTime, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxTime, lv_color_hex(0x4C5057), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxTime, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(checkboxTime, 20);
    imageTimeArrow = lv_img_create(panelSortModes);
    lv_obj_set_width(imageTimeArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageTimeArrow, LV_SIZE_CONTENT);
    lv_obj_align(imageTimeArrow, LV_ALIGN_TOP_LEFT, 241, 84);
    lv_obj_add_flag(imageTimeArrow, LV_OBJ_FLAG_CLICKABLE);
    char pathTimeArrow[256] = {0};
    snprintf(pathTimeArrow, sizeof(pathTimeArrow), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "SortSelect.png");
    lv_img_set_src(imageTimeArrow, pathTimeArrow);
    checkboxName = lv_checkbox_create(panelSortModes);
    lv_checkbox_set_text(checkboxName, "按名称排序(A~Z)");
    lv_obj_set_width(checkboxName, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxName, LV_SIZE_CONTENT);
    lv_obj_align(checkboxName, LV_ALIGN_TOP_LEFT, 48, 351);
    lv_obj_set_style_text_color(checkboxName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxName, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxName, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxName, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxName, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkboxName, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxName, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxName, lv_color_hex(0x9B9FA5), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxName, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxName, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxName, lv_color_hex(0x4C5057), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(checkboxName, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_ext_click_area(checkboxName, 20);
    panelActions = lv_obj_create(panelContent);
    lv_obj_set_width(panelActions, 130);
    lv_obj_set_height(panelActions, 140);
    lv_obj_align(panelActions, LV_ALIGN_TOP_RIGHT, -3, 70);
    lv_obj_add_flag(panelActions, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panelActions, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelActions, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelActions, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelActions, lv_color_hex(0x494949), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelActions, 240, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonCopy = lv_btn_create(panelActions);
    lv_obj_set_width(buttonCopy, 130);
    lv_obj_set_height(buttonCopy, 70);
    lv_obj_set_x(buttonCopy, -22);
    lv_obj_set_y(buttonCopy, -22);
    lv_obj_add_flag(buttonCopy, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonCopy, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonCopy, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonCopy, lv_color_hex(0x494949), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonCopy, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonCopy, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonCopy, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonCopy, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(buttonCopy, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelCopy = lv_label_create(buttonCopy);
    lv_obj_set_width(labelCopy, 124);
    lv_obj_set_height(labelCopy, 30);
    lv_obj_align(labelCopy, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelCopy, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelCopy, textCopyToPrinter[language]);
    lv_obj_set_style_text_color(labelCopy, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCopy, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCopy, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCopy, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonDelete = lv_btn_create(panelActions);
    lv_obj_set_width(buttonDelete, 130);
    lv_obj_set_height(buttonDelete, 70);
    lv_obj_set_x(buttonDelete, -22);
    lv_obj_set_y(buttonDelete, 48);
    lv_obj_add_flag(buttonDelete, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonDelete, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonDelete, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonDelete, lv_color_hex(0x494949), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonDelete, 100, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonDelete, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonDelete, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonDelete, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_shadow_width(buttonDelete, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDelete = lv_label_create(buttonDelete);
    lv_obj_set_width(labelDelete, 124);
    lv_obj_set_height(labelDelete, 30);
    lv_obj_align(labelDelete, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelDelete, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelDelete, textDelete[language]);
    lv_obj_set_style_text_color(labelDelete, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelDelete, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelDelete, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDelete, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPrevious = lv_obj_create(panelContent);
    lv_obj_set_width(panelPrevious, 70);
    lv_obj_set_height(panelPrevious, 70);
    lv_obj_set_x(panelPrevious, 645);
    lv_obj_set_y(panelPrevious, 320);
    lv_obj_clear_flag(panelPrevious, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPrevious, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPrevious, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPrevious, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPrevious, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPrevious, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelPrevious, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelPrevious, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelPrevious, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(panelPrevious, &ui_img_shared_68x68_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelPrevious, LV_OBJ_FLAG_EVENT_BUBBLE);
    panelNext = lv_obj_create(panelContent);
    lv_obj_set_width(panelNext, 70);
    lv_obj_set_height(panelNext, 70);
    lv_obj_set_x(panelNext, 645);
    lv_obj_set_y(panelNext, 400);
    lv_obj_clear_flag(panelNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNext, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNext, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNext, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNext, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelNext, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelNext, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelNext, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(panelNext, &ui_img_shared_68x68_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelNext, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_add_event_cb(buttonHome, ui_event_buttonHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonMove, ui_event_buttonMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_buttonService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonRoot, ui_event_buttonRoot, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(labelRoot, ui_event_buttonRoot, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonParent, ui_event_buttonParent, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonCopy, ui_event_buttonCopy, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonDelete, ui_event_buttonDelete, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelPrevious, ui_event_panelPrevious, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelNext, ui_event_panelNext, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_SubDir, ui_event_screen_SubDir, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(checkboxName, ui_event_sort, LV_EVENT_ALL, "0");
    lv_obj_add_event_cb(checkboxSize, ui_event_sort, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(checkboxTime, ui_event_sort, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(imageTimeArrow, ui_event_sort, LV_EVENT_ALL, "3");
    lv_obj_add_event_cb(imageSizeArrow, ui_event_sort, LV_EVENT_ALL, "4");
    lv_obj_add_event_cb(panelSort, ui_event_sort, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageSort, ui_event_imageSort, LV_EVENT_CLICKED, NULL);
}

void SubDirLoad(void)
{
    ShowCheckboxes(0);
    ShowActions(0, showsLocal);
    selecting = false;
    ShowSortPanel(0);
    lv_disp_load_scr(ui_screen_SubDir);
}

bool IsSubDirShown(void)
{
    if (lv_scr_act() == ui_screen_SubDir) {
        return 1;
    }
    return 0;
}

bool SubDirIsLocal(void)
{
    return showsLocal;
}

static void HomePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_PRINT_HOME);
}

static void MovePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_AXIS_MOVE);
}

static void SettingsPressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_SETTINGS);
}

static void ServicePressed(lv_event_t *e)
{
    (void)e;
    ChangePage(PAGE_CUSTOMER_SERVICE);
}

static void RootPressed(lv_event_t *e)
{
    (void)e;
    memset(path, 0, 256);
    BackToRoot();
}

static void ParentPressed(lv_event_t *e)
{
    (void)e;
    char *slash = strrchr(path, '/');
    if (slash != NULL && slash != path) {
        CmdListParentFolder(sortMode - 48);
        char text[256] = {0};
        strncpy(text, path, slash - path);
        memset(path, 0, 256);
        strncpy(path, text, sizeof(path));
        lv_label_set_text(labelPath, text);
        ShowCheckboxes(0);
        ShowActions(0, showsLocal);
        selecting = false;
    }
}

static void EntryPressed(lv_event_t *e)
{
    FileEntry *entry = lv_event_get_user_data(e);
    if (entry == NULL) {
        return;
    }
    if (entry->kind == 2) {
        int len = strlen(path);
        const char *name = FileEntryGetName(entry);
        if (strlen(name) + len > 255) {
            return;
        }
        CmdListFolder(FileEntryGetId(entry), sortMode - 48);
        snprintf(&path[len], sizeof(path) - len, "/%s", name);
        lv_label_set_text(labelPath, path);
        ShowCheckboxes(0);
        ShowActions(0, showsLocal);
        selecting = false;
    } else if (selecting) {
        bool checked = FileEntryIsChecked(entry);
        FileEntryCheck(entry, !checked);
    } else if (entry->kind == 3) {
        PreviewSet3mf(1);
        if (showsLocal) {
            PreviewSetFrom(1);
        } else {
            PreviewSetFrom(2);
        }
        PreviewSetLevel(1);
        char command[16] = {0};
        snprintf(command, sizeof(command), "10\t%d\t0", FileEntryGetId(entry));
        CmdSend(1, command, strlen(command) + 1, 0);
    } else {
        PreviewSet3mf(0);
        PreviewSetLevel(0);
        if (entry->nameLabel != NULL && entry->printTimeLabel != NULL && entry->weightLabel != NULL) {
            const char *file = FileEntryGetName(entry);
            if (showsLocal) {
                PreviewSetFile(file, entry->printTime, entry->weight, FileEntryGetId(entry), entry->materials,
                               entry->nozzleTemp, entry->bedTemp, 1, entry->problem);
            } else {
                PreviewSetFile(file, entry->printTime, entry->weight, FileEntryGetId(entry), entry->materials,
                               entry->nozzleTemp, entry->bedTemp, 2, entry->problem);
            }
        }
        ChangePage(PAGE_PREVIEW);
    }
}

static void ShowCheckboxes(bool show)
{
    for (int i = 0; i <= 7; i++) {
        if (entries[i] == NULL || entries[i]->checkbox == NULL) {
            continue;
        }
        if (entries[i]->kind == 2) {
            continue;
        }
        if (show) {
            lv_obj_clear_flag(entries[i]->checkbox, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(entries[i]->checkbox, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_state(entries[i]->checkbox, LV_STATE_CHECKED);
        }
    }
}

static void ShowActions(bool show, bool local)
{
    (void)local;
    if (show) {
        lv_obj_clear_flag(panelActions, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(panelActions, LV_OBJ_FLAG_HIDDEN);
    }
    unsigned char language = GetLanguage();
    if (labelCopy != NULL) {
        if (showsLocal) {
            lv_label_set_text(labelCopy, textCopyToUSB[language]);
        } else {
            lv_label_set_text(labelCopy, textCopyToPrinter[language]);
        }
        FitLabel(labelCopy, lv_font24.font, 0, 0, 300, 0);
        lv_obj_set_width(buttonCopy, 130);
        lv_obj_update_layout(buttonCopy);
        FitButton(buttonCopy, labelCopy, 10, 0, 130, 70);
    }
    if (labelDelete != NULL) {
        lv_label_set_text(labelDelete, textDelete[language]);
        FitLabel(labelDelete, lv_font24.font, 0, 0, 300, 0);
        lv_obj_set_width(buttonDelete, 130);
        lv_obj_update_layout(buttonDelete);
        FitButton(buttonDelete, labelDelete, 10, 0, 130, 70);
    }
    lv_coord_t width = lv_obj_get_width(buttonCopy) > lv_obj_get_width(buttonDelete) ? lv_obj_get_width(buttonCopy)
                                                                                     : lv_obj_get_width(buttonDelete);
    lv_obj_set_width(buttonCopy, width);
    lv_obj_set_width(buttonDelete, width);
    lv_obj_set_width(panelActions, width);
}

static void EntryHeld(lv_event_t *e)
{
    (void)e;
    ShowActions(!selecting, showsLocal);
    ShowCheckboxes(!selecting);
    selecting = !selecting;
}

static void CopyPressed(lv_event_t *e)
{
    (void)e;
    char text[100] = "12";
    bool any = false;
    if (entries[0]->local != 0) {
        strcat(text, "\t1");
    } else {
        strcat(text, "\t2");
    }
    for (int i = 0; i <= 7; i++) {
        if (FileEntryIsChecked(entries[i]) && entries[i]->id != 0) {
            any = true;
            logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1014", "copy file index:%d,%d", entries[i]->id,
                     entries[i]->local);
            char number[12] = {0};
            snprintf(number, sizeof(number), "\t%d", entries[i]->id);
            strcat(&text[strlen(text)], number);
            logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1018", "copy file:%s", text);
        }
    }
    if (any) {
        if (systemState.udisk) {
            hasCopyBox = 1;
            SetPrinterItem(UI_SET_START_PRINT_FILE, strlen(text), text);
        } else {
            ShowMsgbox(textOopsUSBDriveNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
        }
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1031", "key is %d", selecting);
    ShowActions(!selecting, entries[0]->local);
    ShowCheckboxes(!selecting);
    selecting = !selecting;
}

static void DeletePressed(lv_event_t *e)
{
    (void)e;
    char text[100] = "13";
    bool any = false;
    for (int i = 0; i <= 7; i++) {
        if (FileEntryIsChecked(entries[i]) && entries[i]->id != 0) {
            any = true;
            logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1048", "deleta file index:%d,%d", entries[i]->id,
                     entries[i]->local);
            char number[12] = {0};
            snprintf(number, sizeof(number), "\t%d", entries[i]->id);
            strcat(&text[strlen(text)], number);
            logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1052", "deleta file:%s", text);
            if (entries[i]->panel != NULL) {
                lv_obj_add_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    if (any) {
        hasCopyBox = 1;
        SetPrinterItem(UI_SET_START_PRINT_FILE, strlen(text), text);
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1063", "key is %d", selecting);
    ShowActions(!selecting, entries[0]->local);
    ShowCheckboxes(!selecting);
    selecting = !selecting;
}

static void PreviousPressed(lv_event_t *e)
{
    (void)e;
    unsigned char language = GetLanguage();
    if (fileCount == 0) {
        ShowMsgbox(textNoFilesFoundInTheCurrent[language], NULL, 1000, lv_scr_act());
        return;
    }
    if (firstFile <= 1) {
        ShowMsgbox(textAlreadyOnTheFirstPage[language], NULL, 1000, lv_scr_act());
        return;
    }
    firstFile -= 8;
    if (firstFile == 0) {
        firstFile = 1;
    }
    CmdGetFiles(firstFile, 8);
    ShowCheckboxes(0);
    ShowActions(0, showsLocal);
    selecting = false;
}

static void NextPressed(lv_event_t *e)
{
    (void)e;
    unsigned char language = GetLanguage();
    if (fileCount == 0) {
        ShowMsgbox(textNoFilesFoundInTheCurrent[language], NULL, 1000, lv_scr_act());
        return;
    }
    if (firstFile + 7 >= fileCount) {
        ShowMsgbox(textAlreadyOnTheLastPage[language], NULL, 1000, lv_scr_act());
        return;
    }
    firstFile += 8;
    CmdGetFiles(firstFile, 8);
    ShowCheckboxes(0);
    ShowActions(0, showsLocal);
    selecting = false;
}

void SubDirShowCount(int count)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1126", "sudir files count : %d", count);
    if (count <= 0) {
        logcImpl(2, "k1_horizontal_ui/ui_screen_SubDir.c:1129", "sudir files count < 0");
        ShowWaiting(0);
        if (labelNothingHere != NULL) {
            lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
        }
        for (int i = 0; i <= 7; i++) {
            if (entries[i] != NULL && entries[i]->panel != NULL) {
                lv_obj_add_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
            }
        }
        firstFile = 0;
        fileCount = 0;
    } else {
        if (labelNothingHere != NULL) {
            lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
        }
        CmdGetFiles(1, 8);
        firstFile = 1;
        fileCount = count;
    }
}

void SubDirShowFiles(FileInfo *files, int count)
{
    if (count <= 0 || files == NULL) {
        if (labelNothingHere != NULL) {
            lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
        }
        for (int i = 0; i <= 7; i++) {
            if (entries[i] != NULL && entries[i]->panel != NULL) {
                lv_obj_add_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
            }
        }
        return;
    }
    if (labelNothingHere != NULL) {
        lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    }
    for (int i = 0; i <= 7; i++) {
        if (i < count) {
            files[i].id = firstFile + i;
            if (files[i].kind == 2) {
                time_t seconds = files[i].time;
                struct tm *date = localtime(&seconds);
                char timeText[20] = {0};
                snprintf(timeText, sizeof(timeText), "%d%02d%02d %02d:%02d", date->tm_year + 1900, date->tm_mon + 1,
                         date->tm_mday, date->tm_hour, date->tm_min);
                FileEntrySetFolder(entries[i], files[i].name, timeText, files[i].id, showsLocal);
            } else {
                FileEntrySetFile(entries[i], files[i], showsLocal);
            }
            if (entries[i] != NULL && entries[i]->panel != NULL) {
                lv_obj_clear_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
            }
        } else if (entries[i] != NULL && entries[i]->panel != NULL) {
            lv_obj_add_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void BackToRoot(void)
{
    FileManageSetView(0);
    FileManageSetRefresh(0);
    FileManageLoad();
}

void SubDirOpen(const char *name, unsigned short id, bool local, bool first)
{
    unsigned char language = GetLanguage();
    if (name == NULL || *name == '\0') {
        return;
    }
    int len = strlen(path);
    if (first) {
        len = 1;
    }
    if (strlen(name) + len > 255) {
        return;
    }
    if (id == 0) {
        return;
    }
    if (labelPath != NULL) {
        if (first) {
            memset(path, 0, 256);
        }
        len = strlen(path);
        snprintf(&path[len], sizeof(path) - len, "/%s", name);
        lv_label_set_text(labelPath, path);
    }
    sortMode = '2';
    showsLocal = local;
    CmdListFolder(id, sortMode - 48);
    firstFile = 0;
    if (labelRoot != NULL) {
        if (showsLocal) {
            lv_label_set_text(labelRoot, textLocal[language]);
        } else {
            lv_label_set_text(labelRoot, textUSB[language]);
        }
        lv_obj_update_layout(labelRoot);
        int width = 684 - lv_obj_get_width(labelRoot) + 1;
        lv_obj_set_width(buttonParent, width);
        lv_obj_align_to(buttonParent, labelRoot, LV_ALIGN_OUT_RIGHT_MID, 5, -3);
    }
}

void SubDirShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelRoot != NULL) {
        if (!showsLocal) {
            lv_label_set_text(labelRoot, textUSB[language]);
        } else {
            lv_label_set_text(labelRoot, textLocal[language]);
        }
        lv_obj_update_layout(labelRoot);
        int width = 648 - lv_obj_get_width(labelRoot) + 2;
        lv_obj_set_width(buttonParent, width);
        lv_obj_align_to(buttonParent, labelRoot, LV_ALIGN_OUT_RIGHT_MID, 5, -3);
    }
    if (labelNothingHere != NULL) {
        lv_label_set_text(labelNothingHere, textNothingHere_1[language]);
    }
    if (labelCopy != NULL) {
        lv_label_set_text(labelCopy, textCopyToPrinter[language]);
    }
    if (labelDelete != NULL) {
        lv_label_set_text(labelDelete, textDelete[language]);
    }
    if (checkboxName != NULL) {
        lv_checkbox_set_text(checkboxName, textByNameAZ[language]);
    }
    if (checkboxSize != NULL) {
        lv_checkbox_set_text(checkboxSize, textBySize[language]);
        lv_obj_align_to(imageSizeArrow, checkboxSize, LV_ALIGN_OUT_RIGHT_MID, 30, -4);
    }
    if (checkboxTime != NULL) {
        lv_checkbox_set_text(checkboxTime, textByTime[language]);
        lv_obj_align_to(imageTimeArrow, checkboxTime, LV_ALIGN_OUT_RIGHT_MID, 30, -4);
    }
    if (labelSearch != NULL) {
        lv_label_set_text(labelSearch, textSearch[language]);
    }
}

void SubDirRefresh(void)
{
    ShowWaiting(1);
    CmdListSorted(sortMode - 48);
}

bool SubDirHasCopyBox(void)
{
    return hasCopyBox;
}

void SubDirForgetCopyBox(void)
{
    hasCopyBox = 0;
}

void SubDirSetRefresh(void)
{
    keepFiles = 1;
}

static void ui_event_sort(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *option = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == panelSort) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1356", "close the file sort page");
            ShowSortPanel(0);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1360", "Change the file sort option");
        char mode = '0';
        char text[100] __attribute__((unused)) = {0};
        switch (*option) {
        case '0':
            mode = '0';
            lv_obj_clear_state(checkboxSize, LV_STATE_CHECKED);
            lv_obj_clear_state(checkboxTime, LV_STATE_CHECKED);
            break;
        case '1':
            mode = '1';
            lv_obj_clear_state(checkboxName, LV_STATE_CHECKED);
            lv_obj_clear_state(checkboxTime, LV_STATE_CHECKED);
            break;
        case '2':
            mode = '2';
            lv_obj_clear_state(checkboxSize, LV_STATE_CHECKED);
            lv_obj_clear_state(checkboxName, LV_STATE_CHECKED);
            break;
        case '3':
            mode = '5';
            break;
        case '4':
            mode = '4';
            break;
        default:
            mode = '0';
            lv_obj_clear_state(checkboxSize, LV_STATE_CHECKED);
            lv_obj_clear_state(checkboxTime, LV_STATE_CHECKED);
            break;
        }
        ShowWaiting(1);
        if (mode == '0' || mode == '1' || mode == '2') {
            sortMode = mode;
        } else if (mode == '4') {
            if (sortMode == '1') {
                sortMode = '4';
            } else {
                sortMode = '1';
            }
        } else if (mode == '5') {
            if (sortMode == '5') {
                sortMode = '2';
            } else {
                sortMode = '5';
            }
        }
        CmdListSorted(sortMode - 48);
        ShowSortPanel(0);
        ShowActions(0, showsLocal);
        ShowCheckboxes(0);
        selecting = false;
    }
}

static void ResetSortPanel(void)
{
    lv_obj_clear_flag(panelSort, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_state(checkboxSize, LV_STATE_CHECKED);
    lv_obj_clear_state(checkboxName, LV_STATE_CHECKED);
    lv_obj_clear_state(checkboxTime, LV_STATE_CHECKED);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortDownUnSelect.png");
    lv_img_set_src(imageSizeArrow, text);
    lv_img_set_src(imageTimeArrow, text);
}

static void ShowSortMode(void)
{
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortDownUnSelect.png");
    switch (sortMode) {
    case '0':
        lv_obj_add_state(checkboxName, LV_STATE_CHECKED);
        break;
    case '1':
        lv_obj_add_state(checkboxSize, LV_STATE_CHECKED);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortDownSelect.png");
        lv_img_set_src(imageSizeArrow, text);
        break;
    case '2':
        lv_obj_add_state(checkboxTime, LV_STATE_CHECKED);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortDownSelect.png");
        lv_img_set_src(imageTimeArrow, text);
        break;
    case '4':
        lv_obj_add_state(checkboxSize, LV_STATE_CHECKED);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortUpSelect.png");
        lv_img_set_src(imageSizeArrow, text);
        break;
    case '5':
        lv_obj_add_state(checkboxTime, LV_STATE_CHECKED);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortUpSelect.png");
        lv_img_set_src(imageTimeArrow, text);
        break;
    default:
        logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1455", "sortmodeSubD is illegal:%c", sortMode);
    }
}

static void ui_event_imageSort(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *option __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1465", "open the filesort page");
        ShowSortPanel(1);
    }
}

static void ShowSortPanel(bool show)
{
    if (panelSort == NULL) {
        return;
    }
    ResetSortPanel();
    if (show) {
        ShowSortMode();
        HideSideBar();
    } else {
        lv_obj_add_flag(panelSort, LV_OBJ_FLAG_HIDDEN);
        logcImpl(1, "k1_horizontal_ui/ui_screen_SubDir.c:1483", "sub_dir_show_file_sort_panels");
        ShowSideBar();
    }
}
