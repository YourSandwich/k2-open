/* The page before a print: the picture, times and colours of a file. It starts prints: "Print" checks the slots, the filament that is left and the file, and then heats and moves.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_Preview.c (0x169a48-0x171c64), 1:1 reference. GPLv3. */
#include "ui_screen_Preview.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "mystyle.h"
#include "return_nothing.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_screen_AxisMove.h"
#include "ui_screen_FileManage.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_multi_color_printer.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

/* stock puts "S:" before a path of up to 255 letters into 256 */
#pragma GCC diagnostic ignored "-Wformat-truncation"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

lv_obj_t *ui_screen_Preview = NULL;
static bool fromTopLevel = 1;
static int plateCount = 1;
static bool languageShown = 1;
static lv_obj_t *panelNavigation;
static lv_obj_t *buttonHome;
static lv_obj_t *buttonMove;
static lv_obj_t *imageFiles;
static lv_obj_t *buttonSettings;
static lv_obj_t *buttonService;
static lv_obj_t *panelBody;
static lv_obj_t *panelContent;
static lv_obj_t *panelPicture;
static lv_obj_t *imagePicture;
static lv_obj_t *panelDetails;
static lv_obj_t *labelName;
static lv_obj_t *panelLine;
static lv_obj_t *imageTime;
static lv_obj_t *labelTime;
static lv_obj_t *panelMaterial;
static lv_obj_t *labelMaterial;
static lv_obj_t *imageWeight;
static lv_obj_t *labelWeight;
static lv_obj_t *imageWeightMore;
static lv_obj_t *imageColorsArrow;
static lv_obj_t *panelColorsCover;
static lv_obj_t *panelColors;
static lv_obj_t *imageNozzle;
static lv_obj_t *labelNozzle;
static lv_obj_t *imageBed;
static lv_obj_t *labelBed;
static lv_obj_t *checkboxCalibrate;
static lv_obj_t *panelLine2;
static lv_obj_t *panelFacts;
static lv_obj_t *checkboxCfs;
static lv_obj_t *imagePlateBack;
static lv_obj_t *imagePlateOn;
static lv_obj_t *labelPlate;
static lv_obj_t *panelButtons;
static lv_obj_t *buttonBack;
static lv_obj_t *labelBack;
static lv_obj_t *buttonPrint;
static lv_obj_t *labelPrint;
static char picturePath[256];
static char fileName[63];
static unsigned short pictureStart;
static unsigned short pictureEnd;
static float pictureModelHeight;
static float pictureLayerHeight;
static int fileId;
static int fileList;
static bool is3mfFile;
static unsigned int fileProblem;

static void HomePressed(lv_event_t *e);
static void MovePressed(lv_event_t *e);
static void SettingsPressed(lv_event_t *e);
static void ServicePressed(lv_event_t *e);
static void BackPressed(lv_event_t *e);
static void PrintPressed(lv_event_t *e);
static void ShowTemps(unsigned short nozzle, char bed);
static void DeletePlateButtons(void);
static void AskAboutProblem(char problem, MsgboxAction action);
static int GetFileProblem(void);
static void SetCfsChosen(bool chosen);
static void ChooseCfsIfThere(void);
static void AskFile(void);
static bool IsCfsChosen(void);
static void PrintWithoutFilament(void);
static void PrintFromRack(void);
static void PrintFromCfs(void);
static void PrintAsChosen(void);
static void ShortageAccepted(void);
static void QuestionDeclined(void);
static void RackAccepted(void);
static void CfsAccepted(void);
static void NoFilamentAccepted(void);
static void IndexErrorClosed(void);
static void ProblemDeclined(void);
static void ProblemAccepted(void);

unsigned char PreviewIsCfsOn(void)
{
    char on = 0;
    if (CountCfsBoxes() != 0 && lv_obj_has_state(checkboxCfs, LV_STATE_CHECKED)) {
        on = 1;
    }
    return on;
}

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

static void ui_event_buttonBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        BackPressed(e);
    }
}

static void ui_event_buttonPrint(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PrintPressed(e);
    }
}

static void ui_event_imagePlate(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    void *userData = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        int way = atoi(userData);
        if (way == 1) {
            if (fileId > 1) {
                fileId--;
                lv_label_set_text_fmt(labelPlate, "%d / %d", fileId, plateCount);
                CmdGetFileDetails(fileId);
                if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
                    deviceModel == 1017 || deviceModel == 1018) {
                    ChooseCfsIfThere();
                    char text[100] = {0};
                    snprintf(text, sizeof(text), "17\t%03d", fileId);
                    GetPrinterItem(UI_GET_DEV_GCODE_FILE_PATH, strlen(text), text);
                }
                CmdGetFiles(fileId, 1);
            }
        } else if (fileId < plateCount) {
            fileId++;
            CmdGetFileDetails(fileId);
            if (deviceModel == 1013 || deviceModel == 1015 || deviceModel == 1014 || deviceModel == 1016 ||
                deviceModel == 1017 || deviceModel == 1018) {
                ChooseCfsIfThere();
                char text[100] = {0};
                snprintf(text, sizeof(text), "17\t%03d", fileId);
                GetPrinterItem(UI_GET_DEV_GCODE_FILE_PATH, strlen(text), text);
            }
            lv_label_set_text_fmt(labelPlate, "%d / %d", fileId, plateCount);
            CmdGetFiles(fileId, 1);
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:239", "change chart_file_index,cur chart_file_index:%d",
                 fileId);
    }
}

static void ui_event_checkboxCfs(lv_event_t *e)
{
    bool useCfs = 0;
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (lv_obj_has_state(checkboxCfs, LV_STATE_CHECKED)) {
            useCfs = 1;
        }
        SetCfsChosen(useCfs);
        ShowMatchPanel(panelContent, useCfs);
    }
}

static void ui_event_imageWeightMore(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (panelColorsCover != NULL) {
            lv_obj_clear_flag(panelColorsCover, LV_OBJ_FLAG_HIDDEN);
        }
        if (imageColorsArrow != NULL) {
            lv_obj_clear_flag(imageColorsArrow, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ui_event_panelColorsCover(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (panelColorsCover != NULL) {
            lv_obj_add_flag(panelColorsCover, LV_OBJ_FLAG_HIDDEN);
        }
        if (imageColorsArrow != NULL) {
            lv_obj_add_flag(imageColorsArrow, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void PrepareLoad(int unused)
{
    (void)unused;
    if (fileList != 3 && fileList != 0) {
        AskFile();
    }
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 1, "7");
}

static void ClearPage(lv_timer_t *timer)
{
    (void)timer;
    DeletePlateButtons();
    ResetGcodeColors();
    ClearCfsMatched();
    CloseSlotDialog();
    CloseSlotHint();
    if (CountCfsBoxes() != 0) {
        SetCfsChosen(1);
    }
    if (panelColorsCover != NULL) {
        lv_obj_add_flag(panelColorsCover, LV_OBJ_FLAG_HIDDEN);
    }
    if (imageColorsArrow != NULL) {
        lv_obj_add_flag(imageColorsArrow, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_add_state(checkboxCalibrate, LV_STATE_CHECKED);
    lv_obj_add_flag(imagePicture, LV_OBJ_FLAG_HIDDEN);
    ClearMatchPanel();
    HideMatchHint();
    PreviewSetFrom(0);
    fileProblem = 0;
}

static void ui_event_screen_Preview(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:332", "load preview page, is3mf %d", is3mfFile);
    } else if (code == LV_EVENT_SCREEN_UNLOAD_START) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:345", "unload preview page, is 3mf %d", is3mfFile);
        if (is3mfFile) {
            is3mfFile = 0;
            plateCount = 0;
            CmdListParentFolder(2);
            FileManageSetRefresh(0);
        }
        fileId = 0;
    } else if (code == LV_EVENT_SCREEN_UNLOADED) {
        lv_timer_t *timer = lv_timer_create(ClearPage, 300, NULL);
        lv_timer_set_repeat_count(timer, 1);
    }
}

void ui_screen_Preview_screen_init(void)
{
    ui_screen_Preview = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_screen_Preview, LV_OBJ_FLAG_SCROLLABLE);
    unsigned char language = GetLanguage();
    panelNavigation = lv_obj_create(ui_screen_Preview);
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
    lv_obj_set_style_border_color(buttonHome, lv_color_hex(0x17CC5F),
                                  LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonHome, 255, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonHome, 0, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    buttonMove = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonMove, 80);
    lv_obj_set_height(buttonMove, 96);
    lv_obj_set_x(buttonMove, -22);
    lv_obj_set_y(buttonMove, 74);
    lv_obj_add_flag(buttonMove, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonMove, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonMove, &ui_img_shared_80x96_5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonMove, lv_color_hex(0x17CC5F),
                                  LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonMove, 255, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonMove, 1, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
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
    lv_obj_set_style_border_color(buttonSettings, lv_color_hex(0x17CC5F),
                                  LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonSettings, 255, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonSettings, 1, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    buttonService = lv_btn_create(panelNavigation);
    lv_obj_set_width(buttonService, 80);
    lv_obj_set_height(buttonService, 96);
    lv_obj_set_x(buttonService, -22);
    lv_obj_set_y(buttonService, 362);
    lv_obj_add_flag(buttonService, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonService, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_img_src(buttonService, &ui_img_shared_80x96_7, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonService, lv_color_hex(0x17CC5F),
                                  LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonService, 255, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonService, 1, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    panelBody = lv_obj_create(ui_screen_Preview);
    lv_obj_set_width(panelBody, 720);
    lv_obj_set_height(panelBody, 480);
    lv_obj_set_x(panelBody, 80);
    lv_obj_set_y(panelBody, 0);
    lv_obj_clear_flag(panelBody, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBody, lv_color_hex(0x232426), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBody, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelBody, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBody, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelContent = lv_obj_create(panelBody);
    lv_obj_set_width(panelContent, 696);
    lv_obj_set_height(panelContent, 456);
    lv_obj_set_align(panelContent, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelContent, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelContent, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelContent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelContent, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelContent, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelPicture = lv_obj_create(panelContent);
    lv_obj_set_width(panelPicture, 373);
    lv_obj_set_height(panelPicture, 426);
    lv_obj_set_x(panelPicture, 8);
    lv_obj_set_y(panelPicture, 8);
    lv_obj_clear_flag(panelPicture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPicture, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPicture, lv_color_hex(0x0D0D0D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelPicture, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelPicture, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelPicture, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelPicture, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelPicture, lv_color_hex(0x17CC5F),
                                  LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelPicture, 255, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(panelPicture, 0, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(panelPicture, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_CHECKED | LV_STATE_PRESSED);
    imagePicture = lv_img_create(panelPicture);
    lv_obj_set_width(imagePicture, 300);
    lv_obj_set_height(imagePicture, 300);
    lv_obj_set_x(imagePicture, 11);
    lv_obj_set_y(imagePicture, 15);
    lv_obj_add_flag(imagePicture, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imagePicture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(imagePicture, lv_color_hex(0x070809), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(imagePicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelDetails = lv_obj_create(panelContent);
    lv_obj_set_width(panelDetails, 294);
    lv_obj_set_height(panelDetails, 426);
    lv_obj_set_x(panelDetails, 382);
    lv_obj_set_y(panelDetails, 8);
    lv_obj_clear_flag(panelDetails, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelDetails, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelDetails, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelDetails, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelDetails, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (hasCfs) {
        panelFacts = lv_obj_create(panelContent);
        lv_obj_set_width(panelFacts, 373);
        lv_obj_set_height(panelFacts, 68);
        lv_obj_set_x(panelFacts, 8);
        lv_obj_set_y(panelFacts, 370);
        lv_obj_set_style_bg_color(panelFacts, lv_color_hex(0x454850), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(panelFacts, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(panelFacts, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_border_width(panelFacts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(panelFacts, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_left(panelFacts, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_right(panelFacts, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
        labelName = lv_label_create(panelFacts);
        lv_obj_set_width(labelName, 360);
        lv_obj_set_height(labelName, 30);
        lv_obj_set_y(labelName, -15);
        lv_label_set_long_mode(labelName, LV_LABEL_LONG_DOT);
        lv_label_set_text(labelName, "");
        lv_obj_set_style_text_color(labelName, lv_color_hex(0xB5BAC3), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(labelName, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_align(labelName, LV_ALIGN_TOP_MID);
    } else {
        labelName = lv_label_create(panelDetails);
        lv_obj_set_width(labelName, 260);
        lv_obj_set_height(labelName, 70);
        lv_obj_set_x(labelName, -2);
        lv_obj_set_y(labelName, -13);
        lv_label_set_long_mode(labelName, LV_LABEL_LONG_DOT);
        lv_label_set_text(labelName, "");
        lv_obj_set_style_text_color(labelName, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_set_style_text_opa(labelName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelName, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelLine = lv_obj_create(panelDetails);
    lv_obj_set_width(panelLine, 272);
    lv_obj_set_height(panelLine, 1);
    lv_obj_set_x(panelLine, -4);
    lv_obj_set_y(panelLine, 65);
    lv_obj_clear_flag(panelLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(panelLine, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (hasCfs) {
        imageTime = lv_img_create(panelFacts);
        lv_img_set_src(imageTime, &ui_img_shared_22x22_2);
        lv_obj_set_width(imageTime, 22);
        lv_obj_set_height(imageTime, 22);
        lv_obj_set_x(imageTime, 50);
        lv_obj_set_y(imageTime, 17);
        lv_obj_add_flag(imageTime, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageTime, LV_OBJ_FLAG_SCROLLABLE);
        labelTime = lv_label_create(panelFacts);
        lv_obj_set_width(labelTime, 160);
        lv_obj_set_height(labelTime, 33);
        lv_obj_set_x(labelTime, 75);
        lv_obj_set_y(labelTime, 15);
        lv_obj_set_style_text_color(labelTime, lv_color_hex(0xB5BAC3), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        imageTime = lv_img_create(panelDetails);
        lv_img_set_src(imageTime, &ui_img_shared_22x22_2);
        lv_obj_set_width(imageTime, 22);
        lv_obj_set_height(imageTime, 22);
        lv_obj_set_x(imageTime, 0);
        lv_obj_set_y(imageTime, 153);
        lv_obj_add_flag(imageTime, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageTime, LV_OBJ_FLAG_SCROLLABLE);
        labelTime = lv_label_create(panelDetails);
        lv_obj_set_width(labelTime, 160);
        lv_obj_set_height(labelTime, 35);
        lv_obj_set_x(labelTime, 25);
        lv_obj_set_y(labelTime, 151);
        lv_obj_set_style_text_color(labelTime, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_label_set_long_mode(labelTime, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelTime, "");
    lv_obj_set_style_text_opa(labelTime, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTime, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelMaterial = lv_obj_create(panelDetails);
    if (hasCfs) {
        lv_obj_add_flag(panelMaterial, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_set_width(panelMaterial, 70);
    lv_obj_set_height(panelMaterial, 32);
    lv_obj_set_x(panelMaterial, 196);
    lv_obj_set_y(panelMaterial, 75);
    lv_obj_clear_flag(panelMaterial, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(panelMaterial, lv_color_hex(0xFA5A15), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelMaterial, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelMaterial, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelMaterial, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelMaterial = lv_label_create(panelMaterial);
    lv_obj_set_width(labelMaterial, 60);
    lv_obj_set_height(labelMaterial, 25);
    lv_obj_set_align(labelMaterial, LV_ALIGN_CENTER);
    lv_label_set_text(labelMaterial, "ABS");
    lv_obj_set_style_text_align(labelMaterial, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelMaterial, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelMaterial, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelMaterial, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (hasCfs) {
        imageWeight = lv_img_create(panelFacts);
        lv_img_set_src(imageWeight, &ui_img_shared_22x22_1);
        lv_obj_set_width(imageWeight, 22);
        lv_obj_set_height(imageWeight, 22);
        lv_obj_set_x(imageWeight, 190);
        lv_obj_set_y(imageWeight, 17);
        lv_obj_add_flag(imageWeight, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageWeight, LV_OBJ_FLAG_SCROLLABLE);
        labelWeight = lv_label_create(panelFacts);
        lv_obj_set_width(labelWeight, LV_SIZE_CONTENT);
        lv_obj_set_height(labelWeight, 35);
        lv_obj_set_x(labelWeight, 215);
        lv_obj_set_y(labelWeight, 15);
        lv_obj_set_style_text_color(labelWeight, lv_color_hex(0xB5BAC3), LV_PART_MAIN | LV_STATE_DEFAULT);
        char text[256] = {0};
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "gcode_weight_flag.png");
        imageWeightMore = lv_img_create(panelFacts);
        lv_img_set_src(imageWeightMore, text);
        lv_obj_set_width(imageWeightMore, LV_SIZE_CONTENT);
        lv_obj_set_height(imageWeightMore, LV_SIZE_CONTENT);
        lv_obj_add_flag(imageWeightMore, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageWeightMore, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_ext_click_area(imageWeightMore, 40);
        lv_obj_align_to(imageWeightMore, labelWeight, LV_ALIGN_OUT_RIGHT_MID, 5, -3);
        lv_obj_add_event_cb(imageWeightMore, ui_event_imageWeightMore, LV_EVENT_CLICKED, NULL);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "gcode_weight_dir_flag.png");
        imageColorsArrow = lv_img_create(panelBody);
        lv_img_set_src(imageColorsArrow, text);
        lv_obj_set_width(imageColorsArrow, LV_SIZE_CONTENT);
        lv_obj_set_height(imageColorsArrow, LV_SIZE_CONTENT);
        lv_obj_add_flag(imageColorsArrow, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageColorsArrow, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_align_to(imageColorsArrow, imageWeightMore, LV_ALIGN_OUT_TOP_MID, 0, -18);
        panelColorsCover = lv_obj_create(panelBody);
        lv_obj_set_width(panelColorsCover, 720);
        lv_obj_set_height(panelColorsCover, 480);
        lv_obj_set_align(panelColorsCover, LV_ALIGN_TOP_RIGHT);
        lv_obj_clear_flag(panelColorsCover, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_radius(panelColorsCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(panelColorsCover, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelColorsCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_side(panelColorsCover, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_all(panelColorsCover, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(panelColorsCover, ui_event_panelColorsCover, LV_EVENT_CLICKED, NULL);
        panelColors = lv_obj_create(panelColorsCover);
        lv_obj_clear_flag(panelColors, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(panelColors, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(panelColors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_color(panelColors, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(panelColors, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(panelColors, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_flex_align(panelColors, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        lv_obj_set_flex_flow(panelColors, LV_FLEX_FLOW_ROW_WRAP);
        lv_obj_set_style_pad_all(panelColors, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_radius(panelColors, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_x(panelColors, -315);
        lv_obj_set_y(panelColors, -94);
        lv_obj_set_align(panelColors, LV_ALIGN_BOTTOM_RIGHT);
        lv_obj_set_size(panelColors, 392, 300);
        lv_obj_set_style_pad_row(panelColors, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_pad_column(panelColors, 12, LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        imageWeight = lv_img_create(panelDetails);
        lv_img_set_src(imageWeight, &ui_img_shared_22x22_1);
        lv_obj_set_width(imageWeight, 22);
        lv_obj_set_height(imageWeight, 22);
        lv_obj_set_x(imageWeight, 0);
        lv_obj_set_y(imageWeight, 190);
        lv_obj_add_flag(imageWeight, LV_OBJ_FLAG_ADV_HITTEST);
        lv_obj_clear_flag(imageWeight, LV_OBJ_FLAG_SCROLLABLE);
        labelWeight = lv_label_create(panelDetails);
        lv_obj_set_width(labelWeight, 160);
        lv_obj_set_height(labelWeight, 35);
        lv_obj_set_x(labelWeight, 25);
        lv_obj_set_y(labelWeight, 188);
        lv_obj_set_style_text_color(labelWeight, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_label_set_long_mode(labelWeight, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelWeight, "");
    lv_obj_set_style_text_opa(labelWeight, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelWeight, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageNozzle = lv_img_create(panelDetails);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "hotendicon.png");
    lv_img_set_src(imageNozzle, text);
    lv_obj_set_width(imageNozzle, LV_SIZE_CONTENT);
    lv_obj_set_height(imageNozzle, LV_SIZE_CONTENT);
    lv_obj_set_x(imageNozzle, 0);
    lv_obj_set_y(imageNozzle, 116);
    lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNozzle, LV_OBJ_FLAG_SCROLLABLE);
    labelNozzle = lv_label_create(panelDetails);
    lv_obj_set_width(labelNozzle, 160);
    lv_obj_set_height(labelNozzle, 35);
    lv_obj_set_x(labelNozzle, 25);
    lv_obj_set_y(labelNozzle, 113);
    lv_label_set_long_mode(labelNozzle, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelNozzle, "200°C");
    lv_obj_set_style_text_color(labelNozzle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNozzle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNozzle, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageBed = lv_img_create(panelDetails);
    memset(text, 0, sizeof(text));
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "bedicon.png");
    lv_img_set_src(imageBed, text);
    lv_obj_set_width(imageBed, LV_SIZE_CONTENT);
    lv_obj_set_height(imageBed, LV_SIZE_CONTENT);
    lv_obj_set_x(imageBed, 0);
    lv_obj_set_y(imageBed, 79);
    lv_obj_add_flag(imageBed, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageBed, LV_OBJ_FLAG_SCROLLABLE);
    labelBed = lv_label_create(panelDetails);
    lv_obj_set_width(labelBed, 160);
    lv_obj_set_height(labelBed, 35);
    lv_obj_set_x(labelBed, 25);
    lv_obj_set_y(labelBed, 78);
    lv_label_set_long_mode(labelBed, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBed, "60°C");
    lv_obj_set_style_text_color(labelBed, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelBed, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBed, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (hasCfs) {
        checkboxCfs = lv_checkbox_create(panelDetails);
        lv_checkbox_set_text(checkboxCfs, textEnableCFS[GetLanguage()]);
        lv_obj_set_width(checkboxCfs, LV_SIZE_CONTENT);
        lv_obj_set_height(checkboxCfs, 32);
        lv_obj_set_x(checkboxCfs, -4);
        lv_obj_set_y(checkboxCfs, 248);
        lv_obj_add_flag(checkboxCfs, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_set_style_text_color(checkboxCfs, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(checkboxCfs, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(checkboxCfs, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(checkboxCfs, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(checkboxCfs, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_color(checkboxCfs, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_opa(checkboxCfs, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_width(checkboxCfs, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_color(checkboxCfs, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(checkboxCfs, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(checkboxCfs, 1, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(checkboxCfs, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(checkboxCfs, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(checkboxCfs, ui_event_checkboxCfs, LV_EVENT_CLICKED, NULL);
        lv_obj_update_layout(checkboxCfs);
        extern void UndeclaredCreateMatchHelp() __asm__("CreateMatchHelp");
        UndeclaredCreateMatchHelp(panelDetails);
        AlignMatchHelp(checkboxCfs, 10);
        SetCfsChosen(1);
    }
    checkboxCalibrate = lv_checkbox_create(panelDetails);
    lv_checkbox_set_text(checkboxCalibrate, textCalibration_1[language]);
    lv_obj_set_width(checkboxCalibrate, LV_SIZE_CONTENT);
    lv_obj_set_height(checkboxCalibrate, 32);
    lv_obj_set_x(checkboxCalibrate, -4);
    lv_obj_set_y(checkboxCalibrate, 284);
    lv_obj_add_flag(checkboxCalibrate, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(checkboxCalibrate, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(checkboxCalibrate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(checkboxCalibrate, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxCalibrate, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkboxCalibrate, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxCalibrate, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_opa(checkboxCalibrate, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkboxCalibrate, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_border_color(checkboxCalibrate, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(checkboxCalibrate, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(checkboxCalibrate, 1, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(checkboxCalibrate, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkboxCalibrate, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_state(checkboxCalibrate, LV_STATE_CHECKED);
    panelLine2 = lv_obj_create(panelDetails);
    lv_obj_set_width(panelLine2, 272);
    lv_obj_set_height(panelLine2, 1);
    lv_obj_set_x(panelLine2, -4);
    lv_obj_set_y(panelLine2, 325);
    lv_obj_clear_flag(panelLine2, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_border_color(panelLine2, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelLine2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelLine2, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelButtons = lv_obj_create(panelDetails);
    lv_obj_set_width(panelButtons, 294);
    lv_obj_set_height(panelButtons, 60);
    lv_obj_set_x(panelButtons, -22);
    lv_obj_set_y(panelButtons, 343);
    lv_obj_clear_flag(panelButtons, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelButtons, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelButtons, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelButtons, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(panelButtons, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonBack = lv_btn_create(panelButtons);
    lv_obj_set_width(buttonBack, 116);
    lv_obj_set_height(buttonBack, 60);
    lv_obj_set_x(buttonBack, -4);
    lv_obj_set_y(buttonBack, -22);
    lv_obj_add_flag(buttonBack, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonBack, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonBack, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonBack, lv_color_hex(0x494949), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonBack, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonBack, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonBack, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonBack, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonBack, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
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
    lv_obj_set_style_text_font(labelBack, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonPrint = lv_btn_create(panelButtons);
    lv_obj_set_width(buttonPrint, 146);
    lv_obj_set_height(buttonPrint, 60);
    lv_obj_set_x(buttonPrint, 126);
    lv_obj_set_y(buttonPrint, -22);
    lv_obj_add_flag(buttonPrint, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonPrint, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonPrint, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonPrint, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonPrint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonPrint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonPrint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonPrint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(buttonPrint, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(buttonPrint, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_width(buttonPrint, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_side(buttonPrint, LV_BORDER_SIDE_FULL, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_pad_left(buttonPrint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(buttonPrint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(buttonPrint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(buttonPrint, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelPrint = lv_label_create(buttonPrint);
    lv_obj_set_width(labelPrint, lv_pct(100));
    lv_obj_set_height(labelPrint, LV_SIZE_CONTENT);
    lv_obj_set_align(labelPrint, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelPrint, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelPrint, textPrint[language]);
    lv_obj_set_style_text_align(labelPrint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelPrint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonHome, ui_event_buttonHome, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonMove, ui_event_buttonMove, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonSettings, ui_event_buttonSettings, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonService, ui_event_buttonService, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonBack, ui_event_buttonBack, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonPrint, ui_event_buttonPrint, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(ui_screen_Preview, ui_event_screen_Preview, LV_EVENT_ALL, NULL);
    if (panelColorsCover != NULL) {
        lv_obj_add_flag(panelColorsCover, LV_OBJ_FLAG_HIDDEN);
    }
    if (imageColorsArrow != NULL) {
        lv_obj_add_flag(imageColorsArrow, LV_OBJ_FLAG_HIDDEN);
    }
}

void PreviewLoad(void)
{
    PrepareLoad(0);
    lv_img_cache_invalidate_src(NULL);
    lv_disp_load_scr(ui_screen_Preview);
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

static void BackPressed(lv_event_t *e)
{
    (void)e;
    if (hasCfs) {
        CloseSlotHint();
    }
    if (fileList != 3) {
        if (fileList == 2 && !systemState.udisk) {
            FileManageSetRefresh(0);
        } else {
            FileManageSetRefresh(FileManageGetPage());
        }
    }
    if (fromTopLevel) {
        ChangePage(PAGE_FILE_MANAGE);
    } else {
        ChangePage(PAGE_SUB_DIR);
    }
}

static void PrintWithoutFilament(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:982", "-----file_check_continue_print_extern_fila");
    bool calibrate = 0;
    if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
        calibrate = 1;
    }
    PrintHomeSetStarting();
    CmdEnableCfs(0);
    bool lowTemp = IsPrintWithPla(0);
    PrintHomeSetLowTempFilament(lowTemp);
    switch (fileList) {
    case 1:
        CmdStartPrint(fileId, 1, calibrate);
        break;
    case 2:
        CmdStartPrint(fileId, 2, calibrate);
        break;
    case 3:
        CmdStartPrint(fileId, 3, calibrate);
        break;
    default:
        break;
    }
    BlockSideBarByDialog(0);
    CloseSelftestMsgbox();
}

static void PrintFromRack(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1009", "-----file_check_continue_print_extern_unkown_fila");
    bool calibrate = 0;
    if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
        calibrate = 1;
    }
    CmdEnableCfs(0);
    bool lowTemp = IsPrintWithPla(0);
    PrintHomeSetLowTempFilament(lowTemp);
    switch (fileList) {
    case 1:
        CmdStartPrint(fileId, 1, calibrate);
        break;
    case 2:
        CmdStartPrint(fileId, 2, calibrate);
        break;
    case 3:
        CmdStartPrint(fileId, 3, calibrate);
        break;
    default:
        break;
    }
    BlockSideBarByDialog(0);
    CloseSelftestMsgbox();
}

static void PrintFromCfs(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1032", "-----file_check_continue_print_cfs_unkown_fila");
    bool calibrate = 0;
    if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
        calibrate = 1;
    }
    if (CountCfsBoxes() != 0) {
        CmdEnableCfs(1);
        SendColorMatch();
        bool lowTemp = IsPrintWithPla(1);
        PrintHomeSetLowTempFilament(lowTemp);
        switch (fileList) {
        case 1:
            CmdStartPrint(fileId, 1, calibrate);
            goto out;
        case 2:
            CmdStartPrint(fileId, 2, calibrate);
            goto out;
        case 3:
            CmdStartPrint(fileId, 3, calibrate);
            goto out;
        }
        goto out;
    }
out:;
    BlockSideBarByDialog(0);
    CloseSelftestMsgbox();
}

static void PrintAsChosen(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1061", "-----file_check_continue_print_multi_fila");
    bool useCfs = IsCfsChosen();
    if (hasCfs) {
        if (CountCfsBoxes() != 0) {
            if (useCfs != 0) {
                CmdEnableCfs(1);
                SendColorMatch();
            } else {
                CmdEnableCfs(0);
            }
        } else {
            CmdEnableCfs(0);
        }
    } else {
        CmdEnableCfs(0);
    }
    bool lowTemp = IsPrintWithPla(useCfs);
    PrintHomeSetLowTempFilament(lowTemp);
    bool calibrate = 0;
    if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
        calibrate = 1;
    }
    switch (fileList) {
    case 1:
        CmdStartPrint(fileId, 1, calibrate);
        break;
    case 2:
        CmdStartPrint(fileId, 2, calibrate);
        break;
    case 3:
        CmdStartPrint(fileId, 3, calibrate);
        break;
    default:
        break;
    }
    BlockSideBarByDialog(0);
    CloseSelftestMsgbox();
}

void PreviewPrintAnyway(void)
{
    CloseSelftestMsgbox();
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1111", "-----check_rfid_solt_continue_print");
    int problem = GetFileProblem();
    if (problem != 0 && problem != 4) {
        AskAboutProblem(problem, PrintFromCfs);
        return;
    } else {
        bool useCfs = IsCfsChosen();
        if (hasCfs) {
            if (CountCfsBoxes() != 0) {
                if (useCfs != 0) {
                    CmdEnableCfs(1);
                    SendColorMatch();
                } else {
                    CmdEnableCfs(0);
                }
            } else {
                CmdEnableCfs(0);
            }
        } else {
            CmdEnableCfs(0);
        }
        bool lowTemp = IsPrintWithPla(useCfs);
        PrintHomeSetLowTempFilament(lowTemp);
        bool calibrate = 0;
        if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
            calibrate = 1;
        }
        switch (fileList) {
        case 1:
            CmdStartPrint(fileId, 1, calibrate);
            break;
        case 2:
            CmdStartPrint(fileId, 2, calibrate);
            break;
        case 3:
            CmdStartPrint(fileId, 3, calibrate);
            break;
        default:
            break;
        }
    }
}

static void ShortageAccepted(void)
{
    CloseSelftestMsgbox();
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1166", "-----check_rfid_remain_continue_print");
    int problem = GetFileProblem();
    if (problem != 0 && problem != 4) {
        AskAboutProblem(problem, PrintFromCfs);
        return;
    } else {
        bool useCfs = IsCfsChosen();
        if (hasCfs) {
            if (CountCfsBoxes() != 0) {
                if (useCfs != 0) {
                    CmdEnableCfs(1);
                    SendColorMatch();
                } else {
                    CmdEnableCfs(0);
                }
            } else {
                CmdEnableCfs(0);
            }
        } else {
            CmdEnableCfs(0);
        }
        bool lowTemp = IsPrintWithPla(useCfs);
        PrintHomeSetLowTempFilament(lowTemp);
        bool calibrate = 0;
        if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
            calibrate = 1;
        }
        switch (fileList) {
        case 1:
            CmdStartPrint(fileId, 1, calibrate);
            break;
        case 2:
            CmdStartPrint(fileId, 2, calibrate);
            break;
        case 3:
            CmdStartPrint(fileId, 3, calibrate);
            break;
        default:
            break;
        }
    }
}

static void QuestionDeclined(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1220", "don't have material_seneor,stop print");
    CloseSelftestMsgbox();
}

static void RackAccepted(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1226", "don't have material_seneor,continue print");
    CloseSelftestMsgbox();
    if (fileList == 2 && !systemState.udisk) {
        ShowMsgbox(textTheFileDoesNotExist[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    } else if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
                deviceModel == 1017 || deviceModel == 1018) &&
               !systemState.motorLoss) {
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
    } else if (filamentSensorState == '4') {
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1248", "material_seneor state: %c", filamentSensorState);
        MsgboxAction actions[2] = {NoFilamentAccepted, QuestionDeclined};
        ShowSelftestMsgbox(textTips[GetLanguage()], textNoFilamentsDetectedContinuePrinting[GetLanguage()],
                           textResumePrinting[GetLanguage()], textStopPrinting[GetLanguage()], actions);
    } else {
        int problem = GetFileProblem();
        if (problem != 0 && problem != 4) {
            AskAboutProblem(problem, PrintFromRack);
        } else {
            char calibrate = 0;
            if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
                calibrate = 1;
            }
            CmdEnableCfs(0);
            bool lowTemp = IsPrintWithPla(0) != 0;
            PrintHomeSetLowTempFilament(lowTemp);
            switch (fileList) {
            case 1:
                CmdStartPrint(fileId, 1, calibrate);
                break;
            case 2:
                CmdStartPrint(fileId, 2, calibrate);
                break;
            case 3:
                CmdStartPrint(fileId, 3, calibrate);
                break;
            default:
                break;
            }
        }
    }
}

static void CfsAccepted(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1284", "match unkown material,continue print");
    CloseSelftestMsgbox();
    if (fileList == 2 && !systemState.udisk) {
        ShowMsgbox(textTheFileDoesNotExist[GetLanguage()], NULL, 1000, lv_scr_act());
    } else if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
                deviceModel == 1017 || deviceModel == 1018) &&
               !systemState.motorLoss) {
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
    } else {
        if (CountCfsBoxes() == 0) {
            return;
        }
        int problem = GetFileProblem();
        if (problem != 0 && problem != 4) {
            AskAboutProblem(problem, PrintFromCfs);
        } else {
            bool calibrate = 0;
            if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
                calibrate = 1;
            }
            CmdEnableCfs(1);
            SendColorMatch();
            bool lowTemp = IsPrintWithPla(1);
            PrintHomeSetLowTempFilament(lowTemp);
            switch (fileList) {
            case 1:
                CmdStartPrint(fileId, 1, calibrate);
                break;
            case 2:
                CmdStartPrint(fileId, 2, calibrate);
                break;
            case 3:
                CmdStartPrint(fileId, 3, calibrate);
                break;
            default:
                break;
            }
        }
    }
}

static void NoFilamentAccepted(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1336", "don't have material_seneor,continue print");
    CloseSelftestMsgbox();
    if (fileList == 2 && !systemState.udisk) {
        ShowMsgbox(textTheFileDoesNotExist[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    } else if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
                deviceModel == 1017 || deviceModel == 1018) &&
               !systemState.motorLoss) {
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
    } else {
        int problem = GetFileProblem();
        if (problem != 0 && problem != 4) {
            AskAboutProblem(problem, PrintWithoutFilament);
        } else {
            bool calibrate = 0;
            if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
                calibrate = 1;
            }
            PrintHomeSetStarting();
            CmdEnableCfs(0);
            bool lowTemp = IsPrintWithPla(0);
            PrintHomeSetLowTempFilament(lowTemp);
            switch (fileList) {
            case 1:
                CmdStartPrint(fileId, 1, calibrate);
                break;
            case 2:
                CmdStartPrint(fileId, 2, calibrate);
                break;
            case 3:
                CmdStartPrint(fileId, 3, calibrate);
                break;
            default:
                break;
            }
        }
    }
}

static void IndexErrorClosed(void)
{
    CloseSelftestMsgbox();
}

static void PrintPressed(lv_event_t *e)
{
    (void)e;
    if (!IsPrintIdle()) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1397",
                 "preview page:machine state is print %d,don't start the print", systemState.printState);
        ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    if (hasCfs) {
        if (IsFilamentMoving()) {
            ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 2000, lv_scr_act());
            return;
        }
    } else {
        if (AxisMoveGetFilamentAction() != 0) {
            if (AxisMoveGetFilamentAction() == 1) {
                ShowMsgbox(textLoadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            } else {
                ShowMsgbox(textUnloadingFilamentPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            }
        }
        return;
    }
    if (fileId <= 0) {
        unsigned char language = GetLanguage();
        MsgboxAction actions[2] = {IndexErrorClosed, NULL};
        ShowSelftestMsgbox(textWarning[language], textTheFileIndexIsInvalid[language], textOK_2[language], NULL,
                           actions);
        return;
    }
    if (fileList == 2 && !systemState.udisk) {
        ShowMsgbox(textTheFileDoesNotExist[GetLanguage()], NULL, 1000, lv_scr_act());
        return;
    }
    bool useCfs = IsCfsChosen();
    if (hasCfs && useCfs && CountCfsBoxes() != 0) {
        if (CheckSlotsChosen() != 0) {
            return;
        }
        signed char result = CheckSlots();
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1450", "--------res %0x", result);
        if ((result & 1) != 0) {
            ShowMsgbox(textEmptySlotDetectedUnableToPrint[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        } else if ((result & 4) != 0) {
            int language = GetLanguage();
            MsgboxAction actions[2] = {CloseSelftestMsgbox, NULL};
            ShowSelftestMsgbox(textTips[language], textCFSFilamentAndTheFileDont[language], textOK_2[language], NULL,
                               actions);
            return;
        } else if ((result & 2) != 0) {
            unsigned char language = GetLanguage();
            MsgboxAction actions[2] = {QuestionDeclined, CfsAccepted};
            ShowSelftestMsgbox(textTips[language], textUndefinedFilamentToCFSSlotMappings[language],
                               textCancel_1[language], textOK_2[language], actions);
            return;
        }
    }
    if (!useCfs || CountCfsBoxes() == 0) {
        int result = CheckRackMaterial();
        if ((result & 4) != 0) {
            logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1479", "--------------match extern mater failed");
            int language = GetLanguage();
            MsgboxAction actions[2] = {CloseSelftestMsgbox, NULL};
            ShowSelftestMsgbox(textTips[language], textSpoolHolderFilamentAndTheFile[language], textOK_2[language],
                               NULL, actions);
            return;
        } else if ((result & 2) != 0) {
            MsgboxAction actions[2] = {RackAccepted, QuestionDeclined};
            ShowSelftestMsgbox(textTips[GetLanguage()], textFilamentUnknownTapConfirmToContinue[GetLanguage()],
                               textOK_2[GetLanguage()], textCancel_1[GetLanguage()], actions);
            return;
        }
        if (filamentSensorState == '4') {
            logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1496", "material_seneor state: %c", filamentSensorState);
            MsgboxAction actions[2] = {NoFilamentAccepted, QuestionDeclined};
            ShowSelftestMsgbox(textTips[GetLanguage()], textNoFilamentsDetectedContinuePrinting[GetLanguage()],
                               textResumePrinting[GetLanguage()], textStopPrinting[GetLanguage()], actions);
            return;
        }
    }
    if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1014 || deviceModel == 1015 ||
         deviceModel == 1017 || deviceModel == 1018) &&
        !systemState.motorLoss) {
        ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
        return;
    }
    if (hasCfs && useCfs && CountCfsBoxes() != 0) {
        GcodeColor *colors = GetGcodeColors();
        unsigned char count = CountGcodeColors();
        if (count != 0 && colors != NULL) {
            const char *letters[4] = {"A", "B", "C", "D"};
            bool isShort = false;
            bool refillFound = false;
            bool shortSlots[16] = {0};
            bool refillSlots[16] = {0};
            char shortList[256] = {0};
            char refillList[256] = {0};
            int shortCount = 0;
            int refillCount = 0;
            for (int i = 0; i <= 15; i++) {
                GcodeColor *color = &colors[i];
                if (color == NULL || color->used == 0 || color->weight <= 0.0) {
                    continue;
                }
                unsigned char position = color->position;
                if (!IsCfsPosition(position)) {
                    continue;
                }
                CfsSlot *slot = GetCfsSlot(position);
                if (slot == NULL || slot->official != 1) {
                    continue;
                }
                int left = slot->percent * 10;
                if (left < (int)color->weight) {
                    isShort = true;
                    if (!shortSlots[position]) {
                        shortSlots[position] = true;
                        if (shortCount > 0) {
                            strcat(shortList, ",");
                        }
                        char name[16] = {0};
                        snprintf(name, sizeof(name), "%d%s", (unsigned char)((unsigned int)position >> 2) + 1,
                                 letters[position & 3]);
                        strcat(shortList, name);
                        shortCount++;
                        logcImpl(2, "k1_horizontal_ui/ui_screen_Preview.c:1607",
                                 "RFID耗材余量不足: channel=%s, need=%dg, available=%dg", name, (int)color->weight,
                                 left);
                    }
                }
            }
            if (isShort) {
                bool autoRefill = IsAutoRefillOn();
                if (autoRefill) {
                    int groupCount = GetAutoRefillCount();
                    RefillItem *groups = GetAutoRefillItems();
                    if (groupCount > 0 && groups != NULL) {
                        for (int i = 0; i < groupCount && !refillFound; i++) {
                            if (groups[i].positions == NULL) {
                                continue;
                            }
                            int members = groups[i].positions[0];
                            bool hasShort = false;
                            for (int j = 1; j <= members; j++) {
                                unsigned char position = groups[i].positions[j];
                                if (position <= 15 && shortSlots[position]) {
                                    hasShort = true;
                                    break;
                                }
                            }
                            if (!hasShort) {
                                continue;
                            }
                            for (int j = 1; j <= members; j++) {
                                unsigned char position = groups[i].positions[j];
                                if (position > 15 || shortSlots[position]) {
                                    continue;
                                }
                                CfsSlot *slot = GetCfsSlot(position);
                                if (slot == NULL) {
                                    continue;
                                }
                                if (slot->state != 0 && slot->scrap == 0) {
                                    refillFound = true;
                                    if (!refillSlots[position]) {
                                        refillSlots[position] = true;
                                        if (refillCount > 0) {
                                            strcat(refillList, ",");
                                        }
                                        char name[16] = {0};
                                        snprintf(name, sizeof(name), "%d%s", (unsigned char)(position >> 2) + 1,
                                                 letters[position & 3]);
                                        strcat(refillList, name);
                                        refillCount++;
                                    }
                                }
                            }
                        }
                    }
                }
                char title[64] = {0};
                char text[512] = {0};
                if (!autoRefill) {
                    snprintf(title, sizeof(title), "%s", textOopsTheresNotEnoughFilaments[GetLanguage()]);
                    snprintf(text, sizeof(text), textTheChannelSpoolMayNotBe_1[GetLanguage()], shortList);
                } else if (refillFound) {
                    snprintf(title, sizeof(title), "%s", textSpoolForAutoFillDetected[GetLanguage()]);
                    snprintf(text, sizeof(text), textTheChannelSpoolMayNotBe_3[GetLanguage()], shortList, refillList);
                } else {
                    snprintf(title, sizeof(title), "%s", textSpoolForAutoFillUndetected[GetLanguage()]);
                    snprintf(text, sizeof(text), textTheChannelSpoolMayNotBe_2[GetLanguage()], shortList);
                }
                MsgboxAction actions[2] = {ShortageAccepted, QuestionDeclined};
                ShowSelftestMsgbox(title, text, textResumePrinting[GetLanguage()], textCancel_1[GetLanguage()],
                                   actions);
                return;
            }
            logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1690", "所有RFID耗材余量充足");
        }
    }
    int problem = GetFileProblem();
    if (problem != 0 && problem != 4) {
        AskAboutProblem(problem, PrintAsChosen);
        return;
    }
    if (hasCfs) {
        if (CountCfsBoxes() != 0) {
            if (useCfs) {
                CmdEnableCfs(1);
                SendColorMatch();
            } else {
                CmdEnableCfs(0);
            }
        } else {
            CmdEnableCfs(0);
        }
    } else {
        CmdEnableCfs(0);
    }
    bool lowTemp = IsPrintWithPla(useCfs);
    PrintHomeSetLowTempFilament(lowTemp);
    char calibrate = 0;
    if (lv_obj_has_state(checkboxCalibrate, LV_STATE_CHECKED)) {
        calibrate = 1;
    }
    switch (fileList) {
    case 1:
        CmdStartPrint(fileId, 1, calibrate);
        break;
    case 2:
        CmdStartPrint(fileId, 2, calibrate);
        break;
    case 3:
        CmdStartPrint(fileId, 3, calibrate);
        break;
    default:
        break;
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1743", "start print form preview");
}

void PreviewSetFile(const char *name, unsigned int printTime, unsigned int weight, int id, const char *materials,
                    int nozzleTemp, int bedTemp, int list, int problem)
{
    if (name == NULL) {
        printTime = 0;
        weight = 0;
        id = -1;
    }
    if (labelWeight != NULL) {
        lv_label_set_text_fmt(labelWeight, "%dg", weight);
        if (CountWeightedColors() == 0) {
            if (imageWeightMore != NULL) {
                lv_obj_add_flag(imageWeightMore, LV_OBJ_FLAG_HIDDEN);
            }
        } else if (imageWeightMore != NULL) {
            lv_obj_clear_flag(imageWeightMore, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (labelName != NULL) {
        if (name == NULL) {
            lv_label_set_text(labelName, "");
            fileName[0] = '\0';
        } else {
            lv_label_set_text(labelName, name);
            strncpy(fileName, name, 63);
        }
    }
    if (labelTime != NULL) {
        int seconds = printTime;
        char text[10] = {0};
        sprintf(text, "%dmin", seconds / 60);
        lv_label_set_text(labelTime, text);
    }
    if (labelMaterial != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1797", "the filament type is %s.", materials);
        if (*materials != '\0') {
            lv_obj_clear_flag(panelMaterial, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelMaterial, materials);
        } else {
            lv_obj_add_flag(panelMaterial, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelMaterial, "");
        }
    }
    ShowTemps(nozzleTemp, bedTemp);
    fileId = id;
    fileList = list;
    fileProblem = problem;
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:1813", "end preview page");
}

void PreviewSetPicture(const char *picture, unsigned short startPixel, unsigned short endPixel, float modelHeight,
                       float layerHeight)
{
    if (picture != NULL) {
        memset(picturePath, 0, 256);
        strncpy(picturePath, picture, 255);
    } else {
        memset(picturePath, 0, 256);
    }
    pictureStart = startPixel;
    pictureEnd = endPixel;
    pictureModelHeight = modelHeight;
    pictureLayerHeight = layerHeight;
    if (picturePath[0] != '\0') {
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s:%s", "S", picturePath);
        lv_img_set_src(imagePicture, text);
    } else {
        lv_img_set_src(imagePicture, &ui_img_shared_300x300);
    }
    lv_obj_clear_flag(imagePicture, LV_OBJ_FLAG_HIDDEN);
}

static void ShowTemps(unsigned short nozzle, char bed)
{
    char text[10] = {0};
    if (labelBed != NULL) {
        if (bed != 0) {
            sprintf(text, "%d°C", bed);
            lv_label_set_text(labelBed, text);
            lv_obj_clear_flag(labelBed, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(imageBed, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(labelBed, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(imageBed, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (labelNozzle != NULL) {
        if (nozzle != 0) {
            memset(text, 0, sizeof(text));
            sprintf(text, "%d°C", nozzle);
            lv_label_set_text(labelNozzle, text);
            lv_obj_clear_flag(labelNozzle, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(imageNozzle, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(labelNozzle, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(imageNozzle, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void PreviewSetLevel(bool on)
{
    fromTopLevel = on;
}

void PreviewShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (checkboxCalibrate != NULL) {
        lv_checkbox_set_text(checkboxCalibrate, textCalibration_1[language]);
    }
    if (labelBack != NULL) {
        lv_label_set_text(labelBack, textBack[language]);
    }
    if (labelPrint != NULL) {
        lv_label_set_text(labelPrint, textPrint[language]);
    }
    languageShown = 1;
    if (hasCfs && checkboxCfs != NULL) {
        lv_checkbox_set_text(checkboxCfs, textEnableCFS[language]);
        lv_obj_update_layout(checkboxCfs);
        AlignMatchHelp(checkboxCfs, 10);
    }
}

void PreviewShowCopy(int percent)
{
    char text[100] = {0};
    if (percent < 0) {
        if (percent == -1) {
            snprintf(text, sizeof(text), "%s", textFileCopyFailed[GetLanguage()]);
            ShowMsgbox(text, NULL, 1000, lv_scr_act());
        }
        if (percent == -2) {
            snprintf(text, sizeof(text), "%s", textFileCopyFailedInsufficientStorage[GetLanguage()]);
            ShowMsgbox(text, NULL, 1000, lv_scr_act());
        } else {
            snprintf(text, sizeof(text), "%s", textFileCopyFailed[GetLanguage()]);
            ShowMsgbox(text, NULL, 1000, lv_scr_act());
        }
    } else if (percent > 99) {
        snprintf(text, sizeof(text), "%s:%d%%", textCopying[GetLanguage()], percent);
        ShowMsgbox(text, NULL, 1000, lv_scr_act());
    } else {
        snprintf(text, sizeof(text), "%s:%d%%", textCopying[GetLanguage()], percent);
        ShowMsgbox(text, NULL, 0, lv_scr_act());
    }
}

void PreviewShowDetails(bool found, FileDetails details)
{
    if (!found) {
        ShowMsgbox(textNothingHere_2[GetLanguage()], NULL, 1000, lv_scr_act());
    } else {
        PreviewSetFile(details.name, atoi(details.printTime), atoi(details.weight), atoi(details.id), details.materials,
                       atoi(details.nozzleTemp) / 100, atoi(details.bedTemp) / 100, 3, details.problem);
        PreviewSetPicture(details.picture, 0, 300, 0.0f, 0.0f);
        PreviewSetLevel(1);
        ChangePage(PAGE_PREVIEW);
    }
}

static void CreatePlateButtons(void)
{
    char text[256] = {0};
    if (imagePlateBack == NULL) {
        imagePlateBack = lv_img_create(panelPicture);
        lv_obj_set_width(imagePlateBack, LV_SIZE_CONTENT);
        lv_obj_set_height(imagePlateBack, LV_SIZE_CONTENT);
        lv_obj_align(imagePlateBack, LV_ALIGN_LEFT_MID, 0, 0);
        lv_obj_add_flag(imagePlateBack, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(imagePlateBack, 100);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "auto_refill_prev_page.png");
        lv_img_set_src(imagePlateBack, text);
        lv_obj_add_event_cb(imagePlateBack, ui_event_imagePlate, LV_EVENT_CLICKED, "1");
    }
    if (imagePlateOn == NULL) {
        imagePlateOn = lv_img_create(panelPicture);
        lv_obj_set_width(imagePlateOn, LV_SIZE_CONTENT);
        lv_obj_set_height(imagePlateOn, LV_SIZE_CONTENT);
        lv_obj_align(imagePlateOn, LV_ALIGN_RIGHT_MID, 10, 0);
        lv_obj_add_flag(imagePlateOn, LV_OBJ_FLAG_CLICKABLE);
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "auto_refill_next_page.png");
        lv_img_set_src(imagePlateOn, text);
        lv_obj_set_ext_click_area(imagePlateOn, 100);
        lv_obj_add_event_cb(imagePlateOn, ui_event_imagePlate, LV_EVENT_CLICKED, "2");
    }
    if (labelPlate == NULL) {
        labelPlate = lv_label_create(panelPicture);
        lv_obj_set_width(labelPlate, LV_SIZE_CONTENT);
        lv_obj_set_height(labelPlate, LV_SIZE_CONTENT);
        lv_obj_align(labelPlate, LV_ALIGN_BOTTOM_MID, 0, -50);
        lv_obj_set_style_text_align(labelPlate, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(labelPlate, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(labelPlate, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(labelPlate, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (imagePlateBack != NULL) {
        lv_obj_add_flag(imagePlateBack, LV_OBJ_FLAG_HIDDEN);
    }
    if (imagePlateOn != NULL) {
        lv_obj_add_flag(imagePlateOn, LV_OBJ_FLAG_HIDDEN);
    }
    if (labelPlate != NULL) {
        lv_obj_add_flag(labelPlate, LV_OBJ_FLAG_HIDDEN);
    }
}

static void DeletePlateButtons(void)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:2025", "del 3mfbtn");
    if (imagePlateBack != NULL) {
        lv_obj_del(imagePlateBack);
        imagePlateBack = NULL;
    }
    if (imagePlateOn != NULL) {
        lv_obj_del(imagePlateOn);
        imagePlateOn = NULL;
    }
    if (labelPlate != NULL) {
        lv_obj_del(labelPlate);
        labelPlate = NULL;
    }
    fileId = 0;
    plateCount = fileId;
}

void PreviewSetPlateCount(int count)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:2049", "setgcodeindex_3mf index:%d", count);
    plateCount = count;
    fileId = 1;
    if (labelPlate != NULL) {
        lv_label_set_text_fmt(labelPlate, "%d / %d", fileId, plateCount);
        lv_obj_clear_flag(labelPlate, LV_OBJ_FLAG_HIDDEN);
    }
    if (plateCount > 1) {
        if (imagePlateBack != NULL) {
            lv_obj_clear_flag(imagePlateBack, LV_OBJ_FLAG_HIDDEN);
        }
        if (imagePlateOn != NULL) {
            lv_obj_clear_flag(imagePlateOn, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (is3mfFile && lv_scr_act() != ui_screen_Preview) {
        ChangePage(PAGE_PREVIEW);
    }
}

void PreviewSetFrom(unsigned int list)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:2076", "set printform: %d", list);
    fileList = list;
}

void PreviewSet3mf(bool is3mf)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:2082", "set current path is 3mf state:%d", is3mf);
    is3mfFile = is3mf;
    if (is3mfFile) {
        CreatePlateButtons();
    }
}

bool PreviewIs3mf(void)
{
    return is3mfFile;
}

void PreviewShowPlate(char *name, unsigned int printTime, unsigned int weight, int problem)
{
    fileProblem = problem;
    if (labelName != NULL && name != NULL) {
        char *point = strrchr(name, '.');
        if (point != NULL) {
            *point = '\0';
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:2102", "change the preview filename:%s", name);
        lv_label_set_text(labelName, name);
    }
    if (labelWeight != NULL) {
        lv_label_set_text_fmt(labelWeight, "%dg", weight);
        if (CountWeightedColors() == 0) {
            if (imageWeightMore != NULL) {
                lv_obj_add_flag(imageWeightMore, LV_OBJ_FLAG_HIDDEN);
            }
        } else if (imageWeightMore != NULL) {
            lv_obj_clear_flag(imageWeightMore, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (labelTime != NULL) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_Preview.c:2124", "change the preview totle_time:%dmin", printTime / 60);
        lv_label_set_text_fmt(labelTime, "%dmin", printTime / 60);
    }
}

void PreviewShowWeight(void)
{
    if (panelColors == NULL || imageColorsArrow == NULL) {
        return;
    }
    int weight = GetGcodeWeight();
    char text[20] = {0};
    snprintf(text, sizeof(text), "%dg", weight);
    if (labelWeight != NULL) {
        lv_label_set_text(labelWeight, text);
    }
    if (weight > 0) {
        if (hasCfs && labelWeight != NULL) {
            if (imageWeightMore != NULL && labelWeight != NULL) {
                lv_obj_align_to(imageWeightMore, labelWeight, LV_ALIGN_OUT_RIGHT_MID, 5, -3);
            }
            if (imageColorsArrow != NULL && imageWeightMore != NULL) {
                lv_obj_align_to(imageColorsArrow, imageWeightMore, LV_ALIGN_OUT_TOP_MID, 0, -18);
            }
            if (imageWeightMore != NULL) {
                lv_obj_clear_flag(imageWeightMore, LV_OBJ_FLAG_HIDDEN);
            }
        }
    } else {
        if (imageWeightMore != NULL) {
            lv_obj_add_flag(imageWeightMore, LV_OBJ_FLAG_HIDDEN);
        }
        return;
    }
    extern int UndeclaredDrawGcodeColors() __asm__("DrawGcodeColors");
    int count = UndeclaredDrawGcodeColors(panelColors);
    int rows = count / 4;
    if ((count & 3) != 0) {
        rows++;
    }
    unsigned int columns = count % 4;
    if (count > 3) {
        columns = 4;
    }
    int width = 88;
    int height = 55;
    int unusedGap __attribute__((unused)) = 12;
    int margin = 24;
    int rowGap = 12;
    int columnGap = 12;
    int panelHeight = margin + (height * rows + rowGap * (rows - 1));
    int panelWidth = width * columns + columnGap * (columns - 1);
    if (columns == 1) {
        panelWidth += 20;
    } else if (columns == 2) {
        panelWidth += 15;
    } else if (columns == 3) {
        panelWidth += 10;
    } else {
        panelWidth += 5;
    }
    lv_obj_set_width(panelColors, panelWidth);
    lv_obj_set_height(panelColors, panelHeight);
    if (columns == 1) {
        lv_coord_t arrowX = lv_obj_get_x(imageColorsArrow);
        lv_obj_set_x(panelColors, width / 2 + arrowX - 720);
    } else {
        lv_obj_set_x(panelColors, -315);
    }
}

static void ProblemDeclined(void)
{
    BlockSideBarByDialog(0);
    CloseSelftestMsgbox();
}

static void ProblemAccepted(void)
{
    BlockSideBarByDialog(0);
    CloseSelftestMsgbox();
}

static void AskAboutProblem(char problem, MsgboxAction action)
{
    unsigned char language = GetLanguage();
    int which = problem;
    MsgboxAction actions[2] = {ProblemAccepted, ProblemDeclined};
    if (action != NULL) {
        actions[0] = action;
    }
    switch (which) {
    case 1:
        BlockSideBarByDialog(1);
        ShowSelftestMsgbox(textTips[language], textTheFileWasNotGeneratedBy[language], textResumePrinting[language],
                           textCancel_1[language], actions);
        break;
    case 2:
        BlockSideBarByDialog(1);
        ShowSelftestMsgbox(textTips[language], textTheSlicerDoesNotMatchThe[language], textResumePrinting[language],
                           textCancel_1[language], actions);
        break;
    case 3:
        BlockSideBarByDialog(1);
        ShowSelftestMsgbox(textTips[language], textTheNozzleDiameterInTheFile[language], textResumePrinting[language],
                           textCancel_1[language], actions);
        break;
    case 5:
    case 6:
        BlockSideBarByDialog(1);
        ShowSelftestMsgbox(textTips[language], textThePrintingTemperatureIsAboveThe[language],
                           textResumePrinting[language], textCancel_1[language], actions);
        break;
    default:
        break;
    }
}

static int GetFileProblem(void)
{
    return fileProblem;
}

static void SetCfsChosen(bool chosen)
{
    if (checkboxCfs != NULL) {
        if (chosen) {
            if (!lv_obj_has_state(checkboxCfs, LV_STATE_CHECKED)) {
                lv_obj_add_state(checkboxCfs, LV_STATE_CHECKED);
            }
        } else if (lv_obj_has_state(checkboxCfs, LV_STATE_CHECKED)) {
            lv_obj_clear_state(checkboxCfs, LV_STATE_CHECKED);
        }
        HideMatchHelp(chosen);
    }
}

lv_obj_t *PreviewGetMatchPanel(void)
{
    return panelContent;
}

static void ChooseCfsIfThere(void)
{
    if (hasCfs) {
        bool there = 0;
        if (CountCfsBoxes() != 0) {
            there = 1;
        }
        SetCfsChosen(there);
    }
}

static void AskFile(void)
{
    CmdGetFileDetails(fileId);
    if (deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
        deviceModel == 1017 || deviceModel == 1018) {
        ChooseCfsIfThere();
        char text[100] = {0};
        snprintf(text, sizeof(text), "17\t%03d", fileId);
        GetPrinterItem(UI_GET_DEV_GCODE_FILE_PATH, strlen(text), text);
    }
    if (is3mfFile) {
        CmdGetFiles(fileId, fileId);
    }
}

static bool IsCfsChosen(void)
{
    char chosen = 0;
    LV_UNUSED(chosen);
    if (checkboxCfs != NULL && lv_obj_has_state(checkboxCfs, LV_STATE_CHECKED) && lv_obj_is_visible(checkboxCfs)) {
        chosen = 1;
    }
    RETURN_NOTHING;
}
