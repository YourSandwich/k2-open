/* The CFS and the spool holder: slots, humidity, refill, settings. The page loads and unloads filament: it heats, moves and cuts.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_multi_color_box.c (0x19c310-0x1be838), 1:1 reference. GPLv3. */
#include "ui_screen_multi_color_box.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "mystyle.h"
#include "return_nothing.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_AutoDrySetting.h"
#include "ui_screen_AxisMove.h"
#include "ui_Screen_MachineRFID_Test.h"
#include "ui_Screen_ManualDrySetting.h"
#include "ui_screen_material_info.h"
#include "ui_screen_multi_color_common.h"
#include "ui_screen_multi_color_printer.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Widgets.h"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"
/* and "%RH" in a format, which the C library prints as it stands. */
#pragma GCC diagnostic ignored "-Wformat"

#define PI 3.1415

#define IS_MATERIAL_KNOWN(slot) ((slot)->state == 2 || ((slot)->state == 1 && (slot)->editState == 1))

/* The rings of the refill dialog: lines from the middle of a disc of 190 pixels to its edge, one per slot, and between
 * them the names of the slots. Degrees count from the right, against the clock. Stock has a function per number of slots. */
#define RING_BEGIN(degrees)                                                                                            \
    lv_draw_line_dsc_t line;                                                                                           \
    lv_draw_line_dsc_init(&line);                                                                                      \
    line.color = lv_color_hex(ContrastRgb(color.full));                                                                \
    float angle = (degrees) * PI / 180;                                                                                \
    int edgeX = cos(angle) * radius + 95;                                                                              \
    int edgeY = 95 - sin(angle) * radius;                                                                              \
    lv_point_t points[2] = {0};                                                                                        \
    points[0].x = 95;                                                                                                  \
    points[0].y = 95;                                                                                                  \
    points[1].x = edgeX;                                                                                               \
    points[1].y = edgeY;                                                                                               \
    lv_canvas_draw_line(canvas, points, 2, &line)

#define RING_LINE(degrees)                                                                                             \
    angle = (degrees) * PI / 180;                                                                                      \
    edgeX = cos(angle) * radius + 95;                                                                                  \
    edgeY = 95 - sin(angle) * radius;                                                                                  \
    points[1].x = edgeX;                                                                                               \
    points[1].y = edgeY;                                                                                               \
    lv_canvas_draw_line(canvas, points, 2, &line)

#define RING_TEXT(index) snprintf(text, sizeof(text), "%d%c", positions[index] / 4 + 1, positions[index] % 4 + 'A')

#define RING_NAMES(size)                                                                                               \
    lv_draw_label_dsc_t label;                                                                                         \
    lv_draw_label_dsc_init(&label);                                                                                    \
    float inner __attribute__((unused)) = radius - 30;                                                                 \
    label.font = size.font;                                                                                            \
    label.color = lv_color_hex(ContrastRgb(color.full));                                                               \
    label.bidi_dir = LV_BASE_DIR_AUTO;                                                                                 \
    char text[8] = {0};                                                                                                \
    RING_TEXT(0);                                                                                                      \
    int width;                                                                                                         \
    int height;                                                                                                        \
    GetTextSize(text, label.font, &width, &height);                                                                    \
    float middle;                                                                                                      \
    int x;                                                                                                             \
    int y

/* Where the text at `degrees` goes, moved by a part of its width and height. */
#define RING_PLACE(degrees, moveX, moveY)                                                                              \
    middle = (degrees) * PI / 180;                                                                                     \
    x = cos(middle) * radius + 95 moveX;                                                                               \
    y = 95 - sin(middle) * radius moveY

#define RING_NAME(index, degrees, moveX, moveY)                                                                        \
    RING_PLACE(degrees, moveX, moveY);                                                                                 \
    RING_TEXT(index);                                                                                                  \
    lv_canvas_draw_text(canvas, x, y, 40, &label, text)

static int unusedHeat __attribute__((unused)) = 240;
static int moveStep = 3;
static unsigned char readPosition = 255;
static unsigned char movePosition = 255;
static unsigned char isCfsOn = 1;
static char needsRefillText = 1;
static int filamentWidth = 64;
static lv_coord_t coreWidth = 16;
static int slotNumbers[4] = {0, 1, 2, 3};
static lv_obj_t *tagReadLabel;
static lv_obj_t *tagReadGif;
static lv_timer_t *tagReadTimer;
static void *unused1 __attribute__((unused));
static lv_obj_t *refillDialog;
static lv_obj_t *refillTitle;
static lv_obj_t *refillArea;
static lv_obj_t *refillText;
static lv_obj_t *refillPrevious;
static lv_obj_t *refillNext;
static lv_obj_t *boxWindow;
static lv_obj_t *boxPanel;
static lv_obj_t *humidityImage;
static lv_obj_t *humidityLabel;
static lv_obj_t *humidityBar;
static lv_obj_t *introPanel;
static lv_obj_t *introLabel;
static lv_obj_t *slotArea;
static lv_obj_t *slotRow;
static void *unused2 __attribute__((unused));
static lv_obj_t *boxTabs;
static lv_obj_t *rackPanel;
static lv_obj_t *rackTitle;
static lv_obj_t *nozzleImage;
static lv_obj_t *unloadButton;
static lv_obj_t *unloadLabel;
static lv_obj_t *loadButton;
static lv_obj_t *loadLabel;
static lv_obj_t *hintPanel;
static lv_obj_t *hintDot;
static lv_obj_t *hintLabel;
static lv_obj_t *settingsImage;
static lv_obj_t *plainRow;
static lv_obj_t *refillButton;
static lv_obj_t *humidityButton;
static lv_obj_t *proLine;
static lv_obj_t *proRow;
static lv_obj_t *proRefillButton;
static lv_obj_t *leftChamber;
static lv_obj_t *leftHumidityImage;
static lv_obj_t *leftHumidity;
static lv_obj_t *leftLine;
static lv_obj_t *leftDryImage;
static lv_obj_t *leftTemp;
static lv_obj_t *rightChamber;
static lv_obj_t *rightHumidityImage;
static lv_obj_t *rightHumidity;
static lv_obj_t *rightLine;
static lv_obj_t *rightDryImage;
static lv_obj_t *rightTemp;
static lv_obj_t *hubButton;
static lv_obj_t *guideButton;
static lv_obj_t *guideLabel;
static lv_obj_t *settingsPanel;
static lv_obj_t *settingsTitle;
static lv_obj_t *settingSwitches[5];
static lv_obj_t *settingTitles[5];
static lv_obj_t *settingTexts[5];
static lv_obj_t *settingsBackButton;
static lv_obj_t *settingsBackLabel;
static lv_obj_t *homeBoxes;
static lv_obj_t *homeRack;
static lv_obj_t *smallBoxes;
static lv_obj_t *dialogHumidityImage;
static lv_obj_t *dialogHumidity;
static lv_obj_t *dialogCurrent;
static lv_obj_t *hubLights[5];
static bool isRackChosen;
static volatile bool isHeating;
static short nozzleTemp;
static short nozzleTarget;
static unsigned char shownBox;
static unsigned char chosenPosition;
static bool unused3 __attribute__((unused));
static bool isRefillOn;
static unsigned char refillPage;
static unsigned char refillCount;
static RefillItem *refillItems;
static lv_obj_t *guideDialog;
static lv_obj_t *guideLoad;
static lv_obj_t *guideLoadTitle;
static lv_obj_t *guideLoadImage;
static lv_obj_t *guideBoxImage;
static lv_obj_t *guideFilament;
static lv_obj_t *guideIndicator;
static lv_obj_t *guideBlackButton;
static lv_obj_t *guideStep1;
static lv_obj_t *guideStep2;
static lv_obj_t *guideLights;
static lv_obj_t *guideLightsTitle;
static lv_obj_t *guideLightsImage;
static lv_obj_t *guideWhiteOn;
static lv_obj_t *guideWhiteFlashing;
static lv_obj_t *guideRedOn;
static lv_obj_t *guideWhiteOnText;
static lv_obj_t *guideWhiteFlashingText;
static lv_obj_t *guideRedOnText;
static lv_obj_t *guideControl;
static lv_obj_t *guideControlTitle;
static lv_obj_t *guideControlImage;
static lv_obj_t *guideRefresh;
static lv_obj_t *guideColorType;
static lv_obj_t *guideConnected;
static lv_obj_t *guideEdit;
static lv_obj_t *guideClimate;
static lv_obj_t *guideClimateDot;
static lv_obj_t *guideClimateDown;
static lv_obj_t *guideClimateLine;
static lv_obj_t *guideShown;
/* the pictures of the refill dialog */
static void *unused4 __attribute__((unused));
static lv_color_t firstRing[LV_CANVAS_BUF_SIZE_TRUE_COLOR(190, 190)];
static lv_color_t secondRing[LV_CANVAS_BUF_SIZE_TRUE_COLOR(190, 190)];
static lv_color_t thirdRing[LV_CANVAS_BUF_SIZE_TRUE_COLOR(190, 190)];
static char unused5[1155208] __attribute__((unused));
static unsigned char isDryingNext;
static bool unused6 __attribute__((unused));
static bool unused7 __attribute__((unused));
static bool unused8 __attribute__((unused));
static void *unused9 __attribute__((unused));
static bool wasMoving;

static void ShowHubDialog(void);
static void SetRackClickable(char on);
static void ShowHumidity(char humidity);
static void ShowHintPanel(void);
static void ShowSettingsLanguage(void);
static int ui_event_openSettings(lv_event_t *e);
static void CreateSettings(lv_obj_t *parent);
static bool ShowGuide(int page, char isPro);
static void DeleteHomeRack(void);
static void DeleteSmallBoxes(void);
static void ShowDialogHumidity(char humidity);
static void ShowChambersDrying(char leftDries, char rightDries);
static void ShowProRow(char isPro);
static void ShowChambers(CfsBox *box);
static void ForgetMovePosition(void);
static void ShowRefillDialog(lv_obj_t *parent);
static void DrawRefillPage(void);
static void AlignSettings(void);
static void EndMove(lv_timer_t *timer);
static bool IsBoxEmpty(unsigned char index);
static bool IsPositionEmpty(unsigned char position);
static void ForgetTabPictures(CfsSlot *slot);
static lv_color_t HumidityColor(unsigned char humidity);
static void SetChosenMaterial(void);
static void CloseQuestion(void);

static void ui_event_slotMaterial(lv_event_t *e)
{
    CfsSlot *slot = lv_event_get_user_data(e);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:201", "show material edit_status %d",
                 slot->editState);
        if (slot->editState != 0) {
            char mayEdit = 1;
            if (slot->isRack == 0) {
                isRackChosen = false;
                chosenPosition = (slot->position & 3) + shownBox * 4;
            } else {
                isRackChosen = true;
                chosenPosition = 254;
            }
            ColorBoxMarkRack();
            if ((!IsPrintIdle() || IsPrintResuming()) && slot->inPrint != 0)
                mayEdit = 0;
            if (moveStep == 0) {
                if (isRackChosen) {
                    if (movePosition != 255 && movePosition == 254)
                        mayEdit = 0;
                } else if (movePosition != 255 && movePosition == chosenPosition) {
                    mayEdit = 0;
                }
            }
            if (tagReadTimer != NULL && !isRackChosen && readPosition != 255 && readPosition == chosenPosition)
                mayEdit = 0;
            if (mayEdit != 0) {
                ShowMaterialEdit(boxWindow, slot);
            } else if (IsPrintRunning() || IsPrintResuming()) {
                ShowMaterialInfo(boxWindow, slot, textCantSetFilamentInformationDuringPrinting[GetLanguage()]);
                LV_UNUSED(0);
            } else {
                ShowMaterialInfo(boxWindow, slot, textSettingFilamentInformationDuringOperationIs[GetLanguage()]);
            }
        } else {
            if (slot->isRack == 0) {
                isRackChosen = false;
                chosenPosition = (slot->position & 3) + shownBox * 4;
                ColorBoxMarkRack();
            }
            ShowMaterialInfo(boxWindow, slot, textRFIDFilamentInformationCannotBeModified[GetLanguage()]);
        }
    }
}

void ColorBoxStopTagRead(void)
{
    if (tagReadTimer != NULL) {
        DeleteObj(&tagReadGif);
        DeleteObj(&tagReadLabel);
        lv_timer_del(tagReadTimer);
        tagReadTimer = NULL;
        readPosition = 255;
    }
}

static bool IsTagReading(void)
{
    if (tagReadTimer != NULL)
        return true;
    return false;
}

static void EndTagRead(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    ColorBoxStopTagRead();
}

static void StartTagRead(lv_obj_t *parent, unsigned int slot)
{
    CfsBox *box = GetCfsBox(shownBox);
    if (box == NULL || slot > 3)
        return;
    const char *letters[4] = {"A", "B", "C", "D"};
    char text[8] = {0};
    if (tagReadTimer != NULL)
        return;
    readPosition = (box->number + 63) * 4 + slot;
    SendRefreshRfidCmd(box->number, slot);
    tagReadGif = lv_gif_create(parent);
    lv_obj_set_pos(tagReadGif, 0, 0);
    lv_obj_set_width(tagReadGif, 47);
    lv_obj_set_height(tagReadGif, 47);
    lv_obj_set_align(tagReadGif, LV_ALIGN_CENTER);
    tagReadTimer = lv_timer_create(EndTagRead, 50000, NULL);
    lv_timer_set_repeat_count(tagReadTimer, 1);
    lv_obj_t *label = lv_label_create(tagReadGif);
    lv_obj_set_width(label, LV_SIZE_CONTENT);
    lv_obj_set_height(label, LV_SIZE_CONTENT);
    lv_obj_set_align(label, LV_ALIGN_CENTER);
    snprintf(text, sizeof(text), "%d%s", box->number, letters[slot]);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (chosenPosition == shownBox * 4 + slot) {
        lv_gif_set_src(tagReadGif, &ui_img_multi_color_box_47x47_1);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_gif_set_src(tagReadGif, &ui_img_multi_color_box_47x47_3);
        lv_obj_set_style_text_color(label, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static void ui_event_slotNumber(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    int *slot = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        isRackChosen = false;
        chosenPosition = shownBox * 4 + *slot;
        ColorBoxMarkRack();
        if (moveStep == 0) {
            ShowMsgbox(textExtrusionOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (!IsNotPrinting()) {
            ShowMsgbox(textPrintingInProgressUnableToPerform[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (tagReadTimer != NULL) {
            ShowMsgbox(textPreloadingOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char isLoaded = 0;
        for (int i = 0; i <= 3; i++) {
            CfsBox *box = GetCfsBox(i);
            if (box == NULL || box->present == 0)
                continue;
            for (int j = 0; j <= 3; j++) {
                if (box->slots[j].loaded != 0) {
                    isLoaded = 1;
                    break;
                }
            }
            if (isLoaded != 0)
                break;
        }
        if (isLoaded != 0) {
            ShowMsgbox(textCFSHubInUsePleaseUnload[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (filamentSensorState == '1') {
            ShowMsgbox(textExtruderOccupiedPreLoadingCannotProceed[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        StartTagRead(target, *slot);
    }
}

static int ui_event_guideButton(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED && shownBox <= 3) {
        CfsBox *box = GetCfsBox(shownBox);
        if (box != NULL)
            ShowGuide(0, box->isPro != 0);
    }
}

static void SendRackLoad(void)
{
    CfsSlot *rack = GetRackSlot();
    char text[20] = {0};
    snprintf(text, sizeof(text), "1%d", rack->minTemp + 10);
    SetPrinterItem(UI_SET_IN_AND_OUT_MATERIAL, strlen(text), text);
}

static void SendRackUnload(void)
{
    CfsSlot *rack = GetRackSlot();
    char text[20] = {0};
    snprintf(text, sizeof(text), "2%d", rack->minTemp + 10);
    SetPrinterItem(UI_SET_IN_AND_OUT_MATERIAL, strlen(text), text);
}

static void ui_event_loadButton(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    char text[60] = {0};
    if (code == LV_EVENT_CLICKED) {
        if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
             deviceModel == 1017 || deviceModel == 1018) &&
            !systemState.motorLoss) {
            ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
            return;
        }
        if (CountCfsBoxes() != 0) {
            if (!IsCfsEnabled()) {
                isRackChosen = true;
                ColorBoxMarkRack();
                CfsSlot *rack = GetRackSlot();
                if (rack->state == 1 && rack->editState != 1) {
                    unsigned char language = GetLanguage();
                    MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                    ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                       textCancel_3[language], textSetNow[language], actions);
                } else if (IsFilamentMissing()) {
                    ShowMsgbox(textPleaseInsertFilament[GetLanguage()], NULL, 2000, lv_scr_act());
                } else {
                    ColorBoxBlockButtons(true);
                    SendRackLoad();
                    movePosition = 254;
                }
            } else if (isRackChosen) {
                CfsSlot *rack = GetRackSlot();
                if (rack->state == 1 && rack->editState != 1) {
                    unsigned char language = GetLanguage();
                    MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                    ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                       textCancel_3[language], textSetNow[language], actions);
                } else if (IsFilamentMissing()) {
                    ShowMsgbox(textPleaseInsertFilament[GetLanguage()], NULL, 2000, lv_scr_act());
                } else {
                    ColorBoxBlockButtons(true);
                    SendRackLoad();
                    movePosition = 254;
                }
            } else {
                CfsSlot *slot = GetCfsSlot(chosenPosition);
                const char *slotName = CfsSlotName(chosenPosition);
                if (slotName != NULL && slot != NULL && slot->state != 0) {
                    if (slot->state == 1 && slot->editState != 1) {
                        unsigned char language = GetLanguage();
                        MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                        ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                           textCancel_3[language], textSetNow[language], actions);
                    } else {
                        ColorBoxBlockButtons(true);
                        snprintf(text, sizeof(text), "1%d\t100\t300\t0\t%s\t", slot->minTemp + 10, slotName);
                        SetPrinterItem(UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL, strlen(text), text);
                        movePosition = chosenPosition;
                    }
                }
            }
        } else {
            isRackChosen = true;
            ColorBoxMarkRack();
            CfsSlot *rack = GetRackSlot();
            if (rack->state == 1 && rack->editState != 1) {
                unsigned char language = GetLanguage();
                MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                   textCancel_3[language], textSetNow[language], actions);
            } else if (IsFilamentMissing()) {
                ShowMsgbox(textPleaseInsertFilament[GetLanguage()], NULL, 2000, lv_scr_act());
            } else {
                ColorBoxBlockButtons(true);
                SendRackLoad();
                movePosition = 254;
            }
        }
    }
}

static void SetChosenMaterial(void)
{
    CfsSlot *slot = NULL;
    char isInBox = 1;
    if (isRackChosen) {
        slot = GetRackSlot();
        isInBox = 0;
    } else {
        slot = GetCfsSlot(chosenPosition);
    }
    if (slot != NULL) {
        char mayEdit = 1;
        if ((IsPrintRunning() || IsPrintResuming()) && slot->inPrint != 0)
            mayEdit = 0;
        if (moveStep == 0) {
            if (isRackChosen) {
                if (movePosition != 255 && movePosition == 254)
                    mayEdit = 0;
            } else if (movePosition != 255 && movePosition == chosenPosition) {
                mayEdit = 0;
            }
        }
        if (tagReadTimer != NULL && isInBox != 0 && readPosition != 255 && chosenPosition == readPosition)
            mayEdit = 0;
        if (mayEdit != 0) {
            ShowMaterialEdit(boxWindow, slot);
        } else if (IsPrintRunning() || IsPrintResuming()) {
            ShowMaterialInfo(boxWindow, slot, textCantSetFilamentInformationDuringPrinting[GetLanguage()]);
        } else {
            ShowMaterialInfo(boxWindow, slot, textSettingFilamentInformationDuringOperationIs[GetLanguage()]);
        }
    }
    CloseSelftestMsgbox();
}

static void CloseQuestion(void)
{
    CloseSelftestMsgbox();
}

static void ui_event_unloadButton(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    char text[30] = {0};
    if (code == LV_EVENT_CLICKED) {
        if ((deviceModel == 1013 || deviceModel == 1016 || deviceModel == 1015 || deviceModel == 1014 ||
             deviceModel == 1017 || deviceModel == 1018) &&
            !systemState.motorLoss) {
            ShowMsgbox(textMotorInitializationFailed[GetLanguage()], NULL, 1000, lv_layer_top());
            return;
        }
        if (CountCfsBoxes() != 0) {
            if (!IsCfsEnabled()) {
                isRackChosen = true;
                ColorBoxMarkRack();
                CfsSlot *rack = GetRackSlot();
                if (rack->state == 1 && rack->editState != 1) {
                    unsigned char language = GetLanguage();
                    MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                    ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                       textCancel_3[language], textSetNow[language], actions);
                } else {
                    ColorBoxBlockButtons(true);
                    SendRackUnload();
                    movePosition = 254;
                }
            } else if (isRackChosen) {
                CfsSlot *rack = GetRackSlot();
                if (rack->state == 1 && rack->editState != 1) {
                    unsigned char language = GetLanguage();
                    MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                    ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                       textCancel_3[language], textSetNow[language], actions);
                } else {
                    ColorBoxBlockButtons(true);
                    SendRackUnload();
                    movePosition = 254;
                }
            } else {
                CfsSlot *slot = GetCfsSlot(chosenPosition);
                const char *slotName = CfsSlotName(chosenPosition);
                if (slot != NULL && slot->state != 0) {
                    if (slot->state == 1 && slot->editState != 1) {
                        unsigned char language = GetLanguage();
                        MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                        ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                           textCancel_3[language], textSetNow[language], actions);
                    } else {
                        ColorBoxBlockButtons(true);
                        snprintf(text, sizeof(text), "2%d\t60\t300\t%s\t", slot->minTemp + 10,
                                 slotName != NULL && *slotName != '\0' ? slotName : "");
                        SetPrinterItem(UI_SET_IN_AND_OUT_MULTI_COLOR_MATERIAL, strlen(text), text);
                        movePosition = chosenPosition;
                    }
                }
            }
        } else {
            isRackChosen = true;
            ColorBoxMarkRack();
            CfsSlot *rack = GetRackSlot();
            if (rack->state == 1 && rack->editState != 1) {
                unsigned char language = GetLanguage();
                MsgboxAction actions[2] = {CloseQuestion, SetChosenMaterial};
                ShowSelftestMsgbox(textTips[language], textUnknownFilamentDetectedPleaseSetFilament[language],
                                   textCancel_3[language], textSetNow[language], actions);
            } else {
                ColorBoxBlockButtons(true);
                SendRackUnload();
                movePosition = 254;
            }
        }
    }
}

static void ui_event_rack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        isRackChosen = true;
        chosenPosition = 254;
        ColorBoxMarkRack();
    }
}

void ColorBoxMarkSlot(unsigned char box, signed char slot)
{
    unsigned char i = 0;
    unsigned char index = box <= 3 ? box : 0;
    CfsSlot *item = NULL;
    CfsBox *info = GetCfsBox(index);
    if (info == NULL || info->present == 0)
        return;
    for (i = 0; i <= 3; i++) {
        item = &info->slots[i];
        if (slot < 0) {
            if (item->objects.numberLabel != NULL) {
                lv_obj_set_style_text_color(item->objects.numberLabel, lv_color_hex(0x83868B),
                                            LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (item->objects.typeLabel != NULL) {
                lv_obj_set_style_text_color(item->objects.typeLabel, lv_color_hex(0x83868B),
                                            LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (item->objects.numberBox != NULL)
                lv_img_set_src(item->objects.numberBox, &ui_img_multi_color_box_47x47_2);
            if (item->objects.ring != NULL)
                lv_obj_clear_state(item->objects.ring, LV_STATE_CHECKED);
            continue;
        }
        if ((slot / 4) == box && (slot % 4) == i) {
            if (item->objects.numberLabel != NULL) {
                lv_obj_set_style_text_color(item->objects.numberLabel, lv_color_hex(0xFFFFFF),
                                            LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (item->objects.typeLabel != NULL) {
                lv_obj_set_style_text_color(item->objects.typeLabel, lv_color_hex(0xFFFFFF),
                                            LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (item->objects.numberBox != NULL)
                lv_img_set_src(item->objects.numberBox, &ui_img_multi_color_box_47x47_4);
            if (item->objects.ring != NULL)
                lv_obj_add_state(item->objects.ring, LV_STATE_CHECKED);
            if (slot == ColorBoxGetSlot()) {
                if (item->state == 0) {
                    ColorBoxBlockButtons(true);
                } else {
                    ColorBoxSetStep(moveStep);
                }
            }
        } else {
            if (item->objects.numberLabel != NULL) {
                lv_obj_set_style_text_color(item->objects.numberLabel, lv_color_hex(0x83868B),
                                            LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (item->objects.typeLabel != NULL) {
                lv_obj_set_style_text_color(item->objects.typeLabel, lv_color_hex(0x83868B),
                                            LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (item->objects.numberBox != NULL)
                lv_img_set_src(item->objects.numberBox, &ui_img_multi_color_box_47x47_2);
            if (item->objects.ring != NULL)
                lv_obj_clear_state(item->objects.ring, LV_STATE_CHECKED);
        }
    }
}

void ColorBoxMarkRack(void)
{
    CfsSlot *rack = GetRackSlot();
    if (rack == NULL)
        return;
    if (isRackChosen) {
        if (rackTitle != NULL)
            lv_obj_set_style_text_color(rackTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (rack->objects.typeLabel != NULL) {
            lv_obj_set_style_text_color(rack->objects.typeLabel, lv_color_hex(0xFFFFFF),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        if (rack->objects.ring != NULL)
            lv_obj_add_state(rack->objects.ring, LV_STATE_CHECKED);
        ColorBoxMarkSlot(shownBox, -1);
        ColorBoxSetStep(moveStep);
    } else {
        if (rackTitle != NULL)
            lv_obj_set_style_text_color(rackTitle, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
        if (rack->objects.typeLabel != NULL) {
            lv_obj_set_style_text_color(rack->objects.typeLabel, lv_color_hex(0x83868B),
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        if (rack->objects.ring != NULL)
            lv_obj_clear_state(rack->objects.ring, LV_STATE_CHECKED);
        ColorBoxMarkSlot(shownBox, chosenPosition);
        ColorBoxSetStep(moveStep);
    }
}

unsigned char ColorBoxGetBox(void)
{
    return shownBox;
}

int ColorBoxGetSlot(void)
{
    return chosenPosition;
}

static void ui_event_slot(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    int *index = lv_event_get_user_data(e);
    lv_obj_t *parent __attribute__((unused)) = lv_obj_get_parent(target);
    int unusedZero __attribute__((unused)) = 0;
    if (code == LV_EVENT_CLICKED) {
        char position = *index + shownBox * 4;
        CfsSlot *slot = GetCfsSlot(position);
        if (slot->state == 0)
            return;
        if (position == chosenPosition && chosenPosition != 0)
            return;
        isRackChosen = false;
        chosenPosition = position;
        ColorBoxMarkSlot(shownBox, chosenPosition);
        ColorBoxMarkRack();
        if (slot != NULL) {
            if (slot->state == 0) {
                ColorBoxBlockButtons(true);
            } else {
                ColorBoxSetStep(moveStep);
            }
        }
    }
}

static void ui_event_humidity(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        CfsBox *box = GetCfsBox(shownBox);
        if (box != NULL)
            ShowHumidityDialog(box->humidity, 0);
    }
}

static void ui_event_chamber(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:972", "----cur select box: %d", shownBox);
        CfsBox *box = GetCfsBox(shownBox);
        if (box != NULL) {
            const char *chamber = lv_event_get_user_data(e);
            if (chamber != NULL) {
                logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:979", "----cur strCabin: %s", chamber);
                char isLeft = 0;
                if (strcmp(chamber, "LEFT") == 0)
                    isLeft = 1;
                if (ManualDrySettingOpen(box->number, isLeft))
                    ChangePage(42);
            }
        }
    }
}

static void ui_event_hubButton(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        if (shownBox > 3 || CountCfsBoxes() == 0)
            return;
        CfsBox *box = GetCfsBox(shownBox);
        ShowHubDialog();
        CmdGetCfsSensors(box->number);
    }
}

void ShowHumidityDialog(unsigned char humidity, unsigned char toDry)
{
    isDryingNext = toDry;
    lv_color_t back = lv_color_hex(0x29292C);
    lv_obj_t *back2 = CreatePanel(lv_layer_top(), 0, 0, 800, 480, LV_PART_MAIN | LV_STATE_DEFAULT,
                                  lv_color_hex(0x000000), 239, 0);
    lv_obj_set_style_radius(back2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(back2, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back2, NULL, LV_EVENT_CLICKED, NULL);
    lv_obj_t *dialog = CreatePanel(back2, 20, 30, 760, 420, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(dialog, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(dialog, (void *)ui_event_CloseCfsDialog, LV_EVENT_CLICKED, &isDryingNext);
    lv_obj_t *closeImage = CreateImage(dialog, &ui_img_shared_23x23, 722, 17, 23, 23, 0);
    LV_UNUSED(closeImage);
    lv_obj_t *title = CreateLabel(dialog, textCFSHumidity[GetLanguage()], 25, 17, 600, 32, lv_font25.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(title, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(title, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char language = GetLanguage();
    char text[100] = {0};
    snprintf(text, sizeof(text), "%s (%s%RH)", textRange[language], textSymbols[language]);
    lv_obj_t *range = CreateLabel(dialog, text, 25, 61, 500, LV_SIZE_CONTENT, lv_font25.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(range, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(range, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(range, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(range, lv_color_hex(0xAAAFB6), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(range, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_normal.png");
    lv_obj_t *image = CreateImage(dialog, path, 592, 70, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    dialogHumidityImage = image;
    lv_obj_t *current = CreateLabel(dialog, textCurrent[GetLanguage()], 25, 61, LV_SIZE_CONTENT, LV_SIZE_CONTENT,
                                    lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(current, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(current, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(current, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(current, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(current, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(current, image, LV_ALIGN_OUT_LEFT_MID, -3, 0);
    dialogCurrent = current;
    lv_obj_t *percent = CreateLabel(dialog, "26%%RH", 25, 61, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(percent, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(percent, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(percent, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(percent, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(percent, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(percent, image, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    dialogHumidity = percent;
    lv_obj_t *line __attribute__((unused)) = CreatePanel(dialog, 500, 99, 194, 2, LV_PART_MAIN | LV_STATE_DEFAULT,
                                                         lv_color_hex(0x3A3D42), 255, 0);
    lv_obj_t *normal = CreateLabel(dialog, textNormal_2[GetLanguage()], 130, 151, LV_SIZE_CONTENT, LV_SIZE_CONTENT,
                                   lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(normal, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(normal, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(normal, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(normal, lv_color_hex(0xAAAFB6), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(normal, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *medium = CreateLabel(dialog, textMediumHigh[GetLanguage()], 351, 151, LV_SIZE_CONTENT, LV_SIZE_CONTENT,
                                   lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(medium, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(medium, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(medium, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(medium, lv_color_hex(0xAAAFB6), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(medium, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *high = CreateLabel(dialog, textHigh[GetLanguage()], 587, 151, LV_SIZE_CONTENT, LV_SIZE_CONTENT,
                                 lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(high, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(high, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(high, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(high, lv_color_hex(0xAAAFB6), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(high, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_humidity_normal_rangle.png");
    lv_obj_t *normalPicture = CreateImage(dialog, path, 90, 211, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_humidity_arrow.png");
    lv_obj_t *firstArrow = CreateImage(dialog, path, 90, 211, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_align_to(firstArrow, normalPicture, LV_ALIGN_OUT_RIGHT_TOP, 10, 22);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
             "img_humidity_little_height_rangle.png");
    lv_obj_t *mediumPicture = CreateImage(dialog, path, 90, 211, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_align_to(mediumPicture, firstArrow, LV_ALIGN_OUT_RIGHT_TOP, 10, -22);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_humidity_arrow.png");
    lv_obj_t *secondArrow = CreateImage(dialog, path, 90, 211, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_align_to(secondArrow, mediumPicture, LV_ALIGN_OUT_RIGHT_TOP, 10, 22);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_humidity_height_rangle.png");
    lv_obj_t *highPicture = CreateImage(dialog, path, 90, 211, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_align_to(highPicture, secondArrow, LV_ALIGN_OUT_RIGHT_TOP, 10, -22);
    lv_obj_align_to(normal, normalPicture, LV_ALIGN_OUT_TOP_MID, 0, -20);
    lv_obj_align_to(medium, mediumPicture, LV_ALIGN_OUT_TOP_MID, 0, -20);
    lv_obj_align_to(high, highPicture, LV_ALIGN_OUT_TOP_MID, 0, -20);
    ShowDialogHumidity(humidity);
}

static void ShowHubDialog(void)
{
    unsigned char language = GetLanguage();
    lv_color_t back = lv_color_hex(0x29292C);
    lv_obj_t *shade = CreatePanel(lv_layer_top(), 0, 0, 800, 480, LV_PART_MAIN | LV_STATE_DEFAULT,
                                  lv_color_hex(0x000000), 239, 0);
    lv_obj_set_style_radius(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(shade, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(shade, NULL, LV_EVENT_CLICKED, NULL);
    lv_obj_t *dialog = CreatePanel(shade, 20, 30, 760, 420, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(dialog, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(dialog, (void *)ui_event_CloseCfsDialog, LV_EVENT_CLICKED, NULL);
    lv_obj_t *closeImage = CreateImage(dialog, &ui_img_shared_23x23, 722, 17, 23, 23, 0);
    LV_UNUSED(closeImage);
    lv_obj_t *title = CreateLabel(dialog, textCFSHubFilamentIndicator[language], 25, 17, 600, 32, lv_font25.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(title, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(title, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(title, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *line1 = CreateLabel(dialog, text1EachLightCorrespondsToOne[GetLanguage()], 27, 76, 486, LV_SIZE_CONTENT,
                                  lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(line1, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line1, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(line1, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(line1, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(line1, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *line2 = CreateLabel(dialog, text2LightONIndicatesFilamentDetected[GetLanguage()], 27, 116, 486,
                                  LV_SIZE_CONTENT, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(line2, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line2, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(line2, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(line2, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *line3 = CreateLabel(dialog, text3LightOFFIndicatesNoFilament[GetLanguage()], 27, 156, 486,
                                  LV_SIZE_CONTENT, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(line3, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(line3, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(line3, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(line3, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(line2, line1, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_align_to(line3, line2, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_hub_light.png");
    lv_obj_t *image = CreateImage(dialog, text, 528, 64, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    LV_UNUSED(image);
    lv_obj_t *letterA = CreateLabel(dialog, "A", 572, 36, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(letterA, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(letterA, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(line3, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(letterA, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(letterA, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *lights = CreatePanel(dialog, 595, 34, 60, 30, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x595959),
                                   255, 0);
    lv_obj_set_style_radius(lights, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (int i = 0; i <= 3; i++) {
        hubLights[i] = CreatePanel(lights, i * 13 + 7, 9, 7, 12, LV_PART_MAIN | LV_STATE_DEFAULT,
                                   lv_color_hex(0x92959A), 255, 0);
        lv_obj_set_style_radius(hubLights[i], 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    lv_obj_t *letterD = CreateLabel(dialog, "D", 665, 36, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(letterD, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(letterD, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(letterD, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(letterD, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(letterD, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
}

static void ui_event_refillButton(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
        ShowRefillDialog(ui_screen_AxisMove);
}

void ColorBoxDrawSlot(CfsSlot *slot)
{
    unsigned int contrast = 0;
    if (slot == NULL)
        return;
    if (slot->objects.disc != NULL)
        lv_obj_set_style_bg_color(slot->objects.disc, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (slot->objects.typeLabel != NULL) {
        if (IS_MATERIAL_KNOWN(slot)) {
            lv_label_set_text(slot->objects.typeLabel, slot->type);
            if (strlen(slot->type) > 6) {
                lv_obj_set_style_text_font(slot->objects.typeLabel, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            } else {
                lv_obj_set_style_text_font(slot->objects.typeLabel, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        } else {
            lv_label_set_text(slot->objects.typeLabel, "--");
            lv_obj_set_style_text_font(slot->objects.typeLabel, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    if (slot->objects.mark != NULL) {
        if (slot->state == 2) {
            lv_obj_add_flag(slot->objects.mark, LV_OBJ_FLAG_HIDDEN);
        } else if (slot->state == 1) {
            if (slot->editState == 1) {
                lv_obj_add_flag(slot->objects.mark, LV_OBJ_FLAG_HIDDEN);
            } else {
                if (slot->isRack != 0) {
                    lv_obj_set_style_bg_color(slot->objects.mark, lv_color_hex(slot->color),
                                              LV_PART_MAIN | LV_STATE_DEFAULT);
                } else {
                    lv_obj_set_style_bg_color(slot->objects.mark, lv_color_hex(0x525151),
                                              LV_PART_MAIN | LV_STATE_DEFAULT);
                }
                lv_obj_set_style_bg_opa(slot->objects.mark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_label_set_text(slot->objects.mark, "?");
                lv_obj_clear_flag(slot->objects.mark, LV_OBJ_FLAG_HIDDEN);
            }
        } else {
            if (slot->isRack != 0) {
                lv_obj_set_style_bg_color(slot->objects.mark, lv_color_hex(slot->color),
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_label_set_text(slot->objects.mark, "?");
            } else {
                lv_obj_set_style_bg_color(slot->objects.mark, lv_color_hex(0x525151), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_label_set_text(slot->objects.mark, "/");
            }
            lv_obj_set_style_bg_opa(slot->objects.mark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(slot->objects.mark, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (slot->objects.tabDisc != NULL) {
        if (slot->state == 2) {
            if (slot->objects.tabMark != NULL)
                lv_obj_add_flag(slot->objects.tabMark, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(slot->objects.tabDisc, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(slot->objects.tabDisc, lv_color_hex(slot->color),
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
        } else if (slot->state == 1 && slot->editState == 1) {
            if (slot->objects.tabMark != NULL)
                lv_obj_add_flag(slot->objects.tabMark, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(slot->objects.tabDisc, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(slot->objects.tabDisc, lv_color_hex(slot->color),
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            if (slot->objects.tabMark != NULL)
                lv_obj_clear_flag(slot->objects.tabMark, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(slot->objects.tabDisc, LV_OBJ_FLAG_HIDDEN);
        }
    }
    contrast = ContrastRgb(slot->color);
    if (slot->objects.ticks[1] != NULL)
        lv_obj_set_style_bg_color(slot->objects.ticks[1], lv_color_hex(contrast), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (slot->objects.ticks[0] != NULL)
        lv_obj_set_style_bg_color(slot->objects.ticks[0], lv_color_hex(contrast), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (slot->objects.ticks[2] != NULL)
        lv_obj_set_style_bg_color(slot->objects.ticks[2], lv_color_hex(contrast), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (slot->objects.ticks[3] != NULL)
        lv_obj_set_style_bg_color(slot->objects.ticks[3], lv_color_hex(contrast), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (slot->objects.mark != NULL) {
        if (slot->state == 2) {
            lv_obj_add_flag(slot->objects.mark, LV_OBJ_FLAG_HIDDEN);
        } else if (slot->state == 1 && slot->editState == 1) {
            lv_obj_add_flag(slot->objects.mark, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_clear_flag(slot->objects.mark, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (slot->objects.colorBar != NULL) {
        if (slot->loaded != 0) {
            lv_obj_clear_flag(slot->objects.colorBar, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_img_recolor(slot->objects.colorBar, lv_color_hex(slot->color),
                                         LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_img_recolor_opa(slot->objects.colorBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
            if (slot->objects.colorBorder != NULL) {
                if (!IsColorDark(slot->color)) {
                    lv_obj_clear_flag(slot->objects.colorBorder, LV_OBJ_FLAG_HIDDEN);
                } else {
                    lv_obj_add_flag(slot->objects.colorBorder, LV_OBJ_FLAG_HIDDEN);
                }
            }
        } else {
            lv_obj_add_flag(slot->objects.colorBar, LV_OBJ_FLAG_HIDDEN);
            if (slot->objects.colorBorder != NULL)
                lv_obj_add_flag(slot->objects.colorBorder, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (slot->objects.stateIcon != NULL) {
        if (slot->editState != 0) {
            lv_img_set_src(slot->objects.stateIcon, &ui_img_shared_26x26);
            lv_obj_set_pos(slot->objects.stateIcon, 32, 184);
            lv_obj_set_size(slot->objects.stateIcon, 26, 26);
        } else {
            lv_img_set_src(slot->objects.stateIcon, &ui_img_multi_color_box_33x23);
            lv_obj_set_pos(slot->objects.stateIcon, 30, 184);
            lv_obj_set_size(slot->objects.stateIcon, 33, 23);
        }
    }
    if (slot->state == 0) {
        if (slot->objects.button != NULL)
            lv_obj_add_state(slot->objects.button, LV_STATE_DISABLED);
    } else if (slot->objects.button != NULL) {
        lv_obj_clear_state(slot->objects.button, LV_STATE_DISABLED);
    }
    if (slot->objects.officialIcon != NULL) {
        if (slot->official != 0) {
            lv_obj_clear_flag(slot->objects.officialIcon, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(slot->objects.officialIcon, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void ColorBoxDrawBox(unsigned char box)
{
    unsigned char i = 0;
    unsigned char index = box <= 3 ? box : 0;
    CfsSlot *item = NULL;
    SlotObjects *objects = NULL;
    int size = 0;
    char text[8] = {0};
    const char *letters[4] = {"A", "B", "C", "D"};
    unsigned char percent = 0;
    int unused __attribute__((unused)) = 0;
    CfsBox *info = GetCfsBox(index);
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:1416", "lgm ---------box id source %d, dest %d, info %p",
             box, index, info);
    if (info == NULL || info->present == 0)
        return;
    for (i = 0; i <= 3; i++) {
        item = &info->slots[i];
        objects = &info->slots[i].objects;
        item->percent = LV_MIN(item->percent, 100);
        percent = item->editState == 0 ? item->percent : 100;
        if (objects->button != NULL) {
            bool removed = lv_obj_remove_event_cb(objects->button, ui_event_slotMaterial);
            if (!removed)
                logcImpl(2, "k1_horizontal_ui/ui_screen_multi_color_box.c:1430", "remove event failed");
            item->isRack = 0;
            item->position = shownBox * 4 + i;
            struct _lv_event_dsc_t *event = lv_obj_add_event_cb(objects->button, ui_event_slotMaterial,
                                                                LV_EVENT_CLICKED, item);
            if (event == NULL)
                logcImpl(2, "k1_horizontal_ui/ui_screen_multi_color_box.c:1436", "add event failed");
        }
        if (objects->disc != NULL) {
            if (percent > 99) {
                size = filamentWidth + coreWidth;
            } else {
                float width = (float)(filamentWidth * percent) / 100.0f;
                size = width;
                if (width - (float)size >= 0.5f)
                    size++;
                if (size > 0) {
                    size += coreWidth + 1;
                } else {
                    size = 0;
                }
            }
            if ((size & 1) != 0)
                size++;
            logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:1462", "lgm--------radius=%d, percent=%d", size,
                     percent);
            lv_obj_set_size(objects->disc, size, size);
            lv_obj_set_style_bg_color(objects->disc, lv_color_hex(item->color), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:1466", "-lgm---mater info %p", item);
        ColorBoxDrawSlot(item);
        if (objects->numberLabel != NULL) {
            snprintf(text, sizeof(text), "%d%s", info->number, letters[i]);
            lv_label_set_text(objects->numberLabel, text);
        }
        if (item->state == 0) {
            if (objects->ring != NULL)
                lv_obj_add_state(objects->ring, LV_STATE_DISABLED);
            if (objects->numberBox != NULL)
                lv_obj_add_state(objects->numberBox, LV_STATE_DISABLED);
            if (objects->button != NULL)
                lv_obj_add_state(objects->button, LV_STATE_DISABLED);
        } else {
            if (objects->ring != NULL)
                lv_obj_clear_state(objects->ring, LV_STATE_DISABLED);
            if (objects->numberBox != NULL)
                lv_obj_clear_state(objects->numberBox, LV_STATE_DISABLED);
            if (objects->button != NULL)
                lv_obj_clear_state(objects->button, LV_STATE_DISABLED);
        }
    }
    ShowHumidity(info->humidity);
    if (isCfsOn != 0 && !isRackChosen) {
        ColorBoxMarkSlot(shownBox, chosenPosition);
    } else {
        ColorBoxMarkSlot(shownBox, -1);
    }
    if (info->isPro == 1) {
        ShowProRow(1);
        ShowChambers(info);
        unsigned char leftDries = IsDryingOrAuto(info->modeA, info->progressA);
        bool rightDries = IsDryingOrAuto(info->modeB, info->progressB);
        ShowChambersDrying(leftDries, rightDries);
    } else {
        ShowProRow(0);
    }
}

static void CreateSlot(lv_obj_t *parent, int x, int y, int width, int height, CfsSlot *slot, unsigned char index,
                       char box)
{
    char sign[8] = {0};
    char number[8] = {0};
    int size = 0;
    lv_obj_t *stateIcon = NULL;
    lv_obj_t *markBox = NULL;
    lv_obj_t *mark = NULL;
    const char *letters[4] = {"A", "B", "C", "D"};
    unsigned int contrast = 0;
    if (index > 3 || box > 3 || slot == NULL)
        return;
    contrast = ContrastRgb(slot->color);
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E),
                                  255, 0);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *numberBox = CreateImage(panel, &ui_img_multi_color_box_47x47_2, 20, -2, 47, 47, 0);
    lv_obj_add_flag(numberBox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(numberBox, ui_event_slotNumber, LV_EVENT_CLICKED, &slotNumbers[index]);
    lv_obj_t *numberLabel = lv_label_create(numberBox);
    lv_obj_set_width(numberLabel, LV_SIZE_CONTENT);
    lv_obj_set_height(numberLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(numberLabel, LV_ALIGN_CENTER);
    snprintf(number, sizeof(number), "%d%s", box + 1, letters[index]);
    lv_label_set_text(numberLabel, number);
    lv_obj_set_style_text_font(numberLabel, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(numberLabel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(numberLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_t *ring = lv_obj_create(panel);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ring, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(ring, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(ring, ui_event_slot, LV_EVENT_CLICKED, &slotNumbers[index]);
    lv_obj_set_style_bg_color(ring, lv_color_hex(0x505156), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ring, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ring, 1, 47);
    lv_obj_set_size(ring, 88, 88);
    lv_obj_set_style_border_color(ring, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ring, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ring, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_t *disc = lv_obj_create(ring);
    lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(disc, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(disc, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(disc, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    size = filamentWidth * slot->percent / 100 + coreWidth;
    size = size / 2 * 2;
    if (size == coreWidth)
        lv_obj_set_style_bg_color(disc, lv_color_hex(0x3B3B3E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(disc, size, size);
    lv_obj_align(disc, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t *core = lv_obj_create(ring);
    lv_obj_set_style_radius(core, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(core, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(core, lv_color_hex(0x3B3B3E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(core, coreWidth, coreWidth);
    lv_obj_clear_flag(core, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(core, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t *top = CreatePanel(ring, 39, 4, 2, 10, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(contrast), 255, 0);
    lv_obj_set_style_radius(top, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(top, ring, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_t *bottom = CreatePanel(ring, 38, 66, 2, 10, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(contrast), 255,
                                   0);
    lv_obj_set_style_radius(bottom, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(bottom, ring, LV_ALIGN_TOP_MID, 0, 66);
    lv_obj_t *left = CreatePanel(ring, 3, 38, 10, 2, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(contrast), 255, 0);
    lv_obj_set_style_radius(left, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(left, ring, LV_ALIGN_LEFT_MID, 3, 0);
    lv_obj_t *right = CreatePanel(ring, 64, 38, 10, 2, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(contrast), 255, 0);
    lv_obj_set_style_radius(right, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(right, ring, LV_ALIGN_LEFT_MID, 64, 0);
    lv_obj_t *typeBox = CreatePanel(panel, 0, 152, width, 40, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E),
                                    255, 0);
    lv_obj_t *typeLabel = CreateLabel(typeBox, slot->type, 0, 0, width, 38, lv_font25.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(typeLabel, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(typeLabel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(typeLabel, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_align(typeLabel, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(typeLabel, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    stateIcon = CreateImage(panel, &ui_img_shared_26x26, 32, 184, 26, 26, 1);
    if (slot->editState != 0) {
        lv_img_set_src(stateIcon, &ui_img_shared_26x26);
        lv_obj_set_pos(stateIcon, 32, 184);
        lv_obj_set_size(stateIcon, 26, 26);
    } else {
        lv_img_set_src(stateIcon, &ui_img_multi_color_box_33x23);
        lv_obj_set_pos(stateIcon, 30, 184);
        lv_obj_set_size(stateIcon, 33, 23);
    }
    lv_obj_t *colorBar = CreateImage(panel, &ui_img_multi_color_box_24x12, 32, 138, 24, 12, 1);
    lv_obj_set_style_img_recolor(colorBar, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(colorBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    char path[256] = {0};
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_polygon_border.png");
    lv_obj_t *colorBorder = CreateImage(panel, path, 32, 139, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 1);
    if (slot->loaded == 0) {
        lv_obj_add_flag(colorBar, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(colorBorder, LV_OBJ_FLAG_HIDDEN);
    }
    if (!IS_MATERIAL_KNOWN(slot))
        lv_label_set_text(typeLabel, "--");
    lv_obj_t *button = CreatePanel(panel, 0, 150, width, 70, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E), 0,
                                   0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_opa(button, 127, LV_PART_MAIN | LV_STATE_DISABLED);
    slot->isRack = 0;
    slot->position = shownBox * 4 + index;
    lv_obj_add_event_cb(button, ui_event_slotMaterial, LV_EVENT_CLICKED, slot);
    if (slot->state == 1) {
        if (slot->editState == 1) {
            strncpy(sign, " ", 7);
        } else {
            strncpy(sign, "?", 7);
        }
    } else if (slot->state == 0) {
        strncpy(sign, "/", 7);
        lv_obj_add_state(button, LV_STATE_DISABLED);
    } else {
        strncpy(sign, " ", 7);
    }
    markBox = CreatePanel(ring, 0, 0, 20, 38, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x525151), 0, 0);
    lv_obj_align(markBox, LV_ALIGN_CENTER, 0, 3);
    mark = CreateLabel(markBox, sign, 0, 0, 20, 38, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(mark, lv_color_hex(0x525151), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(mark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(mark, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_align(mark, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (IS_MATERIAL_KNOWN(slot))
        lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
    SetSlotRing(ring, index);
    SetSlotDisc(disc, index);
    SetSlotMark(mark, index);
    SetSlotTicks(top, bottom, left, right, index);
    SetSlotTypeLabel(typeLabel, index);
    SetSlotColorBar(colorBar, index);
    SetSlotColorBorder(colorBorder, index);
    SetSlotButton(button, index);
    SetSlotNumberLabel(numberLabel, index);
    SetSlotStateIcon(stateIcon, index);
    SetSlotNumberBox(numberBox, index);
}

static void CreateRack(lv_obj_t *parent, int x, int y, int width, int height, CfsSlot *slot)
{
    LV_UNUSED(width);
    LV_UNUSED(height);
    int unusedSize __attribute__((unused)) = 80;
    int unused __attribute__((unused)) = 0;
    char sign[8] = {0};
    lv_obj_t *markBox = NULL;
    lv_obj_t *mark = NULL;
    if (slot == NULL)
        return;
    char path[256] = {0};
    rackPanel = CreatePanel(parent, x, y, 119, 278, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E), 255, 2);
    lv_obj_set_style_radius(rackPanel, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(rackPanel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *titleBox = CreatePanel(rackPanel, 10, 5, 99, 66, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E),
                                     255, 0);
    rackTitle = CreateLabel(titleBox, textSpoolHolder[GetLanguage()], 0, 0, 99, 66, lv_font22.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(rackTitle, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(rackTitle, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_height(rackTitle, LV_SIZE_CONTENT);
    lv_obj_set_style_text_line_space(rackTitle, -5, LV_PART_MAIN | LV_STATE_DEFAULT);
    FitLabelFont(rackTitle, 66, lv_font22.font, lv_font18.font, 0);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_rfid_flag.png");
    lv_obj_t *officialIcon = CreateImage(rackPanel, path, 77, 59, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 1);
    lv_obj_t *ring = lv_obj_create(rackPanel);
    lv_obj_set_style_radius(ring, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(ring, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(ring, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ring, lv_color_hex(0x3B3B3E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_pos(ring, 13, 70);
    lv_obj_set_size(ring, 88, 88);
    lv_obj_set_style_border_color(ring, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(ring, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(ring, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_event_cb(ring, ui_event_rack, LV_EVENT_ALL, NULL);
    lv_obj_t *disc = lv_obj_create(ring);
    lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(disc, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(disc, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(disc, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(disc, 80, 80);
    lv_obj_align(disc, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t *core = lv_obj_create(ring);
    lv_obj_set_style_radius(core, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(core, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(core, lv_color_hex(0x3B3B3E), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_size(core, coreWidth, coreWidth);
    lv_obj_clear_flag(core, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align(core, LV_ALIGN_CENTER, 0, 0);
    lv_obj_t *top = CreatePanel(ring, 39, 4, 2, 10, LV_PART_MAIN | LV_STATE_DEFAULT, ContrastColor(slot->color), 255,
                                0);
    lv_obj_set_style_radius(top, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(top, ring, LV_ALIGN_TOP_MID, 0, 4);
    lv_obj_t *bottom = CreatePanel(ring, 38, 66, 2, 10, LV_PART_MAIN | LV_STATE_DEFAULT, ContrastColor(slot->color),
                                   255, 0);
    lv_obj_set_style_radius(bottom, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(bottom, ring, LV_ALIGN_TOP_MID, 0, 66);
    lv_obj_t *left = CreatePanel(ring, 3, 38, 10, 2, LV_PART_MAIN | LV_STATE_DEFAULT, ContrastColor(slot->color), 255,
                                 0);
    lv_obj_set_style_radius(left, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(left, ring, LV_ALIGN_LEFT_MID, 3, 0);
    lv_obj_t *right = CreatePanel(ring, 64, 38, 10, 2, LV_PART_MAIN | LV_STATE_DEFAULT, ContrastColor(slot->color), 255,
                                  0);
    lv_obj_set_style_radius(right, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(right, ring, LV_ALIGN_LEFT_MID, 64, 0);
    if (slot->state == 1) {
        if (slot->editState == 1) {
            strncpy(sign, " ", 7);
        } else {
            strncpy(sign, "?", 7);
        }
    } else if (slot->state == 0) {
        strncpy(sign, "/", 7);
    } else {
        strncpy(sign, " ", 7);
    }
    markBox = CreatePanel(ring, 30, 25, 20, 38, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x525151), 0, 0);
    lv_obj_align_to(markBox, ring, LV_ALIGN_CENTER, 0, 3);
    mark = CreateLabel(markBox, sign, 0, 0, 20, 36, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(mark, lv_color_hex(0x525151), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(mark, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(mark, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_align(mark, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (IS_MATERIAL_KNOWN(slot))
        lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *typeBox = CreatePanel(rackPanel, 0, 175, 119, 40, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E),
                                    255, 0);
    lv_obj_t *typeLabel = CreateLabel(typeBox, slot->type, 0, 0, 119, 36, lv_font25.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align(typeLabel, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_text_color(typeLabel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *stateIcon = CreateImage(rackPanel, &ui_img_shared_26x26, 48, 208, 26, 26, 1);
    LV_UNUSED(stateIcon);
    lv_obj_t *colorBar = CreateImage(rackPanel, &ui_img_multi_color_box_24x12, 46, 160, 26, 15, 1);
    lv_obj_set_style_img_recolor(colorBar, lv_color_hex(slot->color), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_img_recolor_opa(colorBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_polygon_border.png");
    lv_obj_t *colorBorder = CreateImage(rackPanel, path, 45, 160, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 1);
    if (slot->loaded == 0) {
        lv_obj_add_flag(colorBar, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(colorBorder, LV_OBJ_FLAG_HIDDEN);
    }
    lv_obj_t *button = CreatePanel(rackPanel, 0, 180, 119, 70, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x0000FF),
                                   0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    slot->isRack = 1;
    lv_obj_add_event_cb(button, ui_event_slotMaterial, LV_EVENT_CLICKED, slot);
    if (!IS_MATERIAL_KNOWN(slot))
        lv_label_set_text(typeLabel, "--");
    slot->objects.disc = disc;
    slot->objects.ring = ring;
    slot->objects.ticks[0] = top;
    slot->objects.ticks[1] = bottom;
    slot->objects.ticks[2] = left;
    slot->objects.ticks[3] = right;
    slot->objects.mark = mark;
    slot->objects.typeLabel = typeLabel;
    slot->objects.button = button;
    slot->objects.colorBar = colorBar;
    slot->objects.colorBorder = colorBorder;
    slot->objects.officialIcon = officialIcon;
    SetRackClickable(1);
}

static void SetRackClickable(char on)
{
    CfsSlot *rack = GetRackSlot();
    if (rack == NULL || rack->objects.ring == NULL || rack->objects.button == NULL)
        return;
    if (on != 0) {
        lv_obj_add_flag(rack->objects.ring, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(rack->objects.button, LV_OBJ_FLAG_CLICKABLE);
    } else {
        lv_obj_clear_flag(rack->objects.ring, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_clear_flag(rack->objects.button, LV_OBJ_FLAG_CLICKABLE);
    }
}

void ColorBoxSetEnabled(unsigned char on)
{
    if (on != isCfsOn) {
        isCfsOn = on;
        ColorBoxDrawBox(shownBox);
    }
}

static int ui_event_boxTab(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    char box = 0;
    unsigned char *number = lv_event_get_user_data(e);
    if (number != NULL)
        box = *number - 1;
    if (code == LV_EVENT_CLICKED) {
        if (box > 3)
            RETURN_NOTHING;
        lv_obj_t *parent = lv_obj_get_parent(target);
        for (uint32_t i = 0; i < lv_obj_get_child_cnt(parent); i++) {
            lv_obj_t *child = lv_obj_get_child(parent, i);
            lv_obj_t *picture = lv_obj_get_child(child, 0);
            if (child == target) {
                if (picture != NULL)
                    lv_obj_add_state(picture, LV_STATE_FOCUSED);
            } else if (picture != NULL) {
                lv_obj_clear_state(picture, LV_STATE_FOCUSED);
            }
        }
        shownBox = box;
        chosenPosition = shownBox * 4 + (chosenPosition & 3);
        if (IsBoxEmpty(shownBox)) {
            isRackChosen = true;
            chosenPosition = 254;
        } else {
            if (isRackChosen)
                isRackChosen = false;
            if (IsPositionEmpty(chosenPosition)) {
                for (int i = 0; i <= 3; i++) {
                    if (!IsPositionEmpty(shownBox * 4 + i)) {
                        chosenPosition = shownBox * 4 + i;
                        break;
                    }
                }
            }
        }
        ColorBoxDrawBox(shownBox);
        ColorBoxMarkRack();
    }
}

static void CreateTabSlot(lv_obj_t *parent, int x, int y, CfsSlot *slot, lv_color_t back)
{
    int width = 13;
    int unusedWidth __attribute__((unused)) = 14;
    int unusedZero __attribute__((unused)) = 0;
    lv_obj_t *mark = NULL;
    if (slot == NULL)
        return;
    lv_obj_t *panel = CreatePanel(parent, x, y, width, 36, LV_PART_MAIN | LV_STATE_DEFAULT, back, 0, 0);
    if (panel == NULL)
        return;
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *disc = CreatePanel(panel, 0, 7, 12, 12, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(slot->color), 255,
                                 1);
    if (disc != NULL)
        lv_obj_set_style_radius(disc, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (slot->state == 1) {
        if (slot->editState == 1) {
            if (mark != NULL)
                lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
            if (disc != NULL)
                lv_obj_clear_flag(disc, LV_OBJ_FLAG_HIDDEN);
        } else {
            mark = CreateLabel(panel, "?", 0, 5, width, 16, lv_font14.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            if (disc != NULL)
                lv_obj_add_flag(disc, LV_OBJ_FLAG_HIDDEN);
        }
    } else if (slot->state == 0) {
        mark = CreateLabel(panel, "/", 0, 4, width, 16, lv_font14.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (disc != NULL)
            lv_obj_add_flag(disc, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (mark != NULL)
            lv_obj_add_flag(mark, LV_OBJ_FLAG_HIDDEN);
        if (disc != NULL)
            lv_obj_clear_flag(disc, LV_OBJ_FLAG_HIDDEN);
    }
    slot->objects.tabDisc = disc;
    slot->objects.tabMark = mark;
}

static lv_obj_t *CreateBoxTabs(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_style_selector_t selector,
                               lv_color_t color)
{
    int firstX = 6;
    int unusedY __attribute__((unused)) = 10;
    int width = 13;
    int unusedHeight __attribute__((unused)) = 14;
    int gap = 3;
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL)
        return NULL;
    CfsBox *box = NULL;
    lv_obj_t *loadedImage = NULL;
    lv_obj_set_pos(panel, x, y);
    lv_obj_set_size(panel, 80, 220);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    SetObjBackground(panel, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_ROW_WRAP);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(panel, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_gap(panel, 14, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (int i = 0; i <= 3; i++) {
        box = GetCfsBox(i);
        if (box == NULL || box->present == 0)
            continue;
        for (int j = 0; j <= 3; j++)
            ForgetTabPictures(&box->slots[j]);
        lv_obj_t *row = CreatePanel(panel, 4, 4, 76, 40, LV_PART_MAIN | LV_STATE_DEFAULT, color, 0, 0);
        if (row != NULL) {
            lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(row, (void *)ui_event_boxTab, LV_EVENT_CLICKED, &box->number);
            lv_obj_t *tab = CreateButton(row, 2, 10, 73, 30, selector, color, 255, 1);
            if (tab != NULL) {
                lv_obj_set_style_radius(tab, 2, selector);
                lv_obj_clear_flag(tab, LV_OBJ_FLAG_CLICKABLE);
                lv_obj_set_style_border_color(tab, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_border_width(tab, 2, LV_PART_MAIN | LV_STATE_FOCUSED);
                lv_obj_set_style_border_color(tab, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_FOCUSED);
                if (i == shownBox)
                    lv_obj_add_state(tab, LV_STATE_FOCUSED);
                for (int j = 0; j <= 3; j++) {
                    CreateTabSlot(tab, j * (gap + width) + firstX, 0, &box->slots[j], lv_color_hex(0x0000FF));
                    if (box->slots[j].loaded != 0) {
                        loadedImage = CreateImage(row, &ui_img_multi_color_box_12x7, j * (gap + width) + 9, -2, 12, 7,
                                                  1);
                    }
                }
            }
        } else {
            continue;
        }
    }
    LV_UNUSED(loadedImage);
    return panel;
}

static void ShowHumidity(char humidity)
{
    lv_color_t color = lv_color_hex(0x17CC5F);
    char text[256] = {0};
    if (humidity <= 39) {
        color = lv_color_hex(0x17CC5F);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_normal.png");
    } else if (humidity > 39 && humidity <= 59) {
        color = lv_color_hex(0xFF8D24);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "img_cfs_humidity_little_height.png");
    } else {
        color = lv_color_hex(0xFF5A51);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_height.png");
    }
    if (humidityImage != NULL)
        lv_img_set_src(humidityImage, text);
    if (humidityBar != NULL) {
        lv_bar_set_value(humidityBar, humidity, LV_ANIM_OFF);
        lv_obj_set_style_bg_color(humidityBar, color, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    }
    if (humidityLabel != NULL) {
        lv_label_set_text_fmt(humidityLabel, "%d", humidity);
        lv_obj_set_style_text_color(humidityLabel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static lv_obj_t *CreateSlots(lv_obj_t *parent, int x, int y, int width, int height, lv_style_selector_t selector,
                             lv_color_t color, unsigned char box)
{
    LV_UNUSED(color);
    unsigned char i = 0;
    unsigned char index = box <= 3 ? box : 0;
    CfsBox *info = GetCfsBox(index);
    if (info == NULL)
        RETURN_NOTHING;
    char text[256] = {0};
    char unused[8] __attribute__((unused)) = {0};
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E),
                                  255, 2);
    lv_obj_set_style_radius(panel, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    slotRow = lv_obj_create(panel);
    lv_obj_set_pos(slotRow, 2, 2);
    lv_obj_set_size(slotRow, width, height);
    lv_obj_clear_flag(slotRow, LV_OBJ_FLAG_SCROLLABLE);
    SetObjBackground(slotRow, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E), 255, 0);
    lv_obj_set_flex_flow(slotRow, LV_FLEX_FLOW_COLUMN_WRAP);
    lv_obj_set_flex_align(slotRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_SPACE_BETWEEN);
    lv_obj_set_style_pad_left(slotRow, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(slotRow, 40, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(slotRow, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(slotRow, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    for (i = 0; i <= 3; i++) {
        signed char number = info->number - 1;
        if (number < 0)
            number = 0;
        if (number > 3)
            number = 3;
        CreateSlot(slotRow, 0, 0, 90, 239, &info->slots[i], i, number);
    }
    plainRow = lv_obj_create(panel);
    SetObjRect(plainRow, 0, height - 35, lv_pct(100), 36);
    lv_obj_add_flag(plainRow, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(plainRow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(plainRow, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(plainRow, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(plainRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(plainRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(plainRow, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(plainRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(plainRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(plainRow, 0, selector);
    refillButton = lv_obj_create(plainRow);
    SetObjRect(refillButton, width - 151, 0, 60, 36);
    lv_obj_add_flag(refillButton, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(refillButton, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(refillButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(refillButton, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(refillButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(refillButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(refillButton, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(refillButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(refillButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(refillButton, 2, selector);
    lv_obj_add_event_cb(refillButton, ui_event_refillButton, LV_EVENT_CLICKED, NULL);
    lv_obj_set_align(refillButton, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(refillButton, -90);
    lv_obj_set_y(refillButton, 0);
    lv_obj_set_style_bg_img_src(refillButton, &ui_img_multi_color_box_60x35, LV_PART_MAIN | LV_STATE_DEFAULT);
    hubButton = lv_obj_create(plainRow);
    SetObjRect(hubButton, width - 60, 0, 60, 36);
    lv_obj_add_flag(hubButton, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(hubButton, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(hubButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(hubButton, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(hubButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(hubButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(hubButton, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(hubButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(hubButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(hubButton, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(hubButton, 2, selector);
    lv_obj_add_event_cb(hubButton, ui_event_hubButton, LV_EVENT_CLICKED, NULL);
    lv_obj_set_align(hubButton, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(hubButton, -90);
    lv_obj_set_y(hubButton, height - 35);
    lv_obj_add_flag(hubButton, LV_OBJ_FLAG_HIDDEN);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_hub_indicator_light.png");
    lv_obj_t *hubImage = CreateImage(hubButton, text, 0, 0, 60, 30, 9);
    LV_UNUSED(hubImage);
    humidityButton = lv_obj_create(plainRow);
    SetObjRect(humidityButton, width - 60, 0, 60, 36);
    lv_obj_add_flag(humidityButton, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(humidityButton, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(humidityButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(humidityButton, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(humidityButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(humidityButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(humidityButton, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(humidityButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(humidityButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(humidityButton, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(humidityButton, 0, selector);
    lv_obj_add_event_cb(humidityButton, ui_event_humidity, LV_EVENT_CLICKED, NULL);
    lv_obj_set_align(humidityButton, LV_ALIGN_TOP_RIGHT);
    lv_obj_set_x(humidityButton, 0);
    lv_obj_set_y(humidityButton, 0);
    lv_obj_set_style_bg_img_src(humidityButton, &ui_img_multi_color_box_60x36_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1MaxPath(), "img_humidity.png");
    humidityImage = CreateImage(humidityButton, text, 8, 6, 14, 18, 0);
    humidityBar = lv_bar_create(humidityButton);
    lv_bar_set_value(humidityBar, 0, LV_ANIM_OFF);
    lv_obj_set_size(humidityBar, 3, 17);
    lv_obj_set_pos(humidityBar, 8, 5);
    lv_obj_set_align(humidityBar, LV_ALIGN_TOP_MID);
    lv_obj_set_style_radius(humidityBar, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(humidityBar, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(humidityBar, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(humidityBar, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(humidityBar, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(humidityBar, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_flag(humidityBar, LV_OBJ_FLAG_HIDDEN);
    humidityLabel = CreateLabel(humidityButton, "26", 25, 61, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(humidityLabel, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(humidityLabel, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(humidityLabel, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(humidityLabel, humidityImage, LV_ALIGN_OUT_RIGHT_MID, 3, 0);
    proLine = lv_obj_create(panel);
    lv_obj_set_size(proLine, 2, 210);
    lv_obj_set_y(proLine, 19);
    lv_obj_set_align(proLine, LV_ALIGN_TOP_MID);
    lv_obj_clear_flag(proLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(proLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(proLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(proLine, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(proLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(proLine, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    proRow = lv_obj_create(panel);
    SetObjRect(proRow, 0, height - 35, lv_pct(100), 36);
    lv_obj_add_flag(proRow, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(proRow, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(proRow, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(proRow, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(proRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(proRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(proRow, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(proRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(proRow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(proRow, 0, selector);
    proRefillButton = lv_obj_create(proRow);
    SetObjRect(proRefillButton, width - 151, 0, 60, 36);
    lv_obj_add_flag(proRefillButton, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(proRefillButton, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(proRefillButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(proRefillButton, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(proRefillButton, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(proRefillButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(proRefillButton, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(proRefillButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(proRefillButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(proRefillButton, 2, selector);
    lv_obj_add_event_cb(proRefillButton, ui_event_refillButton, LV_EVENT_CLICKED, NULL);
    lv_obj_set_align(proRefillButton, LV_ALIGN_BOTTOM_MID);
    lv_obj_set_x(proRefillButton, 0);
    lv_obj_set_y(proRefillButton, 0);
    lv_obj_set_style_bg_img_src(proRefillButton, &ui_img_multi_color_box_60x36_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    leftChamber = lv_obj_create(proRow);
    SetObjRect(leftChamber, 0, 0, 135, 36);
    lv_obj_add_flag(leftChamber, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(leftChamber, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(leftChamber, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(leftChamber, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(leftChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(leftChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(leftChamber, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(leftChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(leftChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(leftChamber, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(leftChamber, 0, selector);
    lv_obj_add_event_cb(leftChamber, ui_event_chamber, LV_EVENT_CLICKED, "LEFT");
    lv_obj_set_align(leftChamber, LV_ALIGN_BOTTOM_LEFT);
    lv_obj_set_style_bg_img_src(leftChamber, &ui_img_multi_color_box_135x36_1, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_drying.png");
    leftHumidityImage = CreateImage(leftChamber, text, 2, 5, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    leftHumidity = CreateLabel(leftChamber, "26", 25, 5, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                               LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(leftHumidity, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(leftHumidity, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(leftHumidity, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(leftHumidity, leftHumidityImage, LV_ALIGN_OUT_RIGHT_MID, 2, 0);
    leftLine = lv_obj_create(leftChamber);
    lv_obj_set_size(leftLine, 1, 26);
    lv_obj_set_x(leftLine, 57);
    lv_obj_set_y(leftLine, 5);
    lv_obj_set_align(leftLine, LV_ALIGN_TOP_LEFT);
    lv_obj_clear_flag(leftLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(leftLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(leftLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(leftLine, lv_color_hex(0x848487), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(leftLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(leftLine, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_pro_manual_dry.png");
    leftDryImage = CreateImage(leftChamber, text, 62, 8, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_set_style_img_recolor(leftDryImage, lv_color_hex(0xFF7F48), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_img_recolor_opa(leftDryImage, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_state(leftDryImage, LV_STATE_CHECKED);
    leftTemp = CreateLabel(leftChamber, "26℃", 87, 8, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                           LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(leftTemp, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(leftTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(leftTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(leftTemp, leftDryImage, LV_ALIGN_OUT_RIGHT_MID, 2, 0);
    lv_obj_set_style_text_color(leftTemp, lv_color_hex(0xFF7F48), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_state(leftTemp, LV_STATE_CHECKED);
    rightChamber = lv_obj_create(proRow);
    SetObjRect(rightChamber, 0, 0, 135, 36);
    lv_obj_add_flag(rightChamber, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(rightChamber, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(rightChamber, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(rightChamber, lv_color_hex(0x595959), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rightChamber, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(rightChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(rightChamber, lv_color_hex(0x595959), selector);
    lv_obj_set_style_shadow_width(rightChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(rightChamber, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rightChamber, LV_BORDER_SIDE_TOP | LV_BORDER_SIDE_LEFT,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(rightChamber, 0, selector);
    lv_obj_add_event_cb(rightChamber, ui_event_chamber, LV_EVENT_CLICKED, "RIGHT");
    lv_obj_set_align(rightChamber, LV_ALIGN_BOTTOM_RIGHT);
    lv_obj_set_style_bg_img_src(rightChamber, &ui_img_multi_color_box_135x36_2, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_drying.png");
    rightHumidityImage = CreateImage(rightChamber, text, 2, 5, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    rightHumidity = CreateLabel(rightChamber, "26", 25, 5, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(rightHumidity, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(rightHumidity, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(rightHumidity, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(rightHumidity, rightHumidityImage, LV_ALIGN_OUT_RIGHT_MID, 2, 0);
    rightLine = lv_obj_create(rightChamber);
    lv_obj_set_size(rightLine, 1, 26);
    lv_obj_set_x(rightLine, 57);
    lv_obj_set_y(rightLine, 5);
    lv_obj_set_align(rightLine, LV_ALIGN_TOP_LEFT);
    lv_obj_clear_flag(rightLine, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_pad_all(rightLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(rightLine, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(rightLine, lv_color_hex(0x848487), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(rightLine, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(rightLine, LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_pro_manual_dry.png");
    rightDryImage = CreateImage(rightChamber, text, 62, 8, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_set_style_img_recolor(rightDryImage, lv_color_hex(0xFF7F48), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_img_recolor_opa(rightDryImage, 255, LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_state(rightDryImage, LV_STATE_CHECKED);
    rightTemp = CreateLabel(rightChamber, "26℃", 87, 8, LV_SIZE_CONTENT, LV_SIZE_CONTENT, lv_font22.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(rightTemp, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(rightTemp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(rightTemp, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(rightTemp, rightDryImage, LV_ALIGN_OUT_RIGHT_MID, 2, 0);
    lv_obj_set_style_text_color(rightTemp, lv_color_hex(0xFF7F48), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_add_state(rightTemp, LV_STATE_CHECKED);
    ShowHumidity(info->humidity);
    ShowProRow(1);
    return panel;
}

void ColorBoxRefresh(void)
{
    char boxes;
    boxes = CountCfsBoxes();
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:2458", "lgm refresh multicolorbox, num %d", boxes);
    int width = boxes > 1 ? 450 : 537;
    int height = 278;
    ColorBoxDrawSlot(GetRackSlot());
    CfsBox *box = NULL;
    if (boxes != 0) {
        if (settingsImage != NULL)
            lv_obj_clear_flag(settingsImage, LV_OBJ_FLAG_HIDDEN);
        if (guideButton != NULL)
            lv_obj_clear_flag(guideButton, LV_OBJ_FLAG_HIDDEN);
        if (slotArea != NULL) {
            lv_obj_clear_flag(slotArea, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_size(slotArea, width, height);
        }
        if (introPanel != NULL)
            lv_obj_add_flag(introPanel, LV_OBJ_FLAG_HIDDEN);
        if (slotRow != NULL) {
            lv_obj_set_size(slotRow, width, height);
            lv_obj_set_style_pad_left(slotRow, 30, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_right(slotRow, 40, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        if (!HasCfsBox(shownBox))
            shownBox = GetFirstCfsBoxIndex();
        if (boxes > 1) {
            if (slotRow != NULL) {
                lv_obj_set_style_pad_left(slotRow, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_set_style_pad_right(slotRow, 15, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            DeleteObj(&boxTabs);
            boxTabs = CreateBoxTabs(boxPanel, 600, 30, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31));
        } else if (boxTabs != NULL) {
            lv_obj_add_flag(boxTabs, LV_OBJ_FLAG_HIDDEN);
        }
        if (!isRackChosen) {
            if (IsBoxEmpty(shownBox)) {
                isRackChosen = true;
                chosenPosition = 254;
            } else if (IsPositionEmpty(chosenPosition)) {
                for (int i = 0; i <= 3; i++) {
                    if (!IsPositionEmpty(shownBox * 4 + i)) {
                        chosenPosition = shownBox * 4 + i;
                        break;
                    }
                }
            }
        }
        ColorBoxDrawBox(shownBox);
        ColorBoxMarkRack();
        if (hasCfs && IsPrintHomeShown())
            PrintHomeShowCfs();
        ShowCfsVersions();
        box = GetFirstCfsBox();
        ManualDrySettingRefresh();
        ShowCfsDrying();
        AutoDrySettingRefresh();
    } else {
        if (settingsImage != NULL)
            lv_obj_add_flag(settingsImage, LV_OBJ_FLAG_HIDDEN);
        if (guideButton != NULL)
            lv_obj_add_flag(guideButton, LV_OBJ_FLAG_HIDDEN);
        if (introPanel != NULL)
            lv_obj_clear_flag(introPanel, LV_OBJ_FLAG_HIDDEN);
        if (boxTabs != NULL)
            lv_obj_add_flag(boxTabs, LV_OBJ_FLAG_HIDDEN);
        if (slotArea != NULL)
            lv_obj_add_flag(slotArea, LV_OBJ_FLAG_HIDDEN);
        if (hasCfs && IsPrintHomeShown())
            PrintHomeShowCfs();
        isRackChosen = true;
        chosenPosition = 254;
        ColorBoxMarkRack();
    }
    ShowHintPanel();
    MachineRFID_TestShowBox(box, GetRackSlot());
}

static void CreateSlotArea(unsigned char box)
{
    char boxes = CountCfsBoxes();
    int width = boxes > 1 ? 450 : 537;
    int height = 278;
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:2635", "ui_uiMultiColorSignalBox_screen_init");
    if (boxPanel == NULL)
        return;
    int textWidth = 269;
    int x = 239;
    int y = 58;
    lv_font_t *font = lv_font22.font;
    introPanel = CreatePanel(boxPanel, 143, 13, 537, 278, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x3B3B3E), 255,
                             2);
    lv_obj_set_style_radius(introPanel, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(introPanel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    if (deviceModel == 1015) {
        if (strcmp(GetSystemConfig().modelStr, "Z2") == 0) {
            CreateImage(introPanel, &ui_img_multi_color_box_214x256_2, 43, 13, 213, 255, 0);
        } else {
            CreateImage(introPanel, &ui_img_multi_color_box_214x255_2, 43, 13, 213, 255, 0);
        }
    } else if (deviceModel == 1014) {
        if (strcmp(GetSystemConfig().modelStr, "GS-04") == 0) {
            CreateImage(introPanel, &ui_img_multi_color_box_214x256_1, 43, 13, 214, 255, 0);
        } else {
            CreateImage(introPanel, &ui_img_multi_color_box_214x257, 43, 13, 214, 255, 0);
        }
    } else if (deviceModel == 1017) {
        x = 290;
        y = 48;
        textWidth = 240;
        font = lv_font20.font;
        CreateImage(introPanel, &ui_img_multi_color_box_412x272, 0, 5, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    } else if (deviceModel == 1018) {
        CreateImage(introPanel, &ui_img_multi_color_box_219x261, 53, 13, 217, 255, 0);
    } else {
        CreateImage(introPanel, &ui_img_multi_color_box_214x255_1, 43, 13, 217, 255, 0);
    }
    introLabel = CreateLabel(introPanel, textTheCrealityFilamentSystemCFSIs[GetLanguage()], x, y, textWidth,
                             LV_SIZE_CONTENT, font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(introLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(introLabel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(introLabel, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    slotArea = CreateSlots(boxPanel, 143, 13, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31),
                           box);
}

void ColorBoxOpen(lv_obj_t *parent, bool open)
{
    LV_UNUSED(parent);
    if (boxWindow == NULL)
        return;
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:2705", "ui_MultiColorBoxWin open = %d", open);
    if (open) {
        lv_obj_clear_flag(boxWindow, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(boxWindow, LV_OBJ_FLAG_HIDDEN);
    }
    ColorBoxHideSettings();
    CloseMaterialInfo();
    CloseMaterialEdit();
}

void ColorBoxCreate(lv_obj_t *parent)
{
    char boxes = CountCfsBoxes();
    LV_UNUSED(boxes);
    shownBox = 0;
    boxWindow = CreatePanel(parent, 80, 50, 720, 430, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x232426), 255, 0);
    lv_obj_set_style_radius(boxWindow, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(boxWindow, LV_OBJ_FLAG_HIDDEN);
    boxPanel = CreatePanel(boxWindow, 12, 10, 695, 406, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255,
                           0);
    CreateRack(boxPanel, 13, 12, 119, 278, GetRackSlot());
    CreateSlotArea(shownBox);
    hintPanel = CreatePanel(boxPanel, 13, 292, 690, 40, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255,
                            0);
    hintDot = lv_obj_create(hintPanel);
    lv_obj_set_pos(hintDot, 0, -1);
    lv_obj_set_size(hintDot, 13, 13);
    lv_obj_set_style_align(hintDot, LV_ALIGN_LEFT_MID, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(hintDot, lv_color_hex(0x07C877), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(hintDot, LV_RADIUS_CIRCLE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(hintDot, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    hintLabel = CreateLabel(hintPanel, textSelectASlotThenTapLoad[GetLanguage()], 20, -3, 670, 25, lv_font20.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_letter_space(hintLabel, -1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(hintLabel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(hintLabel, LV_ALIGN_LEFT_MID, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(hintLabel, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "nozzle_fila_empty.png");
    nozzleImage = CreateImage(boxPanel, text, 20, 347, 29, 38, 1);
    settingsImage = CreateImage(boxPanel, &ui_img_multi_color_box_38x34, 203, 347, 39, 35, 1);
    lv_obj_add_flag(settingsImage, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(settingsImage, (void *)ui_event_openSettings, LV_EVENT_CLICKED, NULL);
    guideButton = CreateButton(boxPanel, 285, 336, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x28292D),
                               255, 1);
    lv_obj_add_event_cb(guideButton, (void *)ui_event_guideButton, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_bg_opa(guideButton, 111, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_radius(guideButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(guideButton, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    guideLabel = CreateLabel(guideButton, textGuide[GetLanguage()], 0, 0, 116, 54, lv_font25.font,
                             LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(guideLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(guideLabel, LV_ALIGN_CENTER);
    loadButton = CreateButton(boxPanel, 425, 336, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F), 255,
                              0);
    lv_obj_add_event_cb(loadButton, ui_event_loadButton, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_bg_opa(loadButton, 111, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_set_style_radius(loadButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    loadLabel = CreateLabel(loadButton, textLoad[GetLanguage()], 0, 0, 116, 54, lv_font25.font,
                            LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(loadLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(loadLabel, LV_ALIGN_CENTER);
    lv_obj_set_style_text_opa(loadLabel, 111, LV_PART_MAIN | LV_STATE_DISABLED);
    unloadButton = CreateButton(boxPanel, 565, 336, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F),
                                255, 0);
    lv_obj_add_event_cb(unloadButton, ui_event_unloadButton, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_radius(unloadButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(unloadButton, 111, LV_PART_MAIN | LV_STATE_DISABLED);
    unloadLabel = CreateLabel(unloadButton, textUnload[GetLanguage()], 0, 0, 116, 54, lv_font25.font,
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(unloadLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(unloadLabel, LV_ALIGN_CENTER);
    lv_obj_set_style_text_opa(unloadLabel, 111, LV_PART_MAIN | LV_STATE_DISABLED);
    ColorBoxRefresh();
    CreateSettings(parent);
    WriteMaterialOptions();
    ForgetColorSlots();
}

static void AlignButtons(void)
{
    if (boxPanel != NULL && unloadButton != NULL)
        lv_obj_align_to(unloadButton, boxPanel, LV_ALIGN_TOP_RIGHT, -20, 336);
    if (unloadButton != NULL && loadButton != NULL)
        lv_obj_align_to(loadButton, unloadButton, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    if (loadButton != NULL && guideButton != NULL)
        lv_obj_align_to(guideButton, loadButton, LV_ALIGN_OUT_LEFT_MID, -20, 0);
    if (guideButton != NULL && settingsImage != NULL)
        lv_obj_align_to(settingsImage, guideButton, LV_ALIGN_OUT_LEFT_MID, -43, 0);
}

void ColorBoxShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (unloadLabel != NULL) {
        lv_label_set_text(unloadLabel, textUnload[language]);
        FitLabel(unloadLabel, lv_font25.font, 0, 0, 220, 0);
        lv_obj_update_layout(unloadButton);
        FitButton(unloadButton, unloadLabel, 10, 0, 116, 60);
    }
    if (loadLabel != NULL) {
        lv_label_set_text(loadLabel, textLoad[language]);
        FitLabel(loadLabel, lv_font25.font, 0, 0, 220, 0);
        lv_obj_update_layout(loadButton);
        FitButton(loadButton, loadLabel, 10, 0, 116, 60);
    }
    if (guideLabel != NULL) {
        lv_label_set_text(guideLabel, textGuide[language]);
        FitLabel(guideLabel, lv_font25.font, 0, 0, 220, 0);
        lv_obj_update_layout(guideButton);
        FitButton(guideButton, guideLabel, 10, 0, 106, 60);
    }
    AlignButtons();
    if (hintLabel != NULL && CountCfsBoxes() != 0 && moveStep != 0)
        lv_label_set_text(hintLabel, textSelectASlotThenTapLoad[language]);
    if (rackTitle != NULL) {
        lv_label_set_text(rackTitle, textSpoolHolder[language]);
        FitLabelFont(rackTitle, 66, lv_font22.font, lv_font18.font, 0);
    }
    if (introLabel != NULL) {
        lv_label_set_text(introLabel, textTheCrealityFilamentSystemCFSIs[language]);
        if (language == 2 || language == 4 || language == 6 || language == 7 || language == 8) {
            if (deviceModel == 1017) {
                lv_obj_set_style_text_font(introLabel, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            } else {
                lv_obj_set_style_text_font(introLabel, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        } else if (deviceModel == 1017) {
            lv_obj_set_style_text_font(introLabel, lv_font20.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_obj_set_style_text_font(introLabel, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    ShowSettingsLanguage();
}

void ColorBoxBlockButtons(bool block)
{
    if (block) {
        if (loadButton != NULL)
            lv_obj_add_state(loadButton, LV_STATE_DISABLED);
        if (unloadButton != NULL)
            lv_obj_add_state(unloadButton, LV_STATE_DISABLED);
        if (loadLabel != NULL)
            lv_obj_add_state(loadLabel, LV_STATE_DISABLED);
        if (unloadLabel != NULL)
            lv_obj_add_state(unloadLabel, LV_STATE_DISABLED);
    } else {
        if (loadButton != NULL)
            lv_obj_clear_state(loadButton, LV_STATE_DISABLED);
        if (unloadButton != NULL)
            lv_obj_clear_state(unloadButton, LV_STATE_DISABLED);
        if (loadLabel != NULL)
            lv_obj_clear_state(loadLabel, LV_STATE_DISABLED);
        if (unloadLabel != NULL)
            lv_obj_clear_state(unloadLabel, LV_STATE_DISABLED);
        if (hintLabel != NULL)
            lv_label_set_text(hintLabel, textSelectASlotThenTapLoad[GetLanguage()]);
    }
}

static void ShowHintPanel(void)
{
    if (CountCfsBoxes() != 0) {
        if (hintPanel != NULL)
            lv_obj_clear_flag(hintPanel, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (moveStep == 0)
            return;
        if (hintPanel != NULL)
            lv_obj_add_flag(hintPanel, LV_OBJ_FLAG_HIDDEN);
    }
}

void ColorBoxSetStep(int step)
{
    moveStep = step;
    if (moveStep != 0) {
        if (IsPrintOver() || IsPrintInPause())
            ColorBoxBlockButtons(false);
    }
}

static void ShowHint(const char *text)
{
    if (hintPanel != NULL)
        lv_obj_clear_flag(hintPanel, LV_OBJ_FLAG_HIDDEN);
    lv_label_set_text(hintLabel, text);
}

static void ShowLoadStep(int step)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:2965", "-------proccess : %d", step);
    if (step > 0 && step <= 99) {
        ColorBoxSetStep(0);
    } else if (step > 99) {
        ColorBoxSetStep(2);
        ForgetMovePosition();
    }
    if (step > 10 && step <= 30)
        wasMoving = true;
    unsigned char language = GetLanguage();
    unsigned int kind = step;
    switch (kind) {
    case 11:
        ColorBoxBlockButtons(true);
        if (IsFilamentMissing()) {
            ShowHint(textPleaseInsertFilament[GetLanguage()]);
        } else {
            char text[256] = {0};
            snprintf(text, sizeof(text), "%s (%d-%d℃)", textNozzleHeating_2[language], nozzleTemp, nozzleTarget);
            isHeating = true;
            ShowHint(text);
        }
        break;
    case 12:
        if (IsFilamentMissing()) {
            ShowHint(textPleaseInsertFilament[GetLanguage()]);
        } else {
            isHeating = false;
            ShowHint(textExtruding[language]);
        }
        break;
    case 31: {
        ColorBoxBlockButtons(true);
        isHeating = true;
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s (%d-%d℃)", textNozzleHeating_2[language], nozzleTemp, nozzleTarget);
        ShowHint(text);
    } break;
    case 32:
        isHeating = false;
        ShowHint(textCutOffTheFilament[language]);
        break;
    case 33:
        isHeating = false;
        ShowHint(textRetractTheFilament[language]);
        break;
    case 34:
        isHeating = false;
        ShowHint(textFeedNewFilamentToTheExtruder[language]);
        break;
    case 35:
        isHeating = false;
        ShowHint(textFlushOldFilament[language]);
        break;
    case 100: {
        isHeating = false;
        if (wasMoving) {
            if (IsFilamentMissing()) {
                ShowHint(textPleaseInsertFilament[GetLanguage()]);
            } else {
                ShowHint(textFinish_1[GetLanguage()]);
            }
            wasMoving = false;
        } else {
            ShowHint(textFinish_1[GetLanguage()]);
        }
        lv_timer_t *timer = lv_timer_create(EndMove, 2000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        break;
    }
    default:
        break;
    }
}

static void ShowUnloadStep(int step)
{
    if (step > 0 && step <= 99) {
        ColorBoxSetStep(0);
    } else if (step > 99) {
        ColorBoxSetStep(2);
        ForgetMovePosition();
    }
    unsigned char language = GetLanguage();
    switch (step) {
    case 11: {
        isHeating = true;
        ColorBoxBlockButtons(true);
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s (%d-%d℃)", textNozzleHeating_2[language], nozzleTemp, nozzleTarget);
        ShowHint(text);
    } break;
    case 12:
        isHeating = false;
        ShowHint(textCutOffTheFilament[language]);
        break;
    case 13:
        isHeating = false;
        ShowHint(textPleaseManuallyRemoveTheSpoolHolder[language]);
        break;
    case 31: {
        isHeating = true;
        char text[256] = {0};
        snprintf(text, sizeof(text), "%s (%d-%d℃)", textNozzleHeating_2[language], nozzleTemp, nozzleTarget);
        ColorBoxBlockButtons(true);
        ShowHint(text);
    } break;
    case 32:
        isHeating = false;
        ShowHint(textCutOffTheFilament[language]);
        break;
    case 33:
        isHeating = false;
        ShowHint(textRetractTheFilament[language]);
        break;
    case 100: {
        isHeating = false;
        ShowHint(textFinish_2[language]);
        lv_timer_t *timer = lv_timer_create(EndMove, 2000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        break;
    }
    default:
        break;
    }
}

void ColorBoxShowStep(int action, int step)
{
    if (action == 1) {
        ShowLoadStep(step);
    } else {
        ShowUnloadStep(step);
    }
}

bool IsFilamentMoving(void)
{
    return moveStep == 0;
}

static int ui_event_settingsBack(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ColorBoxHideSettings();
}

static int ui_event_settingSwitch(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED) {
        int i;
        for (i = 0; i <= 4; i++) {
            if (target == settingSwitches[i])
                break;
        }
        bool wasOn = lv_obj_has_state(target, LV_STATE_CHECKED);
        if (wasOn) {
            lv_obj_clear_state(target, LV_STATE_CHECKED);
        } else {
            lv_obj_add_state(target, LV_STATE_CHECKED);
        }
        if (i <= 4) {
            switch (i) {
            case 0:
                CmdSetCfsFilamentDetect(wasOn);
                break;
            case 1:
                CmdSetCfsCheckOnStart(wasOn);
                break;
            case 2:
                CmdSetCfsCapacityUpdate(wasOn);
                break;
            case 3:
                CmdSetCfsAutoRefill(wasOn);
                break;
            default:
                break;
            }
        }
    }
}

static int ui_event_autoDry(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:3217", "-------enter auto dry setting");
        ChangePage(41);
    }
}

void CreateWideSwitch(lv_obj_t *parent, int x, int y, const char *title, const char *text, const lv_font_t *textFont,
                      int index, void (*callback)(lv_event_t *))
{
    if (index > 4) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_box.c:3225", "ui_DrawSwitchItem: index is %d");
        return;
    }
    lv_obj_t *panel = CreatePanel(parent, x, y, 660, 90, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x2D2E31), 255,
                                  0);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (callback != NULL) {
        lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(panel, callback, LV_EVENT_ALL, NULL);
    }
    settingTitles[index] = CreateLabel(panel, title, 0, 0, 560, LV_SIZE_CONTENT, lv_font25.font,
                                       LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(settingTitles[index], LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(settingTitles[index], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    settingSwitches[index] = lv_switch_create(panel);
    lv_obj_set_size(settingSwitches[index], 74, 36);
    lv_obj_align_to(settingSwitches[index], settingTitles[index], LV_ALIGN_OUT_RIGHT_TOP, 20, 0);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(settingSwitches[index], 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_add_event_cb(settingSwitches[index], (void *)ui_event_settingSwitch, LV_EVENT_ALL, settingSwitches[index]);
    settingTexts[index] = CreateLabel(panel, text, 0, 38, 540, 56, textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(settingTexts[index], settingTitles[index], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 10);
    lv_obj_set_style_text_align(settingTexts[index], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(settingTexts[index], lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(settingTexts[index], LV_OBJ_FLAG_SCROLLABLE);
    if (index == 2)
        lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
}

static void CreateSwitch(lv_obj_t *parent, int x, int y, const char *title, const char *text, const lv_font_t *textFont,
                         int index)
{
    if (index > 4) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_box.c:3282", "ui_DrawSwitchItem: index is %d");
        return;
    }
    settingTitles[index] = CreateLabel(parent, title, x, y, 560, LV_SIZE_CONTENT, lv_font25.font,
                                       LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(settingTitles[index], LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(settingTitles[index], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    settingSwitches[index] = lv_switch_create(parent);
    lv_obj_set_size(settingSwitches[index], 74, 36);
    lv_obj_align_to(settingSwitches[index], settingTitles[index], LV_ALIGN_OUT_RIGHT_TOP, 20, 0);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0x43454A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(settingSwitches[index], 30, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0x5F646C), LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_KNOB | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(settingSwitches[index], lv_color_hex(0xFFFFFF), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(settingSwitches[index], 255, LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_add_event_cb(settingSwitches[index], (void *)ui_event_settingSwitch, LV_EVENT_ALL, settingSwitches[index]);
    settingTexts[index] = CreateLabel(parent, text, 0, 38, 540, LV_SIZE_CONTENT, textFont,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(settingTexts[index], settingTitles[index], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
    lv_obj_set_style_text_align(settingTexts[index], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(settingTexts[index], lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(settingTexts[index], LV_OBJ_FLAG_SCROLLABLE);
    if (index == 2) {
        lv_obj_add_flag(settingTexts[index], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(settingSwitches[index], LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(settingTitles[index], LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowSettingsLanguage(void)
{
    unsigned char language = GetLanguage();
    lv_font_t *textFont = lv_font22.font;
    if (GetLanguage() != 0)
        textFont = lv_font18.font;
    if (settingsTitle != NULL)
        lv_label_set_text(settingsTitle, textCFSSetting[language]);
    if (settingsBackLabel != NULL)
        lv_label_set_text(settingsBackLabel, textBack[language]);
    if (settingTitles[0] != NULL)
        lv_label_set_text(settingTitles[0], textInsertionDetection[language]);
    if (settingTexts[0] != NULL) {
        lv_label_set_text(settingTexts[0], textUponInsertionTheSystemAutoReads[language]);
        lv_obj_set_style_text_font(settingTexts[0], textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (settingTitles[1] != NULL)
        lv_label_set_text(settingTitles[1], textStartupDetection[language]);
    if (settingTexts[1] != NULL) {
        lv_label_set_text(settingTexts[1], textUponStartupTheSystemAutoReads[language]);
        lv_obj_set_style_text_font(settingTexts[1], textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
    if (settingTitles[2] != NULL)
        lv_label_set_text(settingTitles[2], textUpdateRemainingFilament[language]);
    if (settingTexts[2] != NULL) {
        lv_obj_set_style_text_font(settingTexts[2], textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(settingTexts[2], textSystemEstimatesAndUpdatesRemainingFilament[language]);
    }
    if (settingTitles[3] != NULL)
        lv_label_set_text(settingTitles[3], textAutoRefill_1[language]);
    if (settingTexts[3] != NULL) {
        lv_obj_set_style_text_font(settingTexts[3], textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(settingTexts[3], textAutoSwitchToIdenticalFilamentWhen[language]);
    }
    if (settingTitles[4] != NULL)
        lv_label_set_text(settingTitles[4], textAutoDehumidifying[language]);
    if (settingTexts[4] != NULL) {
        lv_obj_set_style_text_font(settingTexts[4], textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(settingTexts[4], textWhenAutoDehumidifyingIsEnabledThe[language]);
    }
    AlignSettings();
}

int ui_event_closeBoxSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        ColorBoxHideSettings();
}

static int ui_event_openSettings(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        CmdGetCfsFilamentDetect();
        CmdGetCfsCheckOnStart();
        CmdGetCfsAutoRefill();
        lv_obj_clear_flag(settingsPanel, LV_OBJ_FLAG_HIDDEN);
    }
}

static void CreateSettings(lv_obj_t *parent)
{
    lv_font_t *textFont = lv_font22.font;
    if (GetLanguage() != 0)
        textFont = lv_font18.font;
    settingsPanel = CreatePanel(parent, 80, 0, 720, 480, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x232426), 255,
                                0);
    lv_obj_set_style_radius(settingsPanel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(settingsPanel, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *panel = CreatePanel(settingsPanel, 12, 12, 696, 456, LV_PART_MAIN | LV_STATE_DEFAULT,
                                  lv_color_hex(0x2D2E31), 255, 0);
    settingsTitle = CreateLabel(panel, textCFSSetting[GetLanguage()], 24, 20, 600, 38, lv_font25.font,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(settingsTitle, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settingsTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(settingsTitle, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(settingsTitle, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    int row = 0;
    CreateBox(panel, 20, 58, 660, 1, lv_color_hex(0x17CC5F), 255, 0);
    CreateSwitch(panel, 24, row++ * 90 + 75, textInsertionDetection[GetLanguage()],
                 textUponInsertionTheSystemAutoReads[GetLanguage()], textFont, 0);
    CreateSwitch(panel, 24, row++ * 90 + 75, textStartupDetection[GetLanguage()],
                 textUponStartupTheSystemAutoReads[GetLanguage()], textFont, 1);
    CreateSwitch(panel, 24, row++ * 90 + 75, textUpdateRemainingFilament[GetLanguage()],
                 textSystemEstimatesAndUpdatesRemainingFilament[GetLanguage()], textFont, 2);
    row = 2;
    CreateSwitch(panel, 24, row++ * 90 + 75, textAutoRefill_1[GetLanguage()],
                 textAutoSwitchToIdenticalFilamentWhen[GetLanguage()], textFont, 3);
    settingTitles[4] = CreateLabel(panel, textAutoDehumidifying[GetLanguage()], 24, row * 90 + 75, 506, LV_SIZE_CONTENT,
                                   lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(settingTitles[4], LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(settingTitles[4], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    settingSwitches[4] = lv_obj_create(panel);
    lv_obj_set_size(settingSwitches[4], 116, 50);
    lv_obj_align_to(settingSwitches[4], settingTitles[4], LV_ALIGN_OUT_RIGHT_TOP, 20, 0);
    lv_obj_add_flag(settingSwitches[4], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_pad_all(settingSwitches[4], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(settingSwitches[4], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settingSwitches[4], 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_side(settingSwitches[4], LV_BORDER_SIDE_NONE, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(settingSwitches[4], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_event_cb(settingSwitches[4], (void *)ui_event_autoDry, LV_EVENT_ALL, settingSwitches[row]);
    lv_obj_t *line __attribute__((unused)) = CreateImage(settingSwitches[4], &ui_img_shared_14x28, 0, -11,
                                                         LV_SIZE_CONTENT, LV_SIZE_CONTENT, 8);
    settingTexts[4] = CreateLabel(panel, textWhenAutoDehumidifyingIsEnabledThe[GetLanguage()], 0, 38, 536,
                                  LV_SIZE_CONTENT, textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(settingTexts[4], settingTitles[4], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);
    lv_obj_set_style_text_align(settingTexts[4], LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(settingTexts[4], lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(settingTexts[4], LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_text_line_space(settingTexts[4], -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    AlignSettings();
    settingsBackButton = CreateButton(panel, 565, 386, 116, 54, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F),
                                      255, 0);
    lv_obj_add_event_cb(settingsBackButton, (void *)ui_event_settingsBack, LV_EVENT_CLICKED, NULL);
    lv_obj_set_style_radius(settingsBackButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(settingsBackButton, 111, LV_PART_MAIN | LV_STATE_DISABLED);
    settingsBackLabel = CreateLabel(settingsBackButton, textBack[GetLanguage()], 0, 0, 116, 54, lv_font25.font,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_height(settingsBackLabel, LV_SIZE_CONTENT);
    lv_obj_set_align(settingsBackLabel, LV_ALIGN_CENTER);
}

static int ui_event_guideToLoad(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (guideShown != NULL)
            lv_obj_add_flag(guideShown, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(guideLoad, LV_OBJ_FLAG_HIDDEN);
        guideShown = guideLoad;
    }
}

static int ui_event_guideToLights(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (guideShown != NULL)
            lv_obj_add_flag(guideShown, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(guideLights, LV_OBJ_FLAG_HIDDEN);
        guideShown = guideLights;
    }
}

static int ui_event_guideToControl(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (guideShown != NULL)
            lv_obj_add_flag(guideShown, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(guideControl, LV_OBJ_FLAG_HIDDEN);
        guideShown = guideControl;
    }
}

static lv_obj_t *CreateGuideLoad(lv_obj_t *parent)
{
    lv_color_t back = lv_color_hex(0x29292C);
    lv_obj_t *dialog = CreatePanel(parent, 20, 30, 760, 420, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(dialog, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char language = GetLanguage();
    char text[256] = {0};
    snprintf(text, sizeof(text), "1/3 %s", textLoadFilament[language]);
    lv_obj_t *title = CreateLabel(dialog, text, 19, 12, 500, 33, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(title, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(title, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    guideLoadImage = CreateImage(dialog, &ui_img_multi_color_box_364x234_1, 35, 50, LV_SIZE_CONTENT, LV_SIZE_CONTENT,
                                 0);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_box_guide.png");
    guideBoxImage = CreateImage(dialog, text, 427, 25, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_t *nextButton = CreatePanel(dialog, 726, 108, 30, 100, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(nextButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(nextButton, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(nextButton, (void *)ui_event_guideToLights, LV_EVENT_CLICKED, NULL);
    lv_obj_set_ext_click_area(nextButton, 60);
    lv_obj_t *nextImage = CreateImage(nextButton, &ui_img_shared_14x28, 10, 60, 14, 28, 0);
    LV_UNUSED(nextImage);
    lv_font_t *textFont = lv_font22.font;
    if (language == 9)
        textFont = lv_font18.font;
    lv_obj_t *button1 = CreateRoundButton(dialog, 413, 255, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F),
                                          255, 12, "1", NULL);
    lv_obj_set_style_border_width(button1, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *filament = CreateLabel(dialog, textFilament_2[language], 438, 253, 73, 45, textFont,
                                     LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(filament, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(filament, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *button2 = CreateRoundButton(dialog, 518, 255, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F),
                                          255, 12, "2", NULL);
    lv_obj_set_style_border_width(button2, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *indicator = CreateLabel(dialog, textIndicator[language], 544, 253, 95, 45, textFont,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(indicator, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(indicator, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *button3 = CreateRoundButton(dialog, 643, 255, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F),
                                          255, 12, "3", NULL);
    lv_obj_set_style_border_width(button3, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *blackButton = CreateLabel(dialog, textBlackButton[language], 668, 253, 90, 45, textFont,
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(blackButton, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(blackButton, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *step1 = CreateLabel(dialog, text1SelectTheTargetSpool[language], 33, 300, 350, 99, lv_font22.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(step1, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(step1, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *step2 = CreateLabel(dialog, text2WhiteLightsFlashInSequence[language], 418, 303, 342, LV_SIZE_CONTENT,
                                  lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(step2, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(step2, -3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_update_layout(step2);
    lv_coord_t height = lv_obj_get_height(step2);
    if (height > 96)
        lv_obj_set_style_text_font(step2, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    guideLoadTitle = title;
    guideFilament = filament;
    guideIndicator = indicator;
    guideBlackButton = blackButton;
    guideStep1 = step1;
    guideStep2 = step2;
    return dialog;
}

static void ShowGuideLoadLanguage(void)
{
    unsigned char language = GetLanguage();
    if (guideLoadTitle != NULL)
        lv_label_set_text_fmt(guideLoadTitle, "1/3 %s", textLoadFilament[language]);
    if (guideFilament != NULL) {
        lv_font_t *textFont = lv_font22.font;
        if (language == 9)
            textFont = lv_font18.font;
        lv_obj_set_style_text_font(guideFilament, textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(guideFilament, textFilament_2[language]);
    }
    if (guideIndicator != NULL) {
        lv_font_t *font2 = lv_font22.font;
        if (language == 9)
            font2 = lv_font18.font;
        lv_obj_set_style_text_font(guideIndicator, font2, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(guideIndicator, textIndicator[language]);
    }
    if (guideBlackButton != NULL) {
        lv_font_t *font3 = lv_font22.font;
        if (language == 9)
            font3 = lv_font18.font;
        lv_obj_set_style_text_font(guideBlackButton, font3, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(guideBlackButton, textBlackButton[language]);
    }
    if (guideStep1 != NULL)
        lv_label_set_text(guideStep1, text1SelectTheTargetSpool[language]);
    if (guideStep2 != NULL) {
        lv_obj_set_style_text_font(guideStep2, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(guideStep2, text2WhiteLightsFlashInSequence[language]);
        lv_obj_update_layout(guideStep2);
        lv_coord_t height = lv_obj_get_height(guideStep2);
        if (height > 96)
            lv_obj_set_style_text_font(guideStep2, lv_font18.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}

static lv_obj_t *CreateGuideLights(lv_obj_t *parent)
{
    lv_color_t back = lv_color_hex(0x29292C);
    lv_obj_t *dialog = CreatePanel(parent, 20, 30, 760, 420, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(dialog, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_HIDDEN);
    unsigned char language = GetLanguage();
    char text[256] = {0};
    snprintf(text, sizeof(text), "2/3 %s", textFilamentStatusIndicator[language]);
    lv_obj_t *title = CreateLabel(dialog, text, 19, 12, 500, 33, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(title, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(title, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *backButton = CreatePanel(dialog, 0, 108, 30, 100, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(backButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(backButton, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(backButton, (void *)ui_event_guideToLoad, LV_EVENT_CLICKED, NULL);
    lv_obj_set_ext_click_area(backButton, 60);
    lv_obj_t *backImage = CreateImage(backButton, &ui_img_shared_14x28, 10, 60, 14, 28, 0);
    lv_img_set_angle(backImage, 1800);
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_box_guide2.png");
    guideLightsImage = CreateImage(dialog, text, 55, 108, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 0);
    lv_obj_t *nextButton = CreatePanel(dialog, 726, 108, 30, 100, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(nextButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(nextButton, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(nextButton, (void *)ui_event_guideToControl, LV_EVENT_CLICKED, NULL);
    lv_obj_set_ext_click_area(nextButton, 60);
    lv_obj_t *nextImage = CreateImage(nextButton, &ui_img_shared_14x28, 10, 60, 14, 28, 0);
    LV_UNUSED(nextImage);
    lv_obj_t *dot1 = CreatePanel(dialog, 326, 69, 8, 8, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0xFFFFFF), 255,
                                 0);
    lv_obj_set_style_radius(dot1, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *whiteOn = CreateLabel(dialog, textWhiteLightOn[language], 339, 57, 340, 32, lv_font22.font,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(whiteOn, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_font_t *textFont = lv_font22.font;
    if (language == 9)
        textFont = lv_font20.font;
    lv_obj_t *whiteOnText = CreateLabel(dialog, textFilamentNotInUseCanBe[language], 339, 87, 360, 64, textFont,
                                        LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(whiteOnText, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(whiteOnText, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(whiteOnText, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *dot2 = CreatePanel(dialog, 326, 158, 8, 8, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0xFFFFFF), 255,
                                 0);
    lv_obj_set_style_radius(dot2, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *whiteFlashing = CreateLabel(dialog, textWhiteLightFlashing[language], 339, 146, 340, 32, lv_font22.font,
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(whiteFlashing, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *whiteFlashingText = CreateLabel(dialog, textFilamentInUseCannotBePulled[language], 339, 176, 360, 64,
                                              textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(whiteFlashingText, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(whiteFlashingText, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(whiteFlashingText, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *dot3 = CreatePanel(dialog, 326, 247, 8, 8, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0xFF5A51), 255,
                                 0);
    lv_obj_set_style_radius(dot3, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *redOn = CreateLabel(dialog, textRedLightOn[language], 339, 235, 340, 32, lv_font22.font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(redOn, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *redOnText = CreateLabel(dialog, textFilamentIssuePleaseFollowThePrompts[language], 339, 265, 360, 64,
                                      textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(redOnText, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(redOnText, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(redOnText, -4, LV_PART_MAIN | LV_STATE_DEFAULT);
    guideLightsTitle = title;
    guideWhiteOn = whiteOn;
    guideWhiteFlashing = whiteFlashing;
    guideRedOn = redOn;
    guideWhiteOnText = whiteOnText;
    guideWhiteFlashingText = whiteFlashingText;
    guideRedOnText = redOnText;
    return dialog;
}

static void ShowGuideLightsLanguage(void)
{
    unsigned char language = GetLanguage();
    if (guideLightsTitle != NULL)
        lv_label_set_text_fmt(guideLightsTitle, "2/3 %s", textFilamentStatusIndicator[language]);
    if (guideWhiteOn != NULL)
        lv_label_set_text(guideWhiteOn, textWhiteLightOn[language]);
    if (guideWhiteFlashing != NULL)
        lv_label_set_text(guideWhiteFlashing, textWhiteLightFlashing[language]);
    if (guideRedOn != NULL)
        lv_label_set_text(guideRedOn, textRedLightOn[language]);
    lv_font_t *textFont = lv_font22.font;
    if (language == 9)
        textFont = lv_font20.font;
    if (guideWhiteOnText != NULL) {
        lv_obj_set_style_text_font(guideWhiteOnText, textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(guideWhiteOnText, textFilamentNotInUseCanBe[language]);
    }
    if (guideWhiteFlashingText != NULL) {
        lv_obj_set_style_text_font(guideWhiteFlashingText, textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(guideWhiteFlashingText, textFilamentInUseCannotBePulled[language]);
    }
    if (guideRedOnText != NULL) {
        lv_obj_set_style_text_font(guideRedOnText, textFont, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_label_set_text(guideRedOnText, textFilamentIssuePleaseFollowThePrompts[language]);
    }
}

static lv_obj_t *CreateGuideControl(lv_obj_t *parent)
{
    lv_color_t back = lv_color_hex(0x29292C);
    lv_obj_t *dialog = CreatePanel(parent, 20, 30, 760, 420, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(dialog, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(dialog, LV_OBJ_FLAG_HIDDEN);
    unsigned char language = GetLanguage();
    char text[256] = {0};
    snprintf(text, sizeof(text), "3/3 %s", textCFSControl[language]);
    lv_obj_t *title = CreateLabel(dialog, text, 19, 12, 500, 33, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(title, back, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_align(title, LV_ALIGN_TOP_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    guideControlImage = CreateImage(dialog, &ui_img_multi_color_box_364x234_2, 35, 90, 364, 234, 0);
    lv_obj_t *backButton = CreatePanel(dialog, 0, 108, 30, 100, LV_PART_MAIN | LV_STATE_DEFAULT, back, 255, 0);
    lv_obj_set_style_radius(backButton, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(backButton, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(backButton, (void *)ui_event_guideToLights, LV_EVENT_CLICKED, NULL);
    lv_obj_set_ext_click_area(backButton, 60);
    lv_obj_t *backImage = CreateImage(backButton, &ui_img_shared_14x28, 10, 60, 14, 28, 0);
    lv_img_set_angle(backImage, 1800);
    lv_obj_t *dot1 = CreatePanel(dialog, 353, 124, 6, 6, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F), 255,
                                 0);
    lv_obj_set_style_radius(dot1, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    CreateBox(dialog, 357, 126, 68, 2, lv_color_hex(0x17CC5F), 255, 0);
    lv_obj_t *refresh = CreateLabel(dialog, textRFIDRefresh[language], 428, 111, 330, LV_SIZE_CONTENT, lv_font22.font,
                                    LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(refresh, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(refresh, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(refresh, dot1, LV_ALIGN_OUT_RIGHT_MID, 70, 0);
    lv_obj_t *dot2 = CreatePanel(dialog, 353, 169, 6, 6, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F), 255,
                                 0);
    lv_obj_set_style_radius(dot2, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    CreateBox(dialog, 357, 171, 68, 2, lv_color_hex(0x17CC5F), 255, 0);
    lv_obj_t *colorType = CreateLabel(dialog, textFilamentColorTypeIndicator[language], 428, 156, 330, LV_SIZE_CONTENT,
                                      lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(colorType, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(colorType, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(colorType, dot2, LV_ALIGN_OUT_RIGHT_MID, 70, 0);
    lv_obj_t *dot3 = CreatePanel(dialog, 353, 216, 6, 6, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F), 255,
                                 0);
    lv_obj_set_style_radius(dot3, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    CreateBox(dialog, 357, 218, 68, 2, lv_color_hex(0x17CC5F), 255, 0);
    lv_obj_t *connected = CreateLabel(dialog, textSlotCurrentlyConnectedToTheNozzle[language], 428, 203, 330,
                                      LV_SIZE_CONTENT, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(connected, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(connected, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(connected, dot3, LV_ALIGN_OUT_RIGHT_MID, 70, 0);
    lv_obj_t *dot4 = CreatePanel(dialog, 353, 257, 6, 6, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F), 255,
                                 0);
    lv_obj_set_style_radius(dot4, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    CreateBox(dialog, 357, 259, 68, 2, lv_color_hex(0x17CC5F), 255, 0);
    lv_obj_t *edit = CreateLabel(dialog, textEditOrViewFilamentInformation[language], 428, 244, 320, 28, lv_font22.font,
                                 LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(edit, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(edit, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(edit, dot4, LV_ALIGN_OUT_RIGHT_TOP, 70, -10);
    lv_label_set_long_mode(edit, LV_LABEL_LONG_SCROLL);
    lv_obj_t *dot5 = CreatePanel(dialog, 353, 292, 6, 6, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x17CC5F), 255,
                                 0);
    lv_obj_set_style_radius(dot4, 3, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_t *lineDown = CreateBox(dialog, 355, 296, 2, 9, lv_color_hex(0x17CC5F), 255, 0);
    lv_obj_t *lineRight = CreateBox(dialog, 355, 303, 70, 2, lv_color_hex(0x17CC5F), 255, 0);
    lv_obj_t *climate = CreateLabel(dialog, textChamberTemperatureHumidityDrying[language], 428, 288, 330,
                                    LV_SIZE_CONTENT, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(climate, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(climate, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(climate, dot5, LV_ALIGN_OUT_RIGHT_TOP, 70, -1);
    guideControlTitle = title;
    guideRefresh = refresh;
    guideColorType = colorType;
    guideConnected = connected;
    guideEdit = edit;
    guideClimate = climate;
    guideClimateDot = dot5;
    guideClimateDown = lineDown;
    guideClimateLine = lineRight;
    return dialog;
}

static void ShowGuideControlLanguage(void)
{
    unsigned char language = GetLanguage();
    if (guideControlTitle != NULL)
        lv_label_set_text_fmt(guideControlTitle, "3/3 %s", textCFSControl[language]);
    if (guideRefresh != NULL)
        lv_label_set_text(guideRefresh, textRFIDRefresh[language]);
    if (guideColorType != NULL)
        lv_label_set_text(guideColorType, textFilamentColorTypeIndicator[language]);
    if (guideConnected != NULL)
        lv_label_set_text(guideConnected, textSlotCurrentlyConnectedToTheNozzle[language]);
    if (guideEdit != NULL)
        lv_label_set_text(guideEdit, textEditOrViewFilamentInformation[language]);
    if (guideClimate != NULL)
        lv_label_set_text(guideClimate, textChamberTemperatureHumidityDrying[language]);
}

void ColorBoxShowGuideLanguage(void)
{
    if (guideDialog == NULL)
        return;
    ShowGuideLoadLanguage();
    ShowGuideLightsLanguage();
    ShowGuideControlLanguage();
}

static void CloseGuide(void)
{
    if (guideDialog != NULL)
        lv_obj_add_flag(guideDialog, LV_OBJ_FLAG_HIDDEN);
    if (guideLoad != NULL)
        lv_obj_add_flag(guideLoad, LV_OBJ_FLAG_HIDDEN);
    if (guideLights != NULL)
        lv_obj_add_flag(guideLights, LV_OBJ_FLAG_HIDDEN);
    if (guideControl != NULL)
        lv_obj_add_flag(guideControl, LV_OBJ_FLAG_HIDDEN);
    guideShown = NULL;
    BlockSideBarByDialog(false);
    ShowSideBar();
}

static int ui_event_closeGuide(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED)
        CloseGuide();
}

static bool ShowGuide(int page, char isPro)
{
    LV_UNUSED(page);
    if (guideDialog == NULL) {
        lv_color_t back __attribute__((unused)) = lv_color_hex(0x29292C);
        lv_obj_t *shade = CreatePanel(lv_scr_act(), 0, 0, 800, 480, LV_PART_MAIN | LV_STATE_DEFAULT,
                                      lv_color_hex(0x000000), 239, 0);
        lv_obj_set_style_radius(shade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(shade, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(shade, NULL, LV_EVENT_CLICKED, NULL);
        guideLoad = CreateGuideLoad(shade);
        guideLights = CreateGuideLights(shade);
        guideControl = CreateGuideControl(shade);
        lv_obj_clear_flag(guideLoad, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(guideLights, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(guideControl, LV_OBJ_FLAG_HIDDEN);
        lv_obj_t *closeImage = CreateImage(shade, &ui_img_shared_23x23, 742, 47, 23, 23, 0);
        lv_obj_add_flag(closeImage, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_ext_click_area(closeImage, 40);
        lv_obj_add_event_cb(closeImage, (void *)ui_event_closeGuide, LV_EVENT_CLICKED, NULL);
        guideDialog = shade;
    } else {
        lv_obj_set_parent(guideDialog, lv_scr_act());
        lv_obj_clear_flag(guideDialog, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(guideLoad, LV_OBJ_FLAG_HIDDEN);
    }
    HideSideBar();
    BlockSideBarByDialog(true);
    guideShown = guideLoad;
    char text[256] = {0};
    if (isPro != 0) {
        if (guideLoadImage != NULL) {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_guide1.png");
            lv_img_set_src(guideLoadImage, text);
        }
        if (guideBoxImage != NULL) {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_cfs_pro_box_guide.png");
            lv_img_set_src(guideBoxImage, text);
        }
        if (guideLightsImage != NULL) {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                     "img_cfs_pro_box_guide2.png");
            lv_img_set_src(guideLightsImage, text);
        }
        if (guideControlImage != NULL) {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_guide3.png");
            lv_img_set_src(guideControlImage, text);
        }
        if (guideClimate != NULL)
            lv_obj_clear_flag(guideClimate, LV_OBJ_FLAG_HIDDEN);
        if (guideClimateDot != NULL)
            lv_obj_clear_flag(guideClimateDot, LV_OBJ_FLAG_HIDDEN);
        if (guideClimateLine != NULL)
            lv_obj_clear_flag(guideClimateLine, LV_OBJ_FLAG_HIDDEN);
        if (guideClimateDown != NULL)
            lv_obj_clear_flag(guideClimateDown, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (guideLoadImage != NULL)
            lv_img_set_src(guideLoadImage, &ui_img_multi_color_box_364x234_1);
        if (guideBoxImage != NULL) {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_box_guide.png");
            lv_img_set_src(guideBoxImage, text);
        }
        if (guideLightsImage != NULL) {
            snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_box_guide2.png");
            lv_img_set_src(guideLightsImage, text);
        }
        if (guideControlImage != NULL)
            lv_img_set_src(guideControlImage, &ui_img_multi_color_box_364x234_2);
        if (guideClimate != NULL)
            lv_obj_add_flag(guideClimate, LV_OBJ_FLAG_HIDDEN);
        if (guideClimateDot != NULL)
            lv_obj_add_flag(guideClimateDot, LV_OBJ_FLAG_HIDDEN);
        if (guideClimateLine != NULL)
            lv_obj_add_flag(guideClimateLine, LV_OBJ_FLAG_HIDDEN);
        if (guideClimateDown != NULL)
            lv_obj_add_flag(guideClimateDown, LV_OBJ_FLAG_HIDDEN);
    }
    return false;
}

static int ui_event_homeBoxes(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        AxisMoveSelectTab(2);
        ChangePage(1);
    }
}

static lv_obj_t *CreateHomeSlot(lv_obj_t *parent, int x, int y, int width, int height, unsigned int radius,
                                CfsSlot *slot, lv_color_t unusedColor, lv_color_t textColor, lv_font_t *font,
                                char bordered)
{
    LV_UNUSED(unusedColor);
    char text[8] = {0};
    if (slot == NULL || font == NULL || parent == NULL)
        return NULL;
    int rgb = slot->color;
    char opa = 255;
    char border = 2;
    if (bordered != 0)
        border = 2;
    if (slot->state == 1) {
        if (slot->editState == 1) {
            strncpy(text, " ", 7);
        } else {
            strncpy(text, "?", 7);
            rgb = NO_COLOR;
            opa = 0;
        }
    } else if (slot->state == 0) {
        strncpy(text, "/", 7);
        rgb = NO_COLOR;
        textColor = lv_color_hex(0x83868B);
        opa = 0;
    } else {
        strncpy(text, " ", 7);
    }
    lv_obj_t *panel = CreatePanel(parent, x, y, width, height, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(rgb), opa,
                                  border);
    if (panel == NULL)
        return NULL;
    lv_obj_set_style_radius(panel, radius, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panel, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panel, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_t *label = CreateLabel(panel, text, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, font,
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    if (label != NULL) {
        lv_obj_set_style_text_color(label, textColor, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_align(label, LV_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(label, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    }
    return panel;
}

static lv_obj_t *CreateSmallBoxes(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_style_selector_t selector,
                                  lv_color_t color)
{
    int i = 0;
    int firstX = 0;
    int unused __attribute__((unused)) = 0;
    int width = 16;
    int height = 16;
    int gap = 2;
    int rowWidth = 70;
    lv_obj_t *panel = lv_obj_create(parent);
    CfsBox *box = NULL;
    lv_obj_set_pos(panel, x, y);
    lv_obj_set_size(panel, 170, 50);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    SetObjBackground(panel, LV_PART_MAIN | LV_STATE_DEFAULT, color, 255, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN_WRAP);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_gap(panel, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 35, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(panel, (void *)ui_event_homeBoxes, LV_EVENT_CLICKED, NULL);
    if (CountCfsBoxes() == 1) {
        width = 18;
        height = width;
        gap = 9;
        rowWidth = 99;
    }
    for (i = 0; i <= 3; i++) {
        box = GetCfsBox(i);
        if (box == NULL || box->present == 0)
            continue;
        lv_obj_t *row = CreatePanel(panel, 0, 0, rowWidth, height, selector, color, 0, 0);
        CreateHomeSlot(row, firstX, 0, width, height, LV_RADIUS_CIRCLE, &box->slots[0], lv_color_hex(0x0000FF),
                       lv_color_hex(0x000000), lv_font14.font, 1);
        CreateHomeSlot(row, gap + width + firstX, 0, width, height, LV_RADIUS_CIRCLE, &box->slots[1],
                       lv_color_hex(0x0000FF), lv_color_hex(0x000000), lv_font14.font, 1);
        CreateHomeSlot(row, (gap + width) * 2 + firstX, 0, width, height, LV_RADIUS_CIRCLE, &box->slots[2],
                       lv_color_hex(0x0000FF), lv_color_hex(0x000000), lv_font14.font, 1);
        CreateHomeSlot(row, (gap + width) * 3 + firstX, 0, width, height, LV_RADIUS_CIRCLE, &box->slots[3],
                       lv_color_hex(0x0000FF), lv_color_hex(0x000000), lv_font14.font, 1);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_HIDDEN);
    }
    return panel;
}

static lv_obj_t *CreateHomeBoxes(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_style_selector_t selector,
                                 lv_color_t color)
{
    int i = 0;
    int firstX = 0;
    int unused __attribute__((unused)) = 0;
    int width = 26;
    int height = 50;
    int gap = 9;
    int rowWidth = 132;
    int rowHeight = 52;
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL)
        return NULL;
    CfsBox *box = NULL;
    lv_obj_set_pos(panel, x, y);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    SetObjBackground(panel, LV_PART_MAIN | LV_STATE_DEFAULT, color, 255, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN_WRAP);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_all(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_gap(panel, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_flex_main_place(panel, LV_FLEX_ALIGN_START, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_column(panel, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    if ((unsigned int)CountCfsBoxes() <= 1) {
        lv_obj_set_size(panel, 132, 52);
    } else {
        lv_obj_set_size(panel, 284, 52);
    }
    signed char count = 0;
    for (i = 0; i <= 3; i++) {
        box = GetCfsBox(i);
        if (box == NULL || box->present == 0)
            continue;
        lv_obj_t *row = CreatePanel(panel, 0, 0, rowWidth, rowHeight, selector, color, 0, 0);
        if (row == NULL)
            continue;
        count++;
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_EVENT_BUBBLE);
        CreateHomeSlot(row, firstX, 0, width, height, 17, &box->slots[0], lv_color_hex(0x0000FF),
                       lv_color_hex(0xFFFFFF), lv_font20.font, 1);
        CreateHomeSlot(row, gap + width + firstX, 0, width, height, 17, &box->slots[1], lv_color_hex(0x0000FF),
                       lv_color_hex(0xFFFFFF), lv_font20.font, 1);
        CreateHomeSlot(row, (gap + width) * 2 + firstX, 0, width, height, 17, &box->slots[2], lv_color_hex(0x0000FF),
                       lv_color_hex(0xFFFFFF), lv_font20.font, 1);
        CreateHomeSlot(row, (gap + width) * 3 + firstX, 0, width, height, 17, &box->slots[3], lv_color_hex(0x0000FF),
                       lv_color_hex(0xFFFFFF), lv_font20.font, 1);
        lv_obj_clear_flag(panel, LV_OBJ_FLAG_HIDDEN);
        if (count == 2)
            break;
    }
    return panel;
}

void DrawSmallBoxes(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_style_selector_t selector, lv_color_t color)
{
    ColorBoxDeleteHomeBoxes();
    homeBoxes = CreateSmallBoxes(parent, x, y, selector, color);
}

void ColorBoxDrawHomeBoxes(lv_obj_t *parent, int x, int y, unsigned int width, lv_color_t color)
{
    ColorBoxDeleteHomeBoxes();
    homeBoxes = CreateHomeBoxes(parent, x, y, width, color);
}

void ColorBoxDrawHomeRack(lv_obj_t *parent, int x, int y, int width, lv_color_t color)
{
    LV_UNUSED(x);
    LV_UNUSED(y);
    LV_UNUSED(width);
    DeleteHomeRack();
    homeRack = CreateHomeSlot(parent, 0, 0, 26, 50, 17, GetRackSlot(), color, lv_color_hex(0xFFFFFF), lv_font20.font,
                              1);
    if (homeRack != NULL)
        lv_obj_align(homeRack, LV_ALIGN_TOP_MID, 0, 58);
}

void DrawOtherBoxes(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, lv_style_selector_t selector, lv_color_t color)
{
    DeleteSmallBoxes();
    smallBoxes = CreateSmallBoxes(parent, x, y, selector, color);
}

void ColorBoxDeleteHomeBoxes(void)
{
    if (homeBoxes != NULL)
        DeleteObj(&homeBoxes);
}

static void DeleteHomeRack(void)
{
    if (homeRack != NULL)
        DeleteObj(&homeRack);
}

static void DeleteSmallBoxes(void)
{
    if (smallBoxes != NULL)
        DeleteObj(&smallBoxes);
}

void ColorBoxHideSettings(void)
{
    if (settingsPanel != NULL)
        lv_obj_add_flag(settingsPanel, LV_OBJ_FLAG_HIDDEN);
}

void ColorBoxShowSettings(void)
{
    if (settingsPanel != NULL)
        lv_obj_clear_flag(settingsPanel, LV_OBJ_FLAG_HIDDEN);
}

void ColorBoxShowFilamentDetect(bool on)
{
    if (settingSwitches[0] != NULL) {
        if (on) {
            lv_obj_add_state(settingSwitches[0], LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(settingSwitches[0], LV_STATE_CHECKED);
        }
    }
}

void ColorBoxShowCheckOnStart(bool on)
{
    if (settingSwitches[1] != NULL) {
        if (on) {
            lv_obj_add_state(settingSwitches[1], LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(settingSwitches[1], LV_STATE_CHECKED);
        }
    }
}

void ColorBoxShowCapacityUpdate(bool on)
{
    if (settingSwitches[2] != NULL) {
        if (on) {
            lv_obj_add_state(settingSwitches[2], LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(settingSwitches[2], LV_STATE_CHECKED);
        }
    }
}

void ColorBoxShowAutoRefill(bool on)
{
    isRefillOn = on;
    if (settingSwitches[3] != NULL) {
        if (on) {
            lv_obj_add_state(settingSwitches[3], LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(settingSwitches[3], LV_STATE_CHECKED);
        }
    }
    if (refillButton != NULL) {
        if (on) {
            lv_obj_clear_flag(refillButton, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(refillButton, LV_OBJ_FLAG_HIDDEN);
        }
    }
    if (proRefillButton != NULL) {
        if (on) {
            lv_obj_clear_flag(proRefillButton, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(proRefillButton, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void ColorBoxForgetHumidity(void)
{
    dialogHumidity = NULL;
    dialogHumidityImage = NULL;
    dialogCurrent = NULL;
}

static void ShowDialogHumidity(char humidity)
{
    if (dialogHumidity != NULL)
        lv_label_set_text_fmt(dialogHumidity, "%d%%RH", humidity);
    if (dialogHumidityImage == NULL)
        return;
    lv_color_t color = lv_color_hex(0x17CC5F);
    char text[256] = {0};
    if (humidity <= 39) {
        color = lv_color_hex(0x17CC5F);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_normal.png");
    } else if (humidity > 39 && humidity <= 59) {
        color = lv_color_hex(0xFF8D24);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(),
                 "img_cfs_humidity_little_height.png");
    } else {
        color = lv_color_hex(0xFF5A51);
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_humidity_height.png");
    }
    if (dialogHumidity != NULL)
        lv_obj_set_style_text_color(dialogHumidity, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    if (dialogCurrent != NULL)
        lv_obj_set_style_text_color(dialogCurrent, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_img_set_src(dialogHumidityImage, text);
}

static void ShowChamberTemps(char left, char right)
{
    if (leftTemp != NULL)
        lv_label_set_text_fmt(leftTemp, "%u℃", left);
    if (rightTemp != NULL)
        lv_label_set_text_fmt(rightTemp, "%u℃", right);
}

static void ShowChamberHumidity(char left, char right)
{
    if (leftHumidity != NULL)
        lv_label_set_text_fmt(leftHumidity, "%u", left);
    if (rightHumidity != NULL)
        lv_label_set_text_fmt(rightHumidity, "%u", right);
}

static void ShowDryingPictures(char leftDries, char rightDries)
{
    char text[256] = {0};
    if (leftDries != 0) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_drying.png");
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_humi.png");
    }
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:4516", "img path : %s", text);
    if (leftHumidityImage != NULL)
        lv_img_set_src(leftHumidityImage, text);
    if (rightDries != 0) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_drying.png");
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_cfs_pro_humi.png");
    }
    if (rightHumidityImage != NULL)
        lv_img_set_src(rightHumidityImage, text);
}

static void ShowChambersDrying(char leftDries, char rightDries)
{
    if (leftDryImage != NULL) {
        if (leftDries != 0) {
            lv_obj_add_state(leftDryImage, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(leftDryImage, LV_STATE_CHECKED);
        }
    }
    if (leftTemp != NULL) {
        if (leftDries != 0) {
            lv_obj_add_state(leftTemp, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(leftTemp, LV_STATE_CHECKED);
        }
    }
    if (rightDryImage != NULL) {
        if (rightDries != 0) {
            lv_obj_add_state(rightDryImage, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(rightDryImage, LV_STATE_CHECKED);
        }
    }
    if (rightTemp != NULL) {
        if (rightDries != 0) {
            lv_obj_add_state(rightTemp, LV_STATE_CHECKED);
        } else {
            lv_obj_clear_state(rightTemp, LV_STATE_CHECKED);
        }
    }
    ShowDryingPictures(leftDries, rightDries);
}

static void ShowProRow(char isPro)
{
    if (isPro != 0) {
        if (proRow != NULL)
            lv_obj_clear_flag(proRow, LV_OBJ_FLAG_HIDDEN);
        if (proLine != NULL)
            lv_obj_clear_flag(proLine, LV_OBJ_FLAG_HIDDEN);
        if (plainRow != NULL)
            lv_obj_add_flag(plainRow, LV_OBJ_FLAG_HIDDEN);
    } else {
        if (plainRow != NULL)
            lv_obj_clear_flag(plainRow, LV_OBJ_FLAG_HIDDEN);
        if (proRow != NULL)
            lv_obj_add_flag(proRow, LV_OBJ_FLAG_HIDDEN);
        if (proLine != NULL)
            lv_obj_add_flag(proLine, LV_OBJ_FLAG_HIDDEN);
    }
}

static void ShowChambers(CfsBox *box)
{
    if (box == NULL)
        return;
    ShowChamberTemps(box->temperatureA, box->temperatureB);
    ShowChamberHumidity(box->humidityA, box->humidityB);
    lv_color_t color = HumidityColor(box->humidityA);
    if (leftHumidity != NULL) {
        lv_obj_set_style_text_color(leftHumidity, color, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (leftHumidityImage != NULL) {
            lv_obj_set_style_img_recolor(leftHumidityImage, color, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_img_recolor_opa(leftHumidityImage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
    if (rightHumidity != NULL) {
        color = HumidityColor(box->humidityB);
        lv_obj_set_style_text_color(rightHumidity, color, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (rightHumidityImage != NULL) {
            lv_obj_set_style_img_recolor(rightHumidityImage, color, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_img_recolor_opa(rightHumidityImage, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}

void ColorBoxForgetHubs(void)
{
    for (int i = 0; i <= 3; i++) {
        if (hubLights[i] != NULL)
            hubLights[i] = NULL;
    }
}

void ColorBoxShowHubs(unsigned char slots)
{
    for (int i = 0; i <= 3; i++) {
        if (i > 7)
            break;
        if (hubLights[i] != NULL) {
            if ((slots >> i & 1) != 0) {
                lv_obj_set_style_bg_color(hubLights[i], lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            } else {
                lv_obj_set_style_bg_color(hubLights[i], lv_color_hex(0x92959A), LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        }
    }
}

unsigned char IsAutoRefillOn(void)
{
    return isRefillOn;
}

static void ForgetMovePosition(void)
{
    movePosition = 255;
}

bool ColorBoxIsBusy(void)
{
    return IsTagReading();
}

void ColorBoxSetNozzleTemp(short current, short target)
{
    nozzleTemp = current;
    nozzleTarget = target;
    if (hintLabel == NULL || !isHeating)
        return;
    char text[100] = {0};
    snprintf(text, sizeof(text), "%s (%d-%d℃)", textNozzleHeating_2[GetLanguage()], nozzleTemp, nozzleTarget);
    if (isHeating)
        ShowHint(text);
}

static void HideRefillDialog(void)
{
    if (refillDialog != NULL)
        lv_obj_add_flag(refillDialog, LV_OBJ_FLAG_HIDDEN);
    if (refillArea != NULL)
        lv_obj_clean(refillArea);
}

static void ui_event_closeRefill(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        HideRefillDialog();
        BlockSideBarByDialog(false);
        ShowSideBar();
    }
}

static void GetTextSize(const char *text, const lv_font_t *font, int *width, int *height)
{
    lv_point_t size;
    lv_txt_get_size(&size, text, font, 0, 0, 0, LV_TEXT_FLAG_EXPAND);
    *width = size.x;
    *height = size.y;
}

static void DrawRing2(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(180);
    RING_LINE(0);
    RING_NAMES(lv_font22);
    RING_PLACE(90, -width / 2, );
    lv_canvas_draw_text(canvas, x, y, 40, &label, text);
    RING_TEXT(1);
    RING_PLACE(270, -width / 2, -height);
    lv_canvas_draw_text(canvas, x, y, 40, &label, text);
}

static void DrawRing3(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(90);
    RING_LINE(210);
    RING_LINE(330);
    RING_NAMES(lv_font22);
    RING_PLACE(150, , );
    lv_canvas_draw_text(canvas, x, y, 40, &label, text);
    RING_NAME(1, 390, -width, );
    RING_NAME(2, 270, -width / 2, -height);
}

static void DrawRing4(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(0);
    RING_LINE(90);
    RING_LINE(180);
    RING_LINE(270);
    RING_NAMES(lv_font22);
    RING_PLACE(135, , );
    lv_canvas_draw_text(canvas, x, y, 40, &label, text);
    RING_NAME(1, 45, -width, );
    RING_NAME(2, 315, -width + 2.0, -height);
    RING_NAME(3, 225, , -height);
}

static void DrawRing5(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(90);
    RING_LINE(18);
    RING_LINE(162);
    RING_LINE(234);
    RING_LINE(306);
    RING_NAMES(lv_font22);
    middle = 126 * PI / 180;
    (void)cos(middle);
    x = cos(middle) * radius + 95 - width / 5;
    y = 95 - sin(middle) * radius;
    RING_TEXT(0);
    lv_canvas_draw_text(canvas, x, y, 40, &label, text);
    RING_NAME(1, 54, -width * 4 / 5, );
    RING_NAME(2, 342, -width * 6 / 5, -height / 2);
    RING_NAME(3, 270, -width / 2, -height);
    RING_NAME(4, 198, +width / 5, -height / 2);
}

static void DrawRing6(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(60);
    RING_LINE(120);
    RING_LINE(180);
    RING_LINE(240);
    RING_LINE(300);
    RING_LINE(360);
    RING_NAMES(lv_font22);
    RING_NAME(0, 150, , -height / 4);
    RING_NAME(1, 90, -width / 2, );
    RING_NAME(2, 30, -width, -height / 4);
    RING_NAME(3, 330, -width, -height * 3 / 4);
    RING_NAME(4, 270, -width / 2, -height);
    RING_NAME(5, 210, , -height * 3 / 4);
}

static void DrawRing7(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(90);
    RING_LINE(39);
    RING_LINE(141);
    RING_LINE(193);
    RING_LINE(244);
    RING_LINE(296);
    RING_LINE(348);
    RING_NAMES(lv_font22);
    RING_NAME(0, 167, +width / 7, -height / 2);
    RING_NAME(1, 115, -width / 2, +height / 7);
    RING_NAME(2, 64, -width / 2, +height / 7);
    RING_NAME(3, 373, -width, -height / 2);
    RING_NAME(4, 322, -width * 6 / 7, -height * 4 / 5);
    RING_NAME(5, 270, -width / 2, -height);
    RING_NAME(6, 218, -width / 7, -height * 4 / 5);
}

static void DrawRing8(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(0);
    RING_LINE(45);
    RING_LINE(90);
    RING_LINE(135);
    RING_LINE(180);
    RING_LINE(225);
    RING_LINE(270);
    RING_LINE(315);
    RING_NAMES(lv_font22);
    RING_NAME(0, 157.5, , -height / 3);
    RING_NAME(1, 112.5, -width / 3, );
    RING_NAME(2, 67.5, -width + width / 3, );
    RING_NAME(3, 22.5, -width, -height / 3);
    RING_NAME(4, 337.5, -width, -height * 2 / 3);
    RING_NAME(5, 292.5, -width / 2, -height);
    RING_NAME(6, 247.5, -width / 2, -height);
    RING_NAME(7, 202.5, , -height * 2 / 3);
}

static void DrawRing9(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(90);
    RING_LINE(10);
    RING_LINE(50);
    RING_LINE(130);
    RING_LINE(170);
    RING_LINE(210);
    RING_LINE(250);
    RING_LINE(290);
    RING_LINE(330);
    RING_NAMES(lv_font22);
    RING_NAME(0, 150, , -height / 3);
    RING_NAME(1, 110, -width / 3, );
    RING_NAME(2, 70, -width * 2 / 3, );
    RING_NAME(3, 30, -width, -height / 3);
    RING_NAME(4, 350, -width, -height * 2 / 3);
    RING_NAME(5, 310, -width * 6 / 7, -height * 4 / 5);
    RING_NAME(6, 270, -width / 2, -height);
    RING_NAME(7, 230, -width / 7, -height * 4 / 5);
    RING_NAME(8, 190, , -height * 2 / 3);
}

static void DrawRing10(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(0);
    RING_LINE(36);
    RING_LINE(72);
    RING_LINE(108);
    RING_LINE(144);
    RING_LINE(180);
    RING_LINE(216);
    RING_LINE(252);
    RING_LINE(288);
    RING_LINE(324);
    RING_NAMES(lv_font22);
    RING_NAME(0, 162, , -height / 3);
    RING_NAME(1, 126, -width / 3, );
    RING_NAME(2, 90, -width / 2, );
    RING_NAME(3, 54, -width * 2 / 3, );
    RING_NAME(4, 18, -width, -height / 3);
    RING_NAME(5, 342, -width, -height * 2 / 3);
    RING_NAME(6, 306, -width * 2 / 3, -height);
    RING_NAME(7, 270, -width / 2, -height);
    RING_NAME(8, 234, -width / 3, -height);
    RING_NAME(9, 198, , -height * 2 / 3);
}

static void DrawRing11(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(90);
    RING_LINE(58);
    RING_LINE(25);
    RING_LINE(352);
    RING_LINE(319);
    RING_LINE(286);
    RING_LINE(254);
    RING_LINE(221);
    RING_LINE(188);
    RING_LINE(155);
    RING_LINE(122);
    RING_NAMES(lv_font22);
    RING_NAME(0, 171, , -height / 3);
    RING_NAME(1, 138, -width / 6, -height / 6);
    RING_NAME(2, 106, -width / 3, );
    RING_NAME(3, 74, -width * 2 / 3, );
    RING_NAME(4, 41, -width * 5 / 6, -height / 6);
    RING_NAME(5, 368, -width, -height / 3);
    RING_NAME(6, 335, -width * 11 / 10, -height * 2 / 3);
    RING_NAME(7, 302, -width * 3 / 4, -height * 6 / 7);
    RING_NAME(8, 270, -width / 2, -height);
    RING_NAME(9, 237, -width / 4, -height * 6 / 7);
    RING_NAME(10, 204, +width / 10, -height * 2 / 3);
}

static void DrawRing12(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(180);
    RING_LINE(150);
    RING_LINE(120);
    RING_LINE(90);
    RING_LINE(60);
    RING_LINE(30);
    RING_LINE(0);
    RING_LINE(330);
    RING_LINE(300);
    RING_LINE(270);
    RING_LINE(240);
    RING_LINE(210);
    RING_NAMES(lv_font22);
    RING_NAME(0, 165, , -height / 3);
    RING_NAME(1, 135, -width / 6, -height / 10);
    RING_NAME(2, 105, -width / 3, -height / 6);
    RING_NAME(3, 75, -width * 2 / 3, -height / 6);
    RING_NAME(4, 45, -width * 5 / 6, -height / 10);
    RING_NAME(5, 15, -width, -height / 3);
    RING_NAME(6, 345, -width, -height * 7 / 12);
    RING_NAME(7, 315, -width * 5 / 6, -height * 5 / 6);
    RING_NAME(8, 285, -width * 2 / 3, -height * 5 / 6);
    RING_NAME(9, 255, -width / 3, -height * 5 / 6);
    RING_NAME(10, 225, -width / 6, -height * 5 / 6);
    RING_NAME(11, 195, +width / 12, -height * 7 / 12);
}

static void DrawRing13(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(90);
    RING_LINE(63);
    RING_LINE(35);
    RING_LINE(8);
    RING_LINE(340);
    RING_LINE(313);
    RING_LINE(284);
    RING_LINE(256);
    RING_LINE(227);
    RING_LINE(200);
    RING_LINE(172);
    RING_LINE(145);
    RING_LINE(117);
    RING_NAMES(lv_font18);
    RING_NAME(0, 158, , -height / 3);
    RING_NAME(1, 131, -width / 6, -height / 10);
    RING_NAME(2, 103, -width / 3, );
    RING_NAME(3, 76, -width * 2 / 3, );
    RING_NAME(4, 49, -width * 5 / 6, -height / 10);
    RING_NAME(5, 21, -width, -height / 3);
    RING_NAME(6, 354, -width, -height / 2);
    RING_NAME(7, 326, -width, -height * 5 / 6);
    RING_NAME(8, 298, -width * 5 / 6, -height);
    RING_NAME(9, 270, -width / 2, -height);
    RING_NAME(10, 241, -width / 6, -height);
    RING_NAME(11, 213, , -height * 5 / 6);
    RING_NAME(12, 186, , -height / 2);
}

static void DrawRing14(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(180);
    RING_LINE(155);
    RING_LINE(129);
    RING_LINE(103);
    RING_LINE(77);
    RING_LINE(51);
    RING_LINE(25);
    RING_LINE(0);
    RING_LINE(335);
    RING_LINE(309);
    RING_LINE(283);
    RING_LINE(257);
    RING_LINE(231);
    RING_LINE(205);
    RING_NAMES(lv_font18);
    RING_NAME(0, 167, , -height / 3);
    RING_NAME(1, 142, -width / 6, -height / 4);
    RING_NAME(2, 116, -width / 4, -height / 5);
    RING_NAME(3, 90, -width / 2, );
    RING_NAME(4, 64, -width * 3 / 4, -height / 5);
    RING_NAME(5, 38, -width * 5 / 6, -height / 4);
    RING_NAME(6, 12, -width, -height / 3);
    RING_NAME(7, 347, -width, -height * 2 / 3);
    RING_NAME(8, 322, -width * 5 / 6, -height * 3 / 4);
    RING_NAME(9, 296, -width * 3 / 4, -height * 4 / 5);
    RING_NAME(10, 270, -width / 2, -height);
    RING_NAME(11, 244, -width / 4, -height * 4 / 5);
    RING_NAME(12, 218, -width / 6, -height * 3 / 4);
    RING_NAME(13, 192, , -height * 2 / 3);
}

static void DrawRing15(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(90);
    RING_LINE(66);
    RING_LINE(42);
    RING_LINE(18);
    RING_LINE(354);
    RING_LINE(330);
    RING_LINE(306);
    RING_LINE(282);
    RING_LINE(258);
    RING_LINE(234);
    RING_LINE(210);
    RING_LINE(186);
    RING_LINE(162);
    RING_LINE(138);
    RING_LINE(114);
    RING_NAMES(lv_font18);
    RING_NAME(0, 174, , -height / 2);
    RING_NAME(1, 150, , -height / 4);
    RING_NAME(2, 126, -width / 4, -height / 5);
    RING_NAME(3, 102, -width / 2, -height / 5);
    RING_NAME(4, 78, -width / 2, -height / 5);
    RING_NAME(5, 54, -width * 3 / 4, -height / 5);
    RING_NAME(6, 30, -width, -height / 4);
    middle = 366 * PI / 180;
    (void)sin(middle);
    x = cos(middle) * radius + 95 - width;
    y = 95 - sin(middle) * radius - height / 2;
    RING_TEXT(7);
    lv_canvas_draw_text(canvas, x, y, 40, &label, text);
    RING_NAME(8, 342, -width, -height * 2 / 3);
    RING_NAME(9, 318, -width, -height * 5 / 6);
    RING_NAME(10, 294, -width * 2 / 3, -height);
    RING_NAME(11, 270, -width / 2, -height);
    RING_NAME(12, 246, -width / 3, -height);
    RING_NAME(13, 222, , -height * 5 / 6);
    RING_NAME(14, 198, , -height * 2 / 3);
}

static void DrawRing16(lv_obj_t *canvas, float radius, unsigned char *positions, lv_color_t color)
{
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    if (canvas == NULL || radius < 1 || positions == NULL)
        return;
    RING_BEGIN(180);
    RING_LINE(158);
    RING_LINE(135);
    RING_LINE(113);
    RING_LINE(90);
    RING_LINE(67);
    RING_LINE(45);
    RING_LINE(22);
    RING_LINE(0);
    RING_LINE(338);
    RING_LINE(315);
    RING_LINE(293);
    RING_LINE(270);
    RING_LINE(247);
    RING_LINE(225);
    RING_LINE(202);
    RING_NAMES(lv_font18);
    RING_NAME(0, 169, , -height / 3);
    RING_NAME(1, 146, , -height / 4);
    RING_NAME(2, 124, -width / 4, -height / 5);
    RING_NAME(3, 101, -width * 5 / 12, -height / 5);
    RING_NAME(4, 78, -width * 7 / 12, -height / 5);
    RING_NAME(5, 56, -width * 3 / 4, -height / 5);
    RING_NAME(6, 33, -width, -height / 4);
    RING_NAME(7, 11, -width, -height / 3);
    RING_NAME(8, 349, -width, -height * 2 / 3);
    RING_NAME(9, 326, -width, -height * 5 / 6);
    RING_NAME(10, 303, -width * 2 / 3, -height * 11 / 12);
    RING_NAME(11, 281, -width * 7 / 12, -height * 11 / 12);
    RING_NAME(12, 259, -width * 5 / 12, -height * 11 / 12);
    RING_NAME(13, 236, -width / 4, -height * 11 / 12);
    RING_NAME(14, 214, , -height * 5 / 6);
    RING_NAME(15, 191, , -height * 2 / 3);
}

static void CreateRing(lv_obj_t *parent, void *buffer, lv_coord_t x, int y, float radius, unsigned char *positions,
                       unsigned char count, const char *type, lv_color_t color)
{
    LV_UNUSED(y);
    if (positions == NULL || count <= 1 || type == NULL || radius <= 1.0f || buffer == NULL)
        return;
    lv_obj_t *canvas = lv_canvas_create(parent);
    lv_canvas_set_buffer(canvas, buffer, 190, 190, LV_IMG_CF_TRUE_COLOR);
    lv_obj_set_align(canvas, LV_ALIGN_LEFT_MID);
    lv_obj_set_x(canvas, x);
    lv_canvas_fill_bg(canvas, lv_color_hex(0x292929), 255);
    lv_draw_rect_dsc_t disc;
    lv_draw_rect_dsc_init(&disc);
    lv_draw_rect_dsc_t hole;
    lv_draw_rect_dsc_init(&hole);
    disc.bg_color = color;
    disc.radius = 268435455;
    hole.bg_color = lv_color_hex(0x292929);
    hole.radius = 268435455;
    lv_canvas_draw_rect(canvas, 95.0f - radius, 95.0f - radius, radius + radius, (radius + radius), &disc);
    switch (count) {
    case 2:
        DrawRing2(canvas, radius, positions, color);
        break;
    case 3:
        DrawRing3(canvas, radius, positions, color);
        break;
    case 4:
        DrawRing4(canvas, radius, positions, color);
        break;
    case 5:
        DrawRing5(canvas, radius, positions, color);
        break;
    case 6:
        DrawRing6(canvas, radius, positions, color);
        break;
    case 7:
        DrawRing7(canvas, radius, positions, color);
        break;
    case 8:
        DrawRing8(canvas, radius, positions, color);
        break;
    case 9:
        DrawRing9(canvas, radius, positions, color);
        break;
    case 10:
        DrawRing10(canvas, radius, positions, color);
        break;
    case 11:
        DrawRing11(canvas, radius, positions, color);
        break;
    case 12:
        DrawRing12(canvas, radius, positions, color);
        break;
    case 13:
        DrawRing13(canvas, radius, positions, color);
        break;
    case 14:
        DrawRing14(canvas, radius, positions, color);
        break;
    case 15:
        DrawRing15(canvas, radius, positions, color);
        break;
    case 16:
        DrawRing16(canvas, radius, positions, color);
        break;
    default:
        break;
    }
    lv_canvas_draw_rect(canvas, 95.0f - radius + 30.0f, 95.0f - radius + 30.0f, (radius - 30.0f + (radius - 30.0f)),
                        (radius - 30.0f + (radius - 30.0f)), &hole);
    lv_draw_img_dsc_t image;
    lv_draw_img_dsc_init(&image);
    char text[256] = {0};
    snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_refill_dir.png");
    lv_canvas_draw_img(canvas, 40, 45, text, &image);
    lv_draw_label_dsc_t label;
    lv_draw_label_dsc_init(&label);
    if (strlen(type) > 6) {
        label.font = lv_font18.font;
    } else {
        label.font = lv_font22.font;
    }
    label.color = lv_color_hex(0xFFFFFFF);
    label.bidi_dir = LV_BASE_DIR_AUTO;
    lv_point_t size;
    lv_txt_get_size(&size, type, label.font, label.letter_space, label.line_space, 536870911, label.flag);
    float textX = (float)(-(size.x / 2) + 95);
    float textY = 84.0f;
    lv_coord_t textWidth = size.x * 2;
    lv_canvas_draw_text(canvas, textX, textY, textWidth, &label, type);
}

static void CreateRefillRing(lv_obj_t *parent, void *buffer, lv_coord_t x, int y, float radius,
                             unsigned char *positions, unsigned char count, const char *type, lv_color_t color)
{
    if (positions == NULL || count <= 1 || type == NULL || radius <= 1.0f || buffer == NULL)
        return;
    CreateRing(parent, buffer, x, y, radius, positions, count, type, color);
}

static int ui_event_refillPrevious(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED && refillPage != 0) {
        refillPage--;
        DrawRefillPage();
    }
}

static int ui_event_refillNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED && refillCount - (refillPage + 1) * 3 > 0) {
        refillPage++;
        DrawRefillPage();
    }
}

static void OpenRefillDialog(lv_obj_t *unused)
{
    LV_UNUSED(unused);
    int language = GetLanguage();
    if (refillDialog == NULL) {
        refillDialog = CreatePanel(lv_scr_act(), 0, 0, 800, 480, LV_PART_MAIN | LV_STATE_DEFAULT,
                                   lv_color_hex(0x000000), 204, 0);
        lv_obj_set_style_radius(refillDialog, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(refillDialog, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(refillDialog, NULL, LV_EVENT_CLICKED, NULL);
        lv_obj_t *dialog = CreatePanel(refillDialog, 20, 30, 760, 420, LV_PART_MAIN | LV_STATE_DEFAULT,
                                       lv_color_hex(0x29292C), 255, 0);
        lv_obj_t *title = CreateLabel(dialog, textAutoRefill_2[language], 20, 19, 450, 40, lv_font25.font,
                                      LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        refillTitle = title;
        lv_obj_t *closeImage = CreateImage(dialog, &ui_img_shared_23x23, -19, 19, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 3);
        lv_obj_add_flag(closeImage, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(closeImage, ui_event_closeRefill, LV_EVENT_ALL, NULL);
        lv_obj_set_ext_click_area(closeImage, 40);
        lv_obj_t *text = CreateLabel(dialog, textWhenFilamentRunsOutTheSystem[language], 20, 59, 650, LV_SIZE_CONTENT,
                                     lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(text, lv_color_hex(0xAAAFB6), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(text, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        refillText = text;
        char path[256] = {0};
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "auto_refill_prev_page.png");
        lv_obj_t *previous = CreateButton(dialog, 24, 147, 30, 190, LV_PART_MAIN | LV_STATE_DEFAULT,
                                          lv_color_hex(0x29292C), 255, 0);
        lv_obj_t *previousImage = CreateImage(previous, path, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 9);
        LV_UNUSED(previousImage);
        snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "auto_refill_next_page.png");
        lv_obj_t *next = CreateButton(dialog, 716, 147, 30, 190, LV_PART_MAIN | LV_STATE_DEFAULT,
                                      lv_color_hex(0x29292C), 255, 0);
        lv_obj_t *nextImage = CreateImage(next, path, 0, 0, LV_SIZE_CONTENT, LV_SIZE_CONTENT, 9);
        LV_UNUSED(nextImage);
        lv_obj_set_ext_click_area(previous, 40);
        lv_obj_set_ext_click_area(next, 40);
        lv_obj_add_event_cb(previous, (void *)ui_event_refillPrevious, LV_EVENT_ALL, NULL);
        lv_obj_add_event_cb(next, (void *)ui_event_refillNext, LV_EVENT_ALL, NULL);
        refillPrevious = previous;
        refillNext = next;
        refillArea = CreatePanel(dialog, 55, 147, 660, 190, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x29292C),
                                 255, 0);
        lv_obj_set_style_radius(refillArea, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
        unsigned char positions[16] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
        CreateRefillRing(refillArea, firstRing, 15, 0, 95.0f, positions, 16, "PETG", lv_color_hex(0x0000FF));
        CreateRefillRing(refillArea, secondRing, 235, 0, 95.0f, positions, 16, "PETG", lv_color_hex(0x0000FF));
        CreateRefillRing(refillArea, thirdRing, 455, 0, 95.0f, positions, 16, "PETG", lv_color_hex(0x0000FF));
    } else {
        if (refillDialog != NULL)
            lv_obj_clear_flag(refillDialog, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_parent(refillDialog, lv_scr_act());
    }
    BlockSideBarByDialog(true);
    HideSideBar();
    refillPage = 0;
    DrawRefillPage();
}

static void ShowRefillDialog(lv_obj_t *parent)
{
    if (parent == NULL)
        return;
    OpenRefillDialog(parent);
}

void ColorBoxShowRefillLanguage(void)
{
    needsRefillText = 1;
    if (refillDialog == NULL)
        return;
    if (refillTitle != NULL)
        lv_label_set_text(refillTitle, textAutoRefill_2[GetLanguage()]);
}

void ClearRefillItem(RefillItem *item)
{
    if (item != NULL) {
        memset(item->type, 0, sizeof(item->type));
        item->color = 0;
        item->positions = NULL;
    }
}

static void FreeRefillItem(RefillItem *item)
{
    if (item != NULL) {
        memset(item->type, 0, sizeof(item->type));
        item->color = 0;
        if (item->positions != NULL)
            free(item->positions);
        item->positions = NULL;
    }
}

static void FreeRefillItems(void)
{
    if (refillItems != NULL) {
        if (refillCount != 0) {
            for (int i = 0; i < refillCount; i++)
                FreeRefillItem(&refillItems[i]);
            memset(refillItems, 0, refillCount * 4);
        }
        logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:7518", "clear auto refill arr %p, item_count %d",
                 refillItems, refillCount);
        free(refillItems);
        needsRefillText = 1;
    }
    refillPage = 0;
    refillCount = 0;
    refillItems = NULL;
}

void SetAutoRefillItems(RefillItem *items, int count)
{
    FreeRefillItems();
    refillItems = items;
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_box.c:7533",
             "---- auto refill com last count : %d, new count : %d", refillCount, count);
    if (count != 0 && refillCount == 0) {
        needsRefillText = 1;
    } else if (needsRefillText != 0 && count != 0) {
        needsRefillText = 0;
    }
    refillCount = count;
    DrawRefillPage();
}

int GetAutoRefillCount(void)
{
    return refillCount;
}

RefillItem *GetAutoRefillItems(void)
{
    return refillItems;
}

static void DrawRefillPage(void)
{
    if (refillDialog == NULL || lv_obj_has_flag(refillDialog, LV_OBJ_FLAG_HIDDEN))
        return;
    if (refillArea != NULL) {
        char hasPrevious = 0;
        char hasNext = 0;
        char hasItems = 0;
        char count = 0;
        if (refillCount <= 3) {
            count = refillCount;
            if (count != 0)
                hasItems = 1;
        } else {
            hasItems = 1;
            hasPrevious = 1;
            hasNext = 1;
            count = refillCount - refillPage * 3;
            if (count > 3)
                count = 3;
            if (refillCount - (refillPage + 1) * 3 <= 0) {
                hasPrevious = 1;
                hasNext = 0;
            }
            if (refillPage == 0) {
                hasPrevious = 0;
                hasNext = 1;
            }
        }
        if (refillArea != NULL)
            lv_obj_clean(refillArea);
        if (count == 1) {
            if (refillItems != NULL) {
                RefillItem *item = &refillItems[refillPage * 3];
                CreateRefillRing(refillArea, secondRing, 235, 0, 95.0f, &item->positions[1], *item->positions,
                                 item->type, lv_color_hex(item->color));
            }
        } else if (count > 1 && refillItems != NULL) {
            int firstX = 15;
            int step = 220;
            lv_color_t *rings[3] = {NULL, NULL, NULL};
            rings[0] = firstRing;
            rings[1] = secondRing;
            rings[2] = thirdRing;
            for (int i = 0; i < count; i++) {
                RefillItem *item = &refillItems[refillPage * 3 + i];
                CreateRefillRing(refillArea, rings[i], step * i + firstX, 0, 95.0f, &item->positions[1],
                                 *item->positions, item->type, lv_color_hex(item->color));
            }
        }
        if (refillArea != NULL) {
            if (hasItems != 0) {
                lv_obj_clear_flag(refillArea, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(refillArea, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (refillPrevious != NULL) {
            if (hasPrevious != 0) {
                lv_obj_clear_flag(refillPrevious, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(refillPrevious, LV_OBJ_FLAG_HIDDEN);
            }
        }
        if (refillNext != NULL) {
            if (hasNext != 0) {
                lv_obj_clear_flag(refillNext, LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(refillNext, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    if (refillText != NULL) {
        if (needsRefillText == 0)
            return;
        needsRefillText = 0;
        if (refillCount != 0) {
            lv_label_set_text(refillText, textWhenFilamentRunsOutTheSystem[GetLanguage()]);
        } else {
            lv_label_set_text(refillText, textNoMatchingFilamentForAutoRefill[GetLanguage()]);
        }
        if (refillCount != 0) {
            lv_obj_align_to(refillPrevious, refillText, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 20);
            lv_obj_align_to(refillArea, refillPrevious, LV_ALIGN_OUT_RIGHT_MID, -5, 0);
            lv_obj_align_to(refillNext, refillArea, LV_ALIGN_OUT_RIGHT_MID, -5, 0);
        }
    }
}

static void AlignSettings(void)
{
    if (settingTitles[0] != NULL && settingTexts[0] != NULL)
        lv_obj_align_to(settingTexts[0], settingTitles[0], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
    if (settingSwitches[0] != NULL && settingTitles[0] != NULL)
        lv_obj_align_to(settingSwitches[0], settingTitles[0], LV_ALIGN_OUT_RIGHT_TOP, 8, 0);
    if (settingTexts[0] != NULL && settingTitles[1] != NULL)
        lv_obj_align_to(settingTitles[1], settingTexts[0], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 12);
    if (settingSwitches[1] != NULL && settingTitles[1] != NULL)
        lv_obj_align_to(settingSwitches[1], settingTitles[1], LV_ALIGN_OUT_RIGHT_TOP, 8, 0);
    if (settingTitles[1] != NULL && settingTexts[1] != NULL)
        lv_obj_align_to(settingTexts[1], settingTitles[1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
    if (settingTexts[1] != NULL && settingTitles[3] != NULL)
        lv_obj_align_to(settingTitles[3], settingTexts[1], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 12);
    if (settingSwitches[3] != NULL && settingTitles[3] != NULL)
        lv_obj_align_to(settingSwitches[3], settingTitles[3], LV_ALIGN_OUT_RIGHT_TOP, 8, 0);
    if (settingTitles[3] != NULL && settingTexts[3] != NULL)
        lv_obj_align_to(settingTexts[3], settingTitles[3], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
    if (settingTexts[3] != NULL && settingTitles[4] != NULL)
        lv_obj_align_to(settingTitles[4], settingTexts[3], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 12);
    if (settingSwitches[4] != NULL && settingTitles[4] != NULL)
        lv_obj_align_to(settingSwitches[4], settingTitles[4], LV_ALIGN_OUT_RIGHT_TOP, 20, 0);
    if (settingTitles[4] != NULL && settingTexts[4] != NULL)
        lv_obj_align_to(settingTexts[4], settingTitles[4], LV_ALIGN_OUT_BOTTOM_LEFT, 0, 3);
}

static void EndMove(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    ColorBoxSetStep(3);
    ShowHintPanel();
}

void ColorBoxShowNozzleFilament(bool full)
{
    if (nozzleImage == NULL)
        return;
    char text[256] = {0};
    if (full) {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "nozzle_fila_full.png");
    } else {
        snprintf(text, sizeof(text), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "nozzle_fila_empty.png");
    }
    lv_img_set_src(nozzleImage, text);
}

static bool IsBoxEmpty(unsigned char index)
{
    bool hasFilament = false;
    CfsBox *box = GetCfsBox(index);
    if (box != NULL) {
        for (int i = 0; i <= 3; i++) {
            if (box->slots[i].state != 0) {
                hasFilament = true;
                break;
            }
        }
    }
    return !hasFilament;
}

static bool IsPositionEmpty(unsigned char position)
{
    bool hasFilament = false;
    CfsSlot *slot = GetCfsSlot(position);
    if (slot != NULL && slot->state != 0)
        hasFilament = true;
    return !hasFilament;
}

static void ForgetTabPictures(CfsSlot *slot)
{
    if (slot == NULL)
        return;
    slot->objects.tabDisc = NULL;
    slot->objects.tabMark = NULL;
}

static lv_color_t HumidityColor(unsigned char humidity)
{
    lv_color_t color = lv_color_hex(0x17CC5F);
    if (humidity <= 39) {
        color = lv_color_hex(0x17CC5F);
    } else if (humidity > 39 && humidity <= 59) {
        color = lv_color_hex(0xFF8D24);
    } else {
        color = lv_color_hex(0xFF5A51);
    }
    return color;
}
