/* The file lists: internal memory, USB stick, printed; sort, choose, copy, delete. A file that is pressed opens the page before a print; nothing prints here.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_FileManage.c (0x15bf98-0x163900), 1:1 reference. GPLv3. */
#include "ui_screen_FileManage.h"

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
#include "ui_screen_Preview.h"
#include "ui_screen_PrintHistory.h"
#include "ui_screen_SubDir.h"
#include "ui_Screen_Widgets.h"

lv_timer_t *timerDelete = NULL;
static bool showsLocal = 1;
static char sortMode = 50;
static bool udiskScanned = 1;
static bool localScanned = 1;
static signed char localPercent = 100;
static signed char udiskPercent = 100;
lv_timer_t *timerCopy = NULL;
lv_obj_t *ui_screen_FileManage = NULL;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *buttonMove;
static lv_obj_t *imageFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonService;
static FileEntry *entries[8];
static lv_obj_t *panelTabs;
static lv_obj_t *imageLocalLeft;
static lv_obj_t *imageLocalRight;
static lv_obj_t *panelLocal;
static lv_obj_t *labelLocal;
static lv_obj_t *imageUsbLeft;
static lv_obj_t *imageUsbRight;
static lv_obj_t *panelUsb;
static lv_obj_t *labelUsb;
static lv_obj_t *imagePrintedLeft;
static lv_obj_t *imagePrintedRight;
static lv_obj_t *buttonPrinted;
static lv_obj_t *labelPrinted;
static lv_obj_t *panelContent;
static lv_obj_t *panelEntries;
static lv_obj_t *labelNothingHere;
static lv_obj_t *panelPrevious;
static void *unused1 __attribute__((unused));
static lv_obj_t *panelNext;
static void *unused2 __attribute__((unused));
static lv_obj_t *panelActions;
static lv_obj_t *buttonCopy;
static lv_obj_t *labelCopy;
static lv_obj_t *buttonDelete;
static lv_obj_t *labelDelete;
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
static int currentView;
static short fileCount;
static short firstFile;
static short keepFiles;
static unsigned char localShown;
static unsigned char udiskShown;
static lv_obj_t *tabPanel;
static lv_obj_t *tabLabel;
static lv_obj_t *tabLeft;
static lv_obj_t *tabRight;
static int currentTab;
static int pendingChanges;

static void ShowSortPanel(bool show);
static void HomePressed(lv_event_t *e);
static void MovePressed(lv_event_t *e);
static void SettingsPressed(lv_event_t *e);
static void ServicePressed(lv_event_t *e);
static void LocalPressed(lv_event_t *e);
static void UsbPressed(lv_event_t *e);
static void PrintedPressed(lv_event_t *e);
static void EntryPressed(lv_event_t *e);
static void ShowCheckboxes(bool show);
static void ShowActions(bool show, bool local);
static void EntryHeld(lv_event_t *e);
static void PreviousPressed(lv_event_t *e);
static void NextPressed(lv_event_t *e);
static void CopyPressed(lv_event_t *e);
static void DeletePressed(lv_event_t *e);
static void ListFiles(bool local, int delay);
static void ShowRootCount(int count);
static void ShowRootFiles(FileInfo *files, int count);
static bool IsLocal(void);
static void MarkTab(int which);
static void ShowEntries(bool show);
static bool IsFileManageShown(void);
static bool IsScanned(void);

static void PageLeft(lv_timer_t *timer)
{
    (void)timer;
    if (selecting) {
        ShowActions(0, showsLocal);
        ShowCheckboxes(0);
        selecting = false;
    }
    if (panelSort != NULL && !lv_obj_has_flag(panelSort, LV_OBJ_FLAG_HIDDEN)) {
        ShowSortPanel(0);
    }
}

static void ui_event_screen_FileManage(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        if (showsLocal) {
            localShown = 0;
            keepFiles = 0;
            MarkTab(1);
            ListFiles(1, 20);
        } else {
            udiskShown = 0;
            keepFiles = 0;
            MarkTab(2);
            ListFiles(0, 20);
        }
    } else if (code == LV_EVENT_CLICKED) {
        if (selecting) {
            ShowActions(0, showsLocal);
            ShowCheckboxes(0);
            selecting = false;
        }
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        lv_timer_t *timer = lv_timer_create(PageLeft, 400, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

static void ui_event_sort(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *option = lv_event_get_user_data(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == panelSort) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:222", "close the file sort page");
            ShowSortPanel(0);
            return;
        }
        if (!IsScanned()) {
            ShowMsgbox(textNoFilesFoundInTheCurrent[GetLanguage()], NULL, 1000, lv_scr_act());
            ShowSortPanel(0);
            return;
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:234", "Change the file sort option");
        char mode = '0';
        char text[100] = {0};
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
            snprintf(text, sizeof(text), "10\t%c\t%c", showsLocal ? 'A' : 'B', sortMode);
        } else {
            if (mode == '4') {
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
            snprintf(text, sizeof(text), "10\t%c\t%c", showsLocal ? 'A' : 'B', sortMode);
        }
        CmdSend(1, text, strlen(text) + 1, 0);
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
        logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:330", "sortmode is illegal:%c", sortMode);
    }
}

static void ui_event_imageSort(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *option __attribute__((unused)) = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:340", "open the filesort page");
        ShowSortPanel(1);
    }
}

static void ui_event_buttonHome(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        HomePressed(e);
    }
}

static void ui_event_buttonMove(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        MovePressed(e);
    }
}

static void ui_event_buttonSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        SettingsPressed(e);
    }
}

static void ui_event_buttonService(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        ServicePressed(e);
    }
}

static void ui_event_tab(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    const char *tab = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (selecting) {
            ShowActions(0, showsLocal);
            ShowCheckboxes(0);
            selecting = false;
        }
        if (strcmp(tab, "1") == 0) {
            LocalPressed(e);
            MarkTab(1);
        } else if (strcmp(tab, "2") == 0) {
            UsbPressed(e);
            MarkTab(2);
        } else {
            PrintedPressed(e);
        }
    }
}

static void ui_event_entry(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SHORT_CLICKED) {
        EntryPressed(e);
    }
    if (code == LV_EVENT_LONG_PRESSED) {
        EntryHeld(e);
    }
}

static void ui_event_panelPrevious(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PreviousPressed(e);
    }
}

static void ui_event_panelNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        NextPressed(e);
    }
}

static void ui_event_buttonCopy(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CopyPressed(e);
    }
}

static void ui_event_buttonDelete(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        DeletePressed(e);
    }
}

void ui_screen_FileManage_screen_init(void)
{
    ui_screen_FileManage = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_FileManage, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    panelNavigation = lv_obj_create(ui_screen_FileManage);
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
    lv_obj_set_style_border_width(buttonHome, 2, LV_PART_MAIN | LV_STATE_PRESSED);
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
    lv_obj_set_height(imageFiles, LV_SIZE_CONTENT);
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
    panelTabs = lv_obj_create(ui_screen_FileManage);
    lv_obj_set_width(panelTabs, 720);
    lv_obj_set_height(panelTabs, 50);
    lv_obj_set_x(panelTabs, 80);
    lv_obj_set_y(panelTabs, 0);
    lv_obj_clear_flag(panelTabs, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelTabs, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelTabs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelTabs, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelTabs, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_pad_all(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(panelTabs, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panelTabs, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(panelTabs, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageLocalLeft = lv_img_create(panelTabs);
    char pathLeft[256] = {0};
    snprintf(pathLeft, sizeof(pathLeft), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageLocalLeft, pathLeft);
    lv_obj_set_width(imageLocalLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLocalLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageLocalLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLocalLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelLocal = lv_obj_create(panelTabs);
    lv_obj_set_width(panelLocal, 161);
    lv_obj_set_height(panelLocal, 46);
    lv_obj_add_flag(panelLocal, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelLocal, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelLocal, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelLocal, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(panelLocal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(panelLocal, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelLocal, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelLocal, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLocal = lv_label_create(panelLocal);
    lv_obj_set_width(labelLocal, LV_SIZE_CONTENT);
    lv_obj_set_height(labelLocal, 35);
    lv_obj_align(labelLocal, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelLocal, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelLocal, textLocal[language]);
    imageLocalRight = lv_img_create(panelTabs);
    char pathRight[256] = {0};
    snprintf(pathRight, sizeof(pathRight), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageLocalRight, pathRight);
    lv_obj_set_width(imageLocalRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageLocalRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageLocalRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageLocalRight, LV_OBJ_FLAG_SCROLLABLE);
    imageUsbLeft = lv_img_create(panelTabs);
    memset(pathLeft, 0, sizeof(pathLeft));
    snprintf(pathLeft, sizeof(pathLeft), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imageUsbLeft, pathLeft);
    lv_obj_set_width(imageUsbLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imageUsbLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageUsbLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageUsbLeft, LV_OBJ_FLAG_SCROLLABLE);
    panelUsb = lv_obj_create(panelTabs);
    lv_obj_set_width(panelUsb, 161);
    lv_obj_set_height(panelUsb, 46);
    lv_obj_add_flag(panelUsb, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panelUsb, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelUsb, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUsb, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(panelUsb, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(panelUsb, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(panelUsb, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelUsb, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelUsb, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUsb = lv_label_create(panelUsb);
    lv_obj_set_width(labelUsb, LV_SIZE_CONTENT);
    lv_obj_set_height(labelUsb, 35);
    lv_obj_align(labelUsb, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelUsb, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelUsb, textUSB[language]);
    imageUsbRight = lv_img_create(panelTabs);
    memset(pathRight, 0, sizeof(pathRight));
    snprintf(pathRight, sizeof(pathRight), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imageUsbRight, pathRight);
    lv_obj_set_width(imageUsbRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imageUsbRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imageUsbRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageUsbRight, LV_OBJ_FLAG_SCROLLABLE);
    imagePrintedLeft = lv_img_create(panelTabs);
    memset(pathLeft, 0, sizeof(pathLeft));
    snprintf(pathLeft, sizeof(pathLeft), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TilteLeftstyle.png");
    lv_img_set_src(imagePrintedLeft, pathLeft);
    lv_obj_set_width(imagePrintedLeft, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePrintedLeft, LV_SIZE_CONTENT);
    lv_obj_add_flag(imagePrintedLeft, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imagePrintedLeft, LV_OBJ_FLAG_SCROLLABLE);
    buttonPrinted = lv_btn_create(panelTabs);
    lv_obj_set_width(buttonPrinted, 161);
    lv_obj_set_height(buttonPrinted, 46);
    lv_obj_set_style_radius(buttonPrinted, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPrinted, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonPrinted, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonPrinted, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPrinted, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonPrinted, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrinted = lv_label_create(buttonPrinted);
    lv_obj_set_width(labelPrinted, LV_SIZE_CONTENT);
    lv_obj_set_height(labelPrinted, 35);
    lv_obj_align(labelPrinted, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_text(labelPrinted, textPrinted[language]);
    imagePrintedRight = lv_img_create(panelTabs);
    memset(pathRight, 0, sizeof(pathRight));
    snprintf(pathRight, sizeof(pathRight), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "TitleRightstyle.png");
    lv_img_set_src(imagePrintedRight, pathRight);
    lv_obj_set_width(imagePrintedRight, LV_SIZE_CONTENT);
    lv_obj_set_height(imagePrintedRight, LV_SIZE_CONTENT);
    lv_obj_add_flag(imagePrintedRight, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imagePrintedRight, LV_OBJ_FLAG_SCROLLABLE);
    panelContent = lv_obj_create(ui_screen_FileManage);
    lv_obj_set_width(panelContent, 720);
    lv_obj_set_height(panelContent, 430);
    lv_obj_set_x(panelContent, 80);
    lv_obj_set_y(panelContent, 50);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelContent, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelEntries = lv_obj_create(panelContent);
    lv_obj_set_width(panelEntries, 696);
    lv_obj_set_height(panelEntries, 406);
    lv_obj_align(panelEntries, LV_ALIGN_CENTER, 0, 0);
    lv_obj_clear_flag(panelEntries, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelEntries, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelEntries, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelEntries, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelEntries, LV_OBJ_FLAG_EVENT_BUBBLE);
    signed char n = 0;
    entries[n++] = FileEntryCreate(panelEntries, -8, -13, ui_event_entry);
    entries[n++] = FileEntryCreate(panelEntries, 162, -13, ui_event_entry);
    entries[n++] = FileEntryCreate(panelEntries, 332, -13, ui_event_entry);
    entries[n++] = FileEntryCreate(panelEntries, 503, -13, ui_event_entry);
    entries[n++] = FileEntryCreate(panelEntries, -8, 186, ui_event_entry);
    entries[n++] = FileEntryCreate(panelEntries, 162, 186, ui_event_entry);
    entries[n++] = FileEntryCreate(panelEntries, 332, 186, ui_event_entry);
    entries[n++] = FileEntryCreate(panelEntries, 503, 186, ui_event_entry);
    labelNothingHere = lv_label_create(panelEntries);
    lv_obj_set_width(labelNothingHere, LV_SIZE_CONTENT);
    lv_obj_set_height(labelNothingHere, 36);
    lv_obj_set_align(labelNothingHere, LV_ALIGN_CENTER);
    lv_label_set_text(labelNothingHere, textNothingHere_1[language]);
    lv_obj_add_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_color(labelNothingHere, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNothingHere, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNothingHere, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNothingHere, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_long_mode(labelNothingHere, LV_LABEL_LONG_SCROLL_CIRCULAR);
    panelPrevious = lv_obj_create(panelContent);
    lv_obj_set_width(panelPrevious, 70);
    lv_obj_set_height(panelPrevious, 70);
    lv_obj_align(panelPrevious, LV_ALIGN_TOP_LEFT, 645, 270);
    lv_obj_clear_flag(panelPrevious, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPrevious, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPrevious, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPrevious, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPrevious, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPrevious, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelPrevious, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelPrevious, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelPrevious, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(panelPrevious, &ui_img_shared_68x68_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelPrevious, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_bg_img_opa(panelPrevious, 190, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelNext = lv_obj_create(panelContent);
    lv_obj_set_width(panelNext, 70);
    lv_obj_set_height(panelNext, 70);
    lv_obj_align(panelNext, LV_ALIGN_BOTTOM_LEFT, 645, -6);
    lv_obj_clear_flag(panelNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNext, 32, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNext, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNext, 150, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelNext, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelNext, lv_color_hex(0x232527), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelNext, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelNext, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelNext, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_bg_img_src(panelNext, &ui_img_shared_68x68_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelNext, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_bg_img_opa(panelNext, 190, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageSort = lv_img_create(panelContent);
    lv_obj_set_width(imageSort, 68);
    lv_obj_set_height(imageSort, 68);
    lv_obj_align(imageSort, LV_ALIGN_TOP_LEFT, 645, 108);
    lv_obj_add_flag(imageSort, LV_OBJ_FLAG_CLICKABLE);
    char pathSort[256] = {0};
    snprintf(pathSort, sizeof(pathSort), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "SortIcon.png");
    lv_img_set_src(imageSort, pathSort);
    panelSort = lv_obj_create(ui_screen_FileManage);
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
    lv_obj_align(imageSizeArrow, LV_ALIGN_TOP_LEFT, 241, 81);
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
    lv_obj_align(imageTimeArrow, LV_ALIGN_TOP_LEFT, 241, 81);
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
    lv_obj_align(panelActions, LV_ALIGN_TOP_RIGHT, -3, 60);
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
    lv_label_set_text(labelCopy, textCopyToUSB[language]);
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
    lv_obj_add_event_cb(buttonHome, ui_event_buttonHome, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonMove, ui_event_buttonMove, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_buttonService, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(panelLocal, ui_event_tab, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(panelUsb, ui_event_tab, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(buttonPrinted, ui_event_tab, LV_EVENT_ALL, "3");
    lv_obj_add_event_cb(panelPrevious, ui_event_panelPrevious, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(panelNext, ui_event_panelNext, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonCopy, ui_event_buttonCopy, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonDelete, ui_event_buttonDelete, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_FileManage, ui_event_screen_FileManage, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(checkboxName, ui_event_sort, LV_EVENT_ALL, "0");
    lv_obj_add_event_cb(checkboxSize, ui_event_sort, LV_EVENT_ALL, "1");
    lv_obj_add_event_cb(checkboxTime, ui_event_sort, LV_EVENT_ALL, "2");
    lv_obj_add_event_cb(imageTimeArrow, ui_event_sort, LV_EVENT_ALL, "3");
    lv_obj_add_event_cb(imageSizeArrow, ui_event_sort, LV_EVENT_ALL, "4");
    lv_obj_add_event_cb(panelSort, ui_event_sort, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(imageSort, ui_event_imageSort, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_img_opa(imageLocalLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageLocalRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imagePrintedLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imagePrintedRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageUsbLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_opa(imageUsbRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    MarkTab(1);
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
        ShowSideBar();
    }
}

void FileManageLoad(void)
{
    if (currentView == 1) {
        if (!SubDirIsLocal() && !systemState.udisk) {
            FileManageSetView(0);
            FileManageSetRefresh(0);
            showsLocal = 1;
            lv_disp_load_scr(ui_screen_FileManage);
        } else {
            SubDirLoad();
        }
    } else if (currentView == 2) {
        PrintHistoryLoad();
    } else {
        lv_disp_load_scr(ui_screen_FileManage);
    }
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

static void ColorTabs(bool local)
{
    if (panelUsb != NULL) {
        lv_obj_set_style_bg_color(panelUsb, local ? lv_color_hex(0x121212) : lv_color_hex(0x232426),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(panelUsb, local ? lv_color_hex(0x6A707D) : lv_color_hex(0xFFFFFF),
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (panelLocal != NULL) {
        lv_obj_set_style_bg_color(panelLocal, local ? lv_color_hex(0x232426) : lv_color_hex(0x121212),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(panelLocal, local ? lv_color_hex(0xFFFFFF) : lv_color_hex(0x6A707D),
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void LocalPressed(lv_event_t *e)
{
    (void)e;
    if (panelSort != NULL && !lv_obj_has_flag(panelSort, LV_OBJ_FLAG_HIDDEN)) {
        ShowSortPanel(0);
    }
    if (!showsLocal) {
        FileManageSetView(0);
        ListFiles(1, 20);
    } else {
        if (localShown == 0) {
            FileManageSetView(0);
            ListFiles(1, 20);
        }
        localShown = 1;
    }
}

static void UsbPressed(lv_event_t *e)
{
    (void)e;
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1067", "enter usb");
    if (panelSort != NULL && !lv_obj_has_flag(panelSort, LV_OBJ_FLAG_HIDDEN)) {
        ShowSortPanel(0);
    }
    if (showsLocal) {
        FileManageSetView(0);
        ListFiles(0, 20);
    } else {
        if (udiskShown == 0) {
            FileManageSetView(0);
            ListFiles(0, 20);
        }
        udiskShown = 1;
    }
}

static void PrintedPressed(lv_event_t *e)
{
    (void)e;
    FileManageSetView(2);
    PrintHistoryLoad();
}

static void EntryPressed(lv_event_t *e)
{
    FileEntry *entry = lv_event_get_user_data(e);
    if (entry == NULL) {
        return;
    }
    if (entry->kind == 2) {
        if (selecting) {
            return;
        }
        ShowWaiting(1);
        SubDirSetRefresh();
        SubDirLoad();
        FileManageSetView(1);
        SubDirOpen(FileEntryGetName(entry), FileEntryGetId(entry), showsLocal, 1);
    } else if (entry->kind == 1 || entry->kind == 3) {
        if (selecting) {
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
            char command[15] = {0};
            snprintf(command, sizeof(command), "10\t%d\t0", FileEntryGetId(entry));
            CmdSend(1, command, strlen(command) + 1, 0);
        } else {
            PreviewSet3mf(0);
            PreviewSetLevel(1);
            if (entry->nameLabel != NULL && entry->printTimeLabel != NULL && entry->weightLabel != NULL) {
                const char *name = FileEntryGetName(entry);
                if (showsLocal) {
                    PreviewSetFile(name, entry->printTime, entry->weight, FileEntryGetId(entry), entry->materials,
                                   entry->nozzleTemp, entry->bedTemp, 1, entry->problem);
                } else {
                    PreviewSetFile(name, entry->printTime, entry->weight, FileEntryGetId(entry), entry->materials,
                                   entry->nozzleTemp, entry->bedTemp, 2, entry->problem);
                }
            }
            ChangePage(PAGE_PREVIEW);
        }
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
    unsigned char language = GetLanguage();
    if (show) {
        lv_obj_clear_flag(panelActions, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(panelActions, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelCopy != NULL) {
        if (local) {
            lv_label_set_text(labelCopy, textCopyToUSB[language]);
        } else {
            lv_label_set_text(labelCopy, textCopyToPrinter[language]);
        }
        FitLabel(labelCopy, lv_font24.font, 0, 0, 400, 0);
        lv_obj_set_width(buttonCopy, 130);
        lv_obj_update_layout(buttonCopy);
        FitButton(buttonCopy, labelCopy, 10, 0, 130, 70);
    }
    if (labelDelete != NULL) {
        lv_label_set_text(labelDelete, textDelete[language]);
        FitLabel(labelDelete, lv_font24.font, 0, 0, 400, 0);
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

static void PreviousPressed(lv_event_t *e)
{
    (void)e;
    unsigned char language = GetLanguage();
    if (!IsScanned() || fileCount == 0) {
        ShowMsgbox(textNoFilesFoundInTheCurrent[language], NULL, 1000, lv_scr_act());
        return;
    }
    if (firstFile <= 1) {
        ShowMsgbox(textAlreadyOnTheFirstPage[language], NULL, 1000, lv_scr_act());
        return;
    }
    firstFile -= 8;
    if (firstFile <= 0) {
        firstFile = 1;
    }
    CmdGetFiles(firstFile, 8);
    if (selecting) {
        ShowActions(0, showsLocal);
        ShowCheckboxes(0);
        selecting = false;
    }
}

static void NextPressed(lv_event_t *e)
{
    (void)e;
    unsigned char language = GetLanguage();
    if (!IsScanned() || fileCount == 0) {
        ShowMsgbox(textNoFilesFoundInTheCurrent[language], NULL, 1000, lv_scr_act());
        return;
    }
    if (firstFile + 7 >= fileCount) {
        ShowMsgbox(textAlreadyOnTheLastPage[language], NULL, 1000, lv_scr_act());
        return;
    }
    firstFile += 8;
    CmdGetFiles(firstFile, 8);
    if (selecting) {
        ShowActions(0, showsLocal);
        ShowCheckboxes(0);
        selecting = false;
    }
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
            logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1305", "copy file index:%d,%d", entries[i]->id,
                     entries[i]->local);
            char number[10] = {0};
            snprintf(number, sizeof(number), "\t%d", entries[i]->id);
            strcat(&text[strlen(text)], number);
            logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1309", "copy file:%s", text);
        }
    }
    if (any) {
        if (systemState.udisk) {
            SetPrinterItem(UI_SET_START_PRINT_FILE, strlen(text), text);
        } else {
            ShowMsgbox(textOopsUSBDriveNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
        }
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1323", "key is %d", selecting);
    ShowCheckboxes(!selecting);
    ShowActions(!selecting, entries[0]->local);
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
            logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1340", "deleta file index:%d,%d", entries[i]->id,
                     entries[i]->local);
            char number[10] = {0};
            snprintf(number, sizeof(number), "\t%d", entries[i]->id);
            strcat(&text[strlen(text)], number);
            logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1344", "deleta file:%s", text);
            if (entries[i]->panel != NULL) {
                lv_obj_add_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    if (any) {
        SetPrinterItem(UI_SET_START_PRINT_FILE, strlen(text), text);
    }
    ShowCheckboxes(!selecting);
    ShowActions(!selecting, entries[0]->local);
    selecting = !selecting;
}

void FileManageSetView(int view)
{
    currentView = view;
}

static void AskForFiles(lv_timer_t *timer)
{
    (void)timer;
    ShowWaiting(1);
    sortMode = '2';
    CmdListFiles(showsLocal);
}

static void ListFiles(bool local, int delay)
{
    showsLocal = local;
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1375", "file last index %d, is local disk %d", keepFiles,
             showsLocal);
    ColorTabs(showsLocal);
    if (keepFiles != 0) {
        keepFiles = 0;
        return;
    }
    if (!showsLocal) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1386", "udisk scan flag : %d", udiskScanned);
        if (!udiskScanned) {
            if (systemState.udisk) {
                FileManageShowUdiskScan(udiskPercent);
            } else {
                FileManageShowCount(0);
            }
            return;
        }
    } else if (!localScanned) {
        FileManageShowLocalScan(localPercent);
        return;
    }
    lv_timer_t *timer = lv_timer_create(AskForFiles, delay, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

void FileManageShowCount(int count)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1418", "manager type : %d", currentView);
    if (currentView == 0) {
        ShowRootCount(count);
    } else if (currentView == 1) {
        SubDirShowCount(count);
    }
}

void FileManageShowFiles(FileInfo *files, int count)
{
    lv_img_cache_invalidate_src(NULL);
    if (currentView == 0) {
        ShowRootFiles(files, count);
    } else if (currentView == 1) {
        SubDirShowFiles(files, count);
    }
    ShowWaiting(0);
}

void FileManageShowPrintedFiles(PrintedFile *files, int count)
{
    PrintHistoryShowFiles(files, count);
}

void FileManageShowPrintedCount(int count)
{
    PrintHistoryShowCount(count);
}

static void ShowRootCount(int count)
{
    if (count <= 0) {
        logcImpl(2, "k1_horizontal_ui/ui_screen_FileManage.c:1458", "the files count < 0");
        ShowWaiting(0);
        if (labelNothingHere != NULL) {
            lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelNothingHere, textNothingHere_1[GetLanguage()]);
        }
        ShowEntries(0);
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

static void ShowRootFiles(FileInfo *files, int count)
{
    if (count <= 0 || files == NULL) {
        if (labelNothingHere != NULL) {
            lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelNothingHere, textNothingHere_1[GetLanguage()]);
        }
        ShowEntries(0);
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

void FileManageShowUdisk(bool there)
{
    if (there && systemState.udisk) {
        ShowMsgbox(textUSBDriveInserted[GetLanguage()], NULL, 2000, lv_scr_act());
    } else {
        ShowMsgbox(textUSBDriveEjected[GetLanguage()], NULL, 2000, lv_scr_act());
        if (IsFileManageShown()) {
            if (!showsLocal) {
                logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1555", "local disk page refresh files");
                ListFiles(1, 100);
                lv_event_send(panelLocal, LV_EVENT_CLICKED, "1");
            }
        } else if (IsSubDirShown()) {
            if (!SubDirIsLocal()) {
                FileManageSetView(0);
                FileManageSetRefresh(0);
                ListFiles(1, 100);
                FileManageLoad();
            }
        } else if (!showsLocal) {
            keepFiles = 0;
        }
    }
}

void FileManageShowUdiskScan(signed char percent)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1582", "udisk scan proc %d, is local %d", percent, IsLocal());
    udiskPercent = percent;
    if (percent > 99) {
        udiskScanned = 1;
        if (!IsLocal() && IsFileManageShown()) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "%s: %d%%", textFileScanningProgress[GetLanguage()], percent);
            if (labelNothingHere != NULL) {
                lv_label_set_text(labelNothingHere, text);
                lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
            }
            ListFiles(0, 20);
        }
    } else {
        if (percent <= 0) {
            return;
        }
        udiskScanned = 0;
        if (!IsLocal() && IsFileManageShown()) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "%s: %d%%", textFileScanningProgress[GetLanguage()], percent);
            if (labelNothingHere != NULL) {
                lv_label_set_text(labelNothingHere, text);
                lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
            }
            ShowEntries(0);
        }
    }
}

void FileManageShowLocalScan(signed char percent)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1624", "local disk scan proc %d, is local %d", percent,
             IsLocal());
    localPercent = percent;
    if (percent > 99) {
        localScanned = 1;
        if (IsLocal() && IsFileManageShown()) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "%s: %d%%", textFileScanningProgress[GetLanguage()], percent);
            if (labelNothingHere != NULL) {
                lv_label_set_text(labelNothingHere, text);
                lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
            }
            ListFiles(1, 20);
        }
    } else {
        if (percent <= 0) {
            return;
        }
        localScanned = 0;
        if (IsLocal() && IsFileManageShown()) {
            char text[256] = {0};
            snprintf(text, sizeof(text), "%s: %d%%", textFileScanningProgress[GetLanguage()], percent);
            if (labelNothingHere != NULL) {
                lv_label_set_text(labelNothingHere, text);
                lv_obj_clear_flag(labelNothingHere, LV_OBJ_FLAG_HIDDEN);
            }
            ShowEntries(0);
        }
    }
}

void FileManageShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelLocal != NULL) {
        lv_label_set_text(labelLocal, textLocal[language]);
        FitLabel(labelLocal, lv_font25.font, 0, 0, 360, 0);
        lv_obj_update_layout(panelLocal);
        FitButton(panelLocal, labelLocal, 5, 0, 146, 46);
    }
    if (labelUsb != NULL) {
        lv_label_set_text(labelUsb, textUSB[language]);
        FitLabel(labelUsb, lv_font25.font, 0, 0, 360, 0);
        lv_obj_update_layout(panelUsb);
        FitButton(panelUsb, labelUsb, 5, 0, 146, 46);
    }
    if (labelPrinted != NULL) {
        lv_label_set_text(labelPrinted, textPrinted[language]);
        FitLabel(labelPrinted, lv_font25.font, 0, 0, 360, 0);
        lv_obj_update_layout(buttonPrinted);
        FitButton(buttonPrinted, labelPrinted, 5, 0, 146, 46);
    }
    if (labelNothingHere != NULL) {
        lv_label_set_text(labelNothingHere, textNothingHere_1[language]);
    }
    if (labelCopy != NULL) {
        lv_label_set_text(labelCopy, textCopyToUSB[language]);
    }
    if (labelDelete != NULL) {
        lv_label_set_text(labelDelete, textDelete[language]);
    }
    if (labelSearch != NULL) {
        lv_label_set_text(labelSearch, textSearch[language]);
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
    PreviewShowLanguage();
    PrintHistoryShowLanguage();
    SubDirShowLanguage();
}

static void ReloadFiles(void)
{
    ShowWaiting(1);
    FileManageLoad();
}

static void DeleteTimedOut(lv_timer_t *timer)
{
    (void)timer;
    if (timerDelete != NULL) {
        timerDelete = NULL;
        logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1746", "del_proccess_show_timeout set NULL");
        CancelMsgbox();
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1750", "del file timeout");
}

static void CopyTimedOut(lv_timer_t *timer)
{
    (void)timer;
    if (timerCopy != NULL) {
        timerCopy = NULL;
        logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1758", "copy_proccess_show_timeout set NULL");
        CancelMsgbox();
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1762", "copy file proccess timeout");
}

void FileManageShowCopy(int percent, int what)
{
    char text[100] = {0};
    if (what == 2) {
        if (percent < 0) {
            if (timerCopy != NULL) {
                timerCopy = NULL;
            }
            if (SubDirHasCopyBox()) {
                SubDirForgetCopyBox();
            }
            if (percent == -1) {
                snprintf(text, sizeof(text), "%s", textFileCopyFailed[GetLanguage()]);
                ShowMsgbox(text, NULL, 1000, lv_layer_top());
            } else if (percent == -2) {
                snprintf(text, sizeof(text), "%s", textFileCopyFailedInsufficientStorage[GetLanguage()]);
                ShowMsgbox(text, NULL, 1000, lv_layer_top());
            } else {
                snprintf(text, sizeof(text), "%s", textFileCopyFailed[GetLanguage()]);
                ShowMsgbox(text, NULL, 1000, lv_layer_top());
            }
        } else if (percent > 100) {
            if (SubDirHasCopyBox()) {
                SubDirForgetCopyBox();
            }
            snprintf(text, sizeof(text), "%s:%d%%", textCopying[GetLanguage()], 100);
            CancelMsgbox();
            ShowMsgbox(text, NULL, 3000, lv_scr_act());
            if (timerCopy != NULL) {
                timerCopy = NULL;
            }
        } else {
            snprintf(text, sizeof(text), "%s:%d%%", textCopying[GetLanguage()], percent);
            ShowMsgbox(text, NULL, 0, lv_layer_top());
            if (timerCopy == NULL) {
                timerCopy = lv_timer_create(CopyTimedOut, 5000, NULL);
            }
            lv_timer_reset(timerCopy);
            lv_timer_set_repeat_count(timerCopy, 1);
            logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1820", "copy file proc : %d", percent);
        }
    }
    if (what == 3) {
        if (percent < 0) {
            if (timerDelete != NULL) {
                timerDelete = NULL;
            }
            if (SubDirHasCopyBox()) {
                SubDirForgetCopyBox();
            }
            snprintf(text, sizeof(text), "%s", textFailure[GetLanguage()]);
            ShowMsgbox(text, NULL, 1000, lv_layer_top());
        } else if (percent > 99) {
            if (timerDelete != NULL) {
                timerDelete = NULL;
            }
            snprintf(text, sizeof(text), "%s:%d%%", textDelete[GetLanguage()], 100);
            CancelMsgbox();
            ShowMsgbox(text, NULL, 3000, lv_scr_act());
            if (SubDirHasCopyBox()) {
                SubDirForgetCopyBox();
                if (IsSubDirShown()) {
                    SetMsgboxClosed(SubDirRefresh);
                }
            } else if (IsFileManageShown()) {
                SetMsgboxClosed(ReloadFiles);
            }
        } else {
            snprintf(text, sizeof(text), "%s:%d%%", textDelete[GetLanguage()], percent);
            ShowMsgbox(text, NULL, 0, lv_layer_top());
            if (timerDelete == NULL) {
                timerDelete = lv_timer_create(DeleteTimedOut, 5000, NULL);
            }
            lv_timer_reset(timerDelete);
            lv_timer_set_repeat_count(timerDelete, 1);
            logcImpl(1, "k1_horizontal_ui/ui_screen_FileManage.c:1886", "del file proc : %d", percent);
        }
    }
}

static bool IsLocal(void)
{
    return showsLocal;
}

void FileManageSetLocal(bool local)
{
    showsLocal = local;
}

int FileManageGetPage(void)
{
    return firstFile / 8 + 1;
}

void FileManageSetRefresh(int refresh)
{
    keepFiles = refresh;
    if (0) { /* stock has no nop at the end here */
        return;
    }
}

static void MarkTab(int which)
{
    if (which == currentTab) {
        return;
    }
    currentTab = which;
    if (tabPanel != NULL) {
        lv_obj_set_style_bg_color(tabPanel, lv_color_hex(0x121212), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLabel != NULL) {
        lv_obj_set_style_text_color(tabLabel, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLeft != NULL) {
        lv_obj_set_style_img_opa(tabLeft, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabRight != NULL) {
        lv_obj_set_style_img_opa(tabRight, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    switch (which) {
    case 3:
        tabPanel = buttonPrinted;
        tabLabel = labelPrinted;
        tabLeft = imagePrintedLeft;
        tabRight = imagePrintedRight;
        break;
    case 2:
        tabPanel = panelUsb;
        tabLabel = labelUsb;
        tabLeft = imageUsbLeft;
        tabRight = imageUsbRight;
        break;
    default:
        tabPanel = panelLocal;
        tabLabel = labelLocal;
        tabLeft = imageLocalLeft;
        tabRight = imageLocalRight;
        break;
    }
    if (tabPanel != NULL) {
        lv_obj_set_style_bg_color(tabPanel, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLabel != NULL) {
        lv_obj_set_style_text_color(tabLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabLeft != NULL) {
        lv_obj_set_style_img_opa(tabLeft, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (tabRight != NULL) {
        lv_obj_set_style_img_opa(tabRight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

int FileManageGetSortMode(void)
{
    return sortMode;
}

static void ShowEntries(bool show)
{
    for (int i = 0; i <= 7; i++) {
        if (entries[i] != NULL && entries[i]->panel != NULL) {
            if (show) {
                lv_obj_clear_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(entries[i]->panel, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

static void ListAgain(lv_timer_t *last)
{
    (void)last;
    pendingChanges--;
    if (pendingChanges != 0) {
        CmdListSortedBy(50);
        lv_timer_t *timer = lv_timer_create(ListAgain, 5000, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

void FileManageFilesChanged(bool local, bool folder)
{
    (void)folder;
    bool shown = 0;
    if (local) {
        if (currentView == 1) {
            if (!IsSubDirShown() || !SubDirIsLocal()) {
                return;
            }
            shown = 1;
        } else if (currentView == 0) {
            if (!IsFileManageShown() || !IsLocal()) {
                return;
            }
            shown = 1;
        }
    } else if (currentView == 1) {
        if (!IsSubDirShown() || SubDirIsLocal()) {
            return;
        }
        shown = 1;
    } else if (currentView == 0) {
        if (!IsFileManageShown() || IsLocal()) {
            return;
        }
        shown = 1;
    }
    if (!shown) {
        return;
    }
    if (pendingChanges == 0) {
        pendingChanges++;
        CmdListSortedBy(50);
        lv_timer_t *timer = lv_timer_create(ListAgain, 5000, NULL);
        lv_timer_set_repeat_count(timer, 1);
    } else {
        pendingChanges++;
    }
}

static bool IsFileManageShown(void)
{
    if (lv_scr_act() == ui_screen_FileManage) {
        return 1;
    }
    return 0;
}

static bool IsScanned(void)
{
    bool scanned = 1;
    if (IsLocal()) {
        if (!localScanned) {
            scanned = 0;
        }
    } else if (!udiskScanned) {
        scanned = 0;
    }
    return scanned;
}
