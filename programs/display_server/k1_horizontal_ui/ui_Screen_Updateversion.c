/* The update of printer and CFS: what is new, and how far it is. Its buttons start the update.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_Updateversion.c (0xfd5a8-0x105a2c), 1:1 reference. GPLv3. */
#include "ui_Screen_Updateversion.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "lvgl_horizontal_screen_interface.h"
#include "mystyle.h"
#include "SaveFile.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "SystemCmd.h"
#include "ui.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_OFF.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_SelftestVersionCheck.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_VersionCheck.h"
#include "ui_Screen_Widgets.h"

/* Stock calls it without a prototype: the time loses its upper half. */
int NowMsAsInt(void) __asm__("NowMs");

static char shownOffer = 7; /* what EnterUpdatePage asked for; 7 nothing */
static lv_obj_t *panelPrinter;
static lv_obj_t *buttonUpgrade;
static lv_obj_t *labelUpgrade;
static lv_obj_t *buttonDismiss;
static lv_obj_t *labelDismiss;
static lv_obj_t *labelTitle;
static lv_obj_t *labelAuto;
static lv_obj_t *labelYours;
static lv_obj_t *labelLatest;
static lv_obj_t *labelSize;
static lv_obj_t *panelNotes;
static lv_obj_t *labelNotes;
static lv_obj_t *labelProgress;
static lv_obj_t *barProgress;
static lv_obj_t *panelNothing;
static lv_obj_t *labelNothingTitle;
static lv_obj_t *labelNothing;
static lv_obj_t *buttonOk;
static lv_obj_t *labelOk;
static lv_obj_t *buttonNothingDismiss;
static lv_obj_t *labelNothingDismiss;
static lv_obj_t *panelUsb;
static lv_obj_t *buttonUsbDismiss;
static lv_obj_t *labelUsbDismiss;
static lv_obj_t *labelUsbTitle;
static lv_obj_t *labelUsbLatest;
static lv_obj_t *labelUsbSize;
static lv_obj_t *labelUsbProgress;
static lv_obj_t *buttonUsbUpgrade;
static lv_obj_t *labelUsbUpgrade;
static lv_obj_t *labelUsbSelect;
static lv_obj_t *panelUsbBoxes;
static lv_obj_t *usbBoxes[4];
static lv_obj_t *usbVersions[4];
static lv_obj_t *panelOnline;
static lv_obj_t *buttonOnlineDownload;
static lv_obj_t *labelOnlineDownload;
static lv_obj_t *buttonOnlineDismiss;
static lv_obj_t *labelOnlineDismiss;
static lv_obj_t *labelOnlineTitle;
static lv_obj_t *labelOnlineYours;
static lv_obj_t *labelOnlineLatest;
static lv_obj_t *labelOnlineSize;
static lv_obj_t *panelOnlineNotes;
static lv_obj_t *labelOnlineNotes;
static lv_obj_t *labelOnlineProgress;
static lv_obj_t *barOnline;
static bool isBoxUpdating;
static bool waitsAfterUsb;
static bool waitsAfterOnline;
static bool asksVersions;
static unsigned char checkedBox; /* 1 to 4: from the page of the versions */
static unsigned char boxesOffered;
static unsigned char boxesShown;
static unsigned char boxesAwaited;
static unsigned char failures;
static unsigned char isRequired;
static unsigned long long dismissTime;
lv_obj_t *panelUpdate;

static void ui_event_buttonUpgrade(lv_event_t *e);
static void ui_event_buttonUsbUpgrade(lv_event_t *e);
static void ui_event_buttonOnlineDownload(lv_event_t *e);
static void ui_event_boxDismiss(lv_event_t *e);
static void ui_event_buttonDismiss(lv_event_t *e);
static void ui_event_buttonOk(lv_event_t *e);
static void ui_event_buttonNothingDismiss(lv_event_t *e);
static void ClearUsbBoxes(void);
static void EndUsbWaitByTimer(lv_timer_t *timer);
static void CloseAfterUpdate(lv_timer_t *timer);
static void AskVersions(lv_timer_t *timer);
static void LockUpdatedBoxes(void);
static void ShowAutoNote(char there, char required);
static void HideDismiss(char hidden);
static void CloseUpdate(void);

void ui_Screen_Updateversion_screen_init(void)
{
    panelUpdate = lv_obj_create(ui_Screen_Settings);
    lv_obj_clear_flag(panelUpdate, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_width(panelUpdate, 800);
    lv_obj_set_height(panelUpdate, 480);
    lv_obj_set_x(panelUpdate, 0);
    lv_obj_set_y(panelUpdate, 0);
    lv_obj_set_style_bg_color(panelUpdate, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUpdate, 200, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(panelUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_pad_all(panelUpdate, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    unsigned char language = GetLanguage();
    panelPrinter = lv_obj_create(panelUpdate);
    lv_obj_set_width(panelPrinter, 490);
    lv_obj_set_height(panelPrinter, 458);
    lv_obj_align(panelPrinter, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_add_flag(panelPrinter, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panelPrinter, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelPrinter, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelPrinter, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelPrinter, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelPrinter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelPrinter, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonUpgrade = lv_btn_create(panelPrinter);
    lv_obj_set_width(buttonUpgrade, 146);
    lv_obj_set_height(buttonUpgrade, 60);
    lv_obj_align(buttonUpgrade, LV_ALIGN_BOTTOM_RIGHT, -40, -15);
    lv_obj_clear_flag(buttonUpgrade, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonUpgrade, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonUpgrade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonUpgrade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonUpgrade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonUpgrade, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonUpgrade, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUpgrade = lv_label_create(buttonUpgrade);
    lv_obj_set_width(labelUpgrade, lv_pct(100));
    lv_obj_set_height(labelUpgrade, LV_SIZE_CONTENT);
    lv_obj_set_align(labelUpgrade, LV_ALIGN_CENTER);
    lv_label_set_text(labelUpgrade, textUpgrade[language]);
    lv_obj_set_style_text_align(labelUpgrade, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUpgrade, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonDismiss = lv_btn_create(panelPrinter);
    lv_obj_set_width(buttonDismiss, 146);
    lv_obj_set_height(buttonDismiss, 60);
    lv_obj_align(buttonDismiss, LV_ALIGN_BOTTOM_LEFT, 40, -15);
    lv_obj_add_flag(buttonDismiss, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonDismiss, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonDismiss, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonDismiss, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonDismiss, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonDismiss, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelDismiss = lv_label_create(buttonDismiss);
    lv_obj_set_width(labelDismiss, lv_pct(100));
    lv_obj_set_height(labelDismiss, LV_SIZE_CONTENT);
    lv_obj_set_align(labelDismiss, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelDismiss, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelDismiss, textDismiss[language]);
    lv_obj_set_style_text_align(labelDismiss, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelTitle = lv_label_create(panelPrinter);
    lv_obj_set_width(labelTitle, 480);
    lv_obj_set_height(labelTitle, 24);
    lv_obj_align(labelTitle, LV_ALIGN_TOP_MID, 0, 12);
    lv_label_set_text(labelTitle, textNewPrinterVersionAvailable[language]);
    lv_obj_set_style_text_color(labelTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelAuto = lv_label_create(panelPrinter);
    lv_obj_set_width(labelAuto, 474);
    lv_obj_set_height(labelAuto, LV_SIZE_CONTENT);
    lv_obj_align(labelAuto, LV_ALIGN_TOP_MID, 0, 55);
    lv_label_set_text(labelAuto, textWillAutoUpgradeTheSystemBetween[language]);
    lv_obj_set_style_text_color(labelAuto, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelAuto, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelAuto, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelYours = lv_label_create(panelPrinter);
    lv_obj_set_width(labelYours, LV_SIZE_CONTENT);
    lv_obj_set_height(labelYours, 24);
    lv_obj_align(labelYours, LV_ALIGN_TOP_LEFT, 25, 55);
    lv_label_set_text_fmt(labelYours, "%s:", textYourVersion[language]);
    lv_obj_set_style_text_color(labelYours, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelYours, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelYours, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelLatest = lv_label_create(panelPrinter);
    lv_obj_set_width(labelLatest, LV_SIZE_CONTENT);
    lv_obj_set_height(labelLatest, 24);
    lv_obj_align(labelLatest, LV_ALIGN_TOP_LEFT, 25, 89);
    lv_label_set_text_fmt(labelLatest, "%s:", textLatestVersion[language]);
    lv_obj_set_style_text_color(labelLatest, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelLatest, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelLatest, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelSize = lv_label_create(panelPrinter);
    lv_obj_set_width(labelSize, 200);
    lv_obj_set_height(labelSize, 24);
    lv_obj_set_x(labelSize, -22);
    lv_obj_set_y(labelSize, 89);
    lv_obj_set_align(labelSize, LV_ALIGN_TOP_RIGHT);
    lv_label_set_text(labelSize, "15MB");
    lv_obj_set_style_text_color(labelSize, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelSize, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelSize, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelSize, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    char move = 0;
    panelNotes = lv_obj_create(panelPrinter);
    lv_obj_set_width(panelNotes, 452);
    lv_obj_set_height(panelNotes, move + 175);
    lv_obj_align(panelNotes, LV_ALIGN_TOP_LEFT, 25, 137);
    lv_obj_add_flag(panelNotes, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNotes = lv_label_create(panelNotes);
    lv_obj_set_width(labelNotes, 450);
    lv_obj_set_height(labelNotes, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelNotes, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelNotes, "");
    lv_obj_set_style_text_color(labelNotes, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNotes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNotes, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNotes, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelNotes, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelProgress = lv_label_create(panelPrinter);
    lv_obj_set_width(labelProgress, lv_pct(96));
    lv_obj_set_height(labelProgress, 28);
    lv_obj_set_align(labelProgress, LV_ALIGN_TOP_MID);
    lv_obj_set_y(labelProgress, move + 325);
    lv_label_set_text(labelProgress, "");
    lv_obj_set_style_text_color(labelProgress, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelProgress, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelProgress, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    barProgress = lv_bar_create(panelPrinter);
    lv_bar_set_value(barProgress, 0, LV_ANIM_OFF);
    lv_obj_set_width(barProgress, 420);
    lv_obj_set_height(barProgress, 8);
    lv_obj_set_x(barProgress, 0);
    lv_obj_set_y(barProgress, move + 359);
    lv_obj_set_align(barProgress, LV_ALIGN_TOP_MID);
    lv_obj_set_style_radius(barProgress, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barProgress, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barProgress, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barProgress, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    ShowAutoNote(0, 0);
    panelNothing = lv_obj_create(panelUpdate);
    lv_obj_set_width(panelNothing, 418);
    lv_obj_set_height(panelNothing, 300);
    lv_obj_set_align(panelNothing, LV_ALIGN_CENTER);
    lv_obj_clear_flag(panelNothing, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelNothing, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelNothing, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelNothing, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelNothing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelNothing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelNothing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelNothing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelNothing, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNothingTitle = lv_label_create(panelNothing);
    lv_obj_set_width(labelNothingTitle, 400);
    lv_obj_set_height(labelNothingTitle, 24);
    lv_obj_set_x(labelNothingTitle, 0);
    lv_obj_set_y(labelNothingTitle, 20);
    lv_obj_set_align(labelNothingTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelNothingTitle, textTips[language]);
    lv_obj_set_style_text_color(labelNothingTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNothingTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNothingTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNothingTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelNothing = lv_label_create(panelNothing);
    lv_obj_set_width(labelNothing, 400);
    lv_obj_set_height(labelNothing, LV_SIZE_CONTENT);
    lv_obj_set_x(labelNothing, 0);
    lv_obj_set_y(labelNothing, 91);
    lv_obj_set_align(labelNothing, LV_ALIGN_TOP_MID);
    lv_label_set_text(labelNothing, textYouAreRunningTheLatestVersion[language]);
    lv_obj_set_style_text_color(labelNothing, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelNothing, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelNothing, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNothing, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonOk = lv_btn_create(panelNothing);
    lv_obj_set_width(buttonOk, 146);
    lv_obj_set_height(buttonOk, 60);
    lv_obj_set_y(buttonOk, 220);
    lv_obj_set_align(buttonOk, LV_ALIGN_TOP_MID);
    lv_obj_add_flag(buttonOk, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonOk, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonOk, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonOk, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonOk, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonOk, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonOk, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonOk, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOk = lv_label_create(buttonOk);
    lv_obj_set_width(labelOk, lv_pct(100));
    lv_obj_set_height(labelOk, LV_SIZE_CONTENT);
    lv_obj_set_align(labelOk, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelOk, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelOk, textOK_2[language]);
    lv_obj_set_style_text_align(labelOk, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOk, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonNothingDismiss = lv_btn_create(panelNothing);
    lv_obj_set_width(buttonNothingDismiss, 146);
    lv_obj_set_height(buttonNothingDismiss, 60);
    lv_obj_set_x(buttonNothingDismiss, 28);
    lv_obj_set_y(buttonNothingDismiss, 220);
    lv_obj_add_flag(buttonNothingDismiss, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonNothingDismiss, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonNothingDismiss, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonNothingDismiss, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonNothingDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonNothingDismiss, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonNothingDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonNothingDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonNothingDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonNothingDismiss, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonNothingDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonNothingDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonNothingDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(buttonNothingDismiss, LV_OBJ_FLAG_HIDDEN);
    labelNothingDismiss = lv_label_create(buttonNothingDismiss);
    lv_obj_set_width(labelNothingDismiss, lv_pct(100));
    lv_obj_set_height(labelNothingDismiss, LV_SIZE_CONTENT);
    lv_obj_set_align(labelNothingDismiss, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelNothingDismiss, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelNothingDismiss, textDismiss[language]);
    lv_obj_set_style_text_align(labelNothingDismiss, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelNothingDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonUpgrade, ui_event_buttonUpgrade, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonDismiss, ui_event_buttonDismiss, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonOk, ui_event_buttonOk, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonNothingDismiss, ui_event_buttonNothingDismiss, LV_EVENT_ALL, NULL);
    panelUsb = lv_obj_create(panelUpdate);
    lv_obj_set_width(panelUsb, 490);
    lv_obj_set_height(panelUsb, 458);
    lv_obj_align(panelUsb, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(panelUsb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panelUsb, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelUsb, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUsb, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUsb, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUsb, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelUsb, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonUsbUpgrade = lv_btn_create(panelUsb);
    lv_obj_set_width(buttonUsbUpgrade, 146);
    lv_obj_set_height(buttonUsbUpgrade, 60);
    lv_obj_align(buttonUsbUpgrade, LV_ALIGN_BOTTOM_RIGHT, -40, -15);
    lv_obj_clear_flag(buttonUsbUpgrade, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonUsbUpgrade, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonUsbUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonUsbUpgrade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonUsbUpgrade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonUsbUpgrade, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonUsbUpgrade, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonUsbUpgrade, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUsbUpgrade = lv_label_create(buttonUsbUpgrade);
    lv_obj_set_width(labelUsbUpgrade, lv_pct(100));
    lv_obj_set_height(labelUsbUpgrade, LV_SIZE_CONTENT);
    lv_obj_set_align(labelUsbUpgrade, LV_ALIGN_CENTER);
    lv_label_set_text(labelUsbUpgrade, textUpgrade[language]);
    lv_obj_set_style_text_align(labelUsbUpgrade, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUsbUpgrade, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonUsbDismiss = lv_btn_create(panelUsb);
    lv_obj_set_width(buttonUsbDismiss, 146);
    lv_obj_set_height(buttonUsbDismiss, 60);
    lv_obj_align(buttonUsbDismiss, LV_ALIGN_BOTTOM_LEFT, 40, -15);
    lv_obj_add_flag(buttonUsbDismiss, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonUsbDismiss, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonUsbDismiss, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonUsbDismiss, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonUsbDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonUsbDismiss, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonUsbDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonUsbDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonUsbDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonUsbDismiss, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonUsbDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonUsbDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonUsbDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUsbDismiss = lv_label_create(buttonUsbDismiss);
    lv_obj_set_width(labelUsbDismiss, lv_pct(100));
    lv_obj_set_height(labelUsbDismiss, LV_SIZE_CONTENT);
    lv_obj_set_align(labelUsbDismiss, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelUsbDismiss, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelUsbDismiss, textDismiss[language]);
    lv_obj_set_style_text_align(labelUsbDismiss, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUsbDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUsbTitle = lv_label_create(panelUsb);
    lv_obj_set_width(labelUsbTitle, 480);
    lv_obj_set_height(labelUsbTitle, 24);
    lv_obj_align(labelUsbTitle, LV_ALIGN_TOP_MID, 0, 12);
    lv_label_set_text(labelUsbTitle, textNewCFSVersionAvailable[language]);
    lv_obj_set_style_text_color(labelUsbTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUsbTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUsbTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUsbLatest = lv_label_create(panelUsb);
    lv_obj_set_width(labelUsbLatest, LV_SIZE_CONTENT);
    lv_obj_set_height(labelUsbLatest, 24);
    lv_obj_align(labelUsbLatest, LV_ALIGN_TOP_LEFT, 25, 55);
    lv_label_set_text_fmt(labelUsbLatest, "%s:", textLatestVersion[language]);
    lv_obj_set_style_text_color(labelUsbLatest, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUsbLatest, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUsbLatest, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUsbSize = lv_label_create(panelUsb);
    lv_obj_set_width(labelUsbSize, 200);
    lv_obj_set_height(labelUsbSize, 24);
    lv_obj_set_x(labelUsbSize, -22);
    lv_obj_set_y(labelUsbSize, 55);
    lv_obj_set_align(labelUsbSize, LV_ALIGN_TOP_RIGHT);
    lv_label_set_text(labelUsbSize, "15MB");
    lv_obj_set_style_text_color(labelUsbSize, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUsbSize, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUsbSize, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUsbSize, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelUsbSelect = lv_label_create(panelUsb);
    lv_obj_set_width(labelUsbSelect, 460);
    lv_obj_set_height(labelUsbSelect, 24);
    lv_obj_align(labelUsbSelect, LV_ALIGN_TOP_LEFT, 25, 97);
    lv_label_set_text(labelUsbSelect, textPleaseSelectTheCFSToUpgrade[language]);
    lv_obj_set_style_text_color(labelUsbSelect, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUsbSelect, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUsbSelect, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelUsbBoxes = lv_obj_create(panelUsb);
    lv_obj_set_width(panelUsbBoxes, 422);
    lv_obj_set_height(panelUsbBoxes, 190);
    lv_obj_align(panelUsbBoxes, LV_ALIGN_TOP_LEFT, 20, 140);
    lv_obj_set_style_radius(panelUsbBoxes, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUsbBoxes, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUsbBoxes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUsbBoxes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelUsbBoxes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    int count = 4;
    for (int i = 0; i < count; i++) {
        lv_obj_t *checkbox = lv_checkbox_create(panelUsbBoxes);
        lv_checkbox_set_text(checkbox, "");
        lv_obj_set_width(checkbox, 102);
        lv_obj_set_height(checkbox, 35);
        lv_obj_set_x(checkbox, 5);
        lv_obj_set_y(checkbox, i * 50 + 4);
        lv_obj_add_flag(checkbox, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(checkbox, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(checkbox, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_text_opa(checkbox, 255, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_text_font(checkbox, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_color(checkbox, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_CHECKED);
        lv_obj_set_style_border_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_border_width(checkbox, 1, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(checkbox, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
        lv_obj_t *label = lv_label_create(panelUsbBoxes);
        lv_obj_set_width(label, LV_SIZE_CONTENT);
        lv_obj_set_height(label, 35);
        lv_obj_set_x(label, 120);
        lv_obj_set_y(label, i * 50 + 4);
        lv_label_set_text_fmt(label, "%s:", textYourVersion[language]);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(label, lv_color_hex(0x6A707D), LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_text_opa(label, 255, LV_PART_MAIN | LV_STATE_DISABLED);
        lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(label, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_flag(label, LV_OBJ_FLAG_HIDDEN);
        usbVersions[i] = label;
        usbBoxes[i] = checkbox;
    }
    labelUsbProgress = lv_label_create(panelUsb);
    lv_obj_set_width(labelUsbProgress, 420);
    lv_obj_set_height(labelUsbProgress, 24);
    lv_obj_align(labelUsbProgress, LV_ALIGN_TOP_MID, 0, move + 340);
    lv_label_set_text(labelUsbProgress, "");
    lv_obj_set_style_text_color(labelUsbProgress, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelUsbProgress, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUsbProgress, lv_font22.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelOnline = lv_obj_create(panelUpdate);
    lv_obj_set_width(panelOnline, 490);
    lv_obj_set_height(panelOnline, 458);
    lv_obj_align(panelOnline, LV_ALIGN_TOP_MID, 0, 10);
    lv_obj_add_flag(panelOnline, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(panelOnline, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelOnline, 8, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelOnline, lv_color_hex(0x29292C), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelOnline, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelOnline, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelOnline, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonOnlineDownload = lv_btn_create(panelOnline);
    lv_obj_set_width(buttonOnlineDownload, 146);
    lv_obj_set_height(buttonOnlineDownload, 60);
    lv_obj_align(buttonOnlineDownload, LV_ALIGN_BOTTOM_RIGHT, -40, -15);
    lv_obj_clear_flag(buttonOnlineDownload, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonOnlineDownload, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonOnlineDownload, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonOnlineDownload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonOnlineDownload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonOnlineDownload, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonOnlineDownload, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonOnlineDownload, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineDownload = lv_label_create(buttonOnlineDownload);
    lv_obj_set_width(labelOnlineDownload, lv_pct(100));
    lv_obj_set_height(labelOnlineDownload, LV_SIZE_CONTENT);
    lv_obj_set_align(labelOnlineDownload, LV_ALIGN_CENTER);
    lv_label_set_text(labelOnlineDownload, textDownload[language]);
    lv_obj_set_style_text_align(labelOnlineDownload, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineDownload, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    buttonOnlineDismiss = lv_btn_create(panelOnline);
    lv_obj_set_width(buttonOnlineDismiss, 146);
    lv_obj_set_height(buttonOnlineDismiss, 60);
    lv_obj_align(buttonOnlineDismiss, LV_ALIGN_BOTTOM_LEFT, 40, -15);
    lv_obj_add_flag(buttonOnlineDismiss, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(buttonOnlineDismiss, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(buttonOnlineDismiss, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(buttonOnlineDismiss, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(buttonOnlineDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(buttonOnlineDismiss, lv_color_hex(0x60FF8B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(buttonOnlineDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(buttonOnlineDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(buttonOnlineDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(buttonOnlineDismiss, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(buttonOnlineDismiss, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(buttonOnlineDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(buttonOnlineDismiss, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineDismiss = lv_label_create(buttonOnlineDismiss);
    lv_obj_set_width(labelOnlineDismiss, lv_pct(100));
    lv_obj_set_height(labelOnlineDismiss, LV_SIZE_CONTENT);
    lv_obj_set_align(labelOnlineDismiss, LV_ALIGN_CENTER);
    lv_label_set_long_mode(labelOnlineDismiss, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelOnlineDismiss, textDismiss[language]);
    lv_obj_set_style_text_align(labelOnlineDismiss, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineDismiss, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineTitle = lv_label_create(panelOnline);
    lv_obj_set_width(labelOnlineTitle, 480);
    lv_obj_set_height(labelOnlineTitle, 24);
    lv_obj_align(labelOnlineTitle, LV_ALIGN_TOP_MID, 0, 12);
    lv_label_set_text(labelOnlineTitle, textNewCFSVersionAvailable[language]);
    lv_obj_set_style_text_color(labelOnlineTitle, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelOnlineTitle, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineTitle, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineYours = lv_label_create(panelOnline);
    lv_obj_set_width(labelOnlineYours, LV_SIZE_CONTENT);
    lv_obj_set_height(labelOnlineYours, 24);
    lv_obj_align(labelOnlineYours, LV_ALIGN_TOP_LEFT, 25, 55);
    lv_label_set_text_fmt(labelOnlineYours, "%s:", textYourVersion[language]);
    lv_obj_set_style_text_color(labelOnlineYours, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelOnlineYours, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineYours, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineLatest = lv_label_create(panelOnline);
    lv_obj_set_width(labelOnlineLatest, LV_SIZE_CONTENT);
    lv_obj_set_height(labelOnlineLatest, 24);
    lv_obj_align(labelOnlineLatest, LV_ALIGN_TOP_LEFT, 25, 89);
    lv_label_set_text_fmt(labelOnlineLatest, "%s:", textLatestVersion[language]);
    lv_obj_set_style_text_color(labelOnlineLatest, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelOnlineLatest, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineLatest, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineSize = lv_label_create(panelOnline);
    lv_obj_set_width(labelOnlineSize, 200);
    lv_obj_set_height(labelOnlineSize, 24);
    lv_obj_set_x(labelOnlineSize, -22);
    lv_obj_set_y(labelOnlineSize, 89);
    lv_obj_set_align(labelOnlineSize, LV_ALIGN_TOP_RIGHT);
    lv_label_set_text(labelOnlineSize, "15MB");
    lv_obj_set_style_text_color(labelOnlineSize, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOnlineSize, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelOnlineSize, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineSize, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelOnlineNotes = lv_obj_create(panelOnline);
    lv_obj_set_width(panelOnlineNotes, 452);
    lv_obj_set_height(panelOnlineNotes, move + 175);
    lv_obj_align(panelOnlineNotes, LV_ALIGN_TOP_LEFT, 25, 137);
    lv_obj_add_flag(panelOnlineNotes, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_radius(panelOnlineNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelOnlineNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelOnlineNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelOnlineNotes, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineNotes = lv_label_create(panelOnlineNotes);
    lv_obj_set_width(labelOnlineNotes, 450);
    lv_obj_set_height(labelOnlineNotes, LV_SIZE_CONTENT);
    lv_label_set_long_mode(labelOnlineNotes, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelOnlineNotes, "");
    lv_obj_set_style_text_color(labelOnlineNotes, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOnlineNotes, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelOnlineNotes, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineNotes, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(labelOnlineNotes, 5, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelOnlineProgress = lv_label_create(panelOnline);
    lv_obj_set_width(labelOnlineProgress, lv_pct(96));
    lv_obj_set_height(labelOnlineProgress, 28);
    lv_obj_set_align(labelOnlineProgress, LV_ALIGN_TOP_MID);
    lv_obj_set_y(labelOnlineProgress, move + 325);
    lv_label_set_text(labelOnlineProgress, "");
    lv_obj_set_style_text_color(labelOnlineProgress, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelOnlineProgress, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelOnlineProgress, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelOnlineProgress, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    barOnline = lv_bar_create(panelOnline);
    lv_bar_set_value(barOnline, 0, LV_ANIM_OFF);
    lv_obj_set_width(barOnline, 420);
    lv_obj_set_height(barOnline, 8);
    lv_obj_set_x(barOnline, 0);
    lv_obj_set_y(barOnline, move + 359);
    lv_obj_set_align(barOnline, LV_ALIGN_TOP_MID);
    lv_obj_set_style_radius(barOnline, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barOnline, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barOnline, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barOnline, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(barOnline, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(barOnline, lv_color_hex(0x17CC5F), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(barOnline, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_add_event_cb(buttonUsbUpgrade, ui_event_buttonUsbUpgrade, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonOnlineDownload, ui_event_buttonOnlineDownload, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonUsbDismiss, ui_event_boxDismiss, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(buttonOnlineDismiss, ui_event_boxDismiss, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonUpgrade(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (!IsNotPrinting()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:720",
                     "can't UpdateVersion, because the print_state:%d ", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (ColorBoxIsBusy()) {
            ShowMsgbox(textPreloadingOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char *yours = lv_label_get_text(labelYours);
        char *latest = lv_label_get_text(labelLatest);
        char *oldVersion = NULL;
        char *newVersion = NULL;
        while (yours != NULL) {
            yours++;
            if (*yours == ':') {
                yours++;
                oldVersion = yours;
                break;
            }
        }
        while (latest != NULL) {
            latest++;
            if (*latest == ':') {
                latest++;
                newVersion = latest;
                break;
            }
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:759", "---------oldver %p, new ver %p", oldVersion,
                 newVersion);
        uint64_t oldNumber = SystemCmdVersionToNumber(oldVersion);
        uint64_t newNumber = SystemCmdVersionToNumber(newVersion);
        uint64_t baseNumber = SystemCmdVersionToNumber("1.3.2.20");
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:764", "oldversion:%s,newversion:%s", oldVersion,
                 newVersion);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:765", "curVersionInt:%d", oldNumber);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:766", "newVersionInt:%d", newNumber);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:767", "baseVersionInt:%d", baseNumber);
        char *unused __attribute__((unused)) = lv_label_get_text(labelUpgrade);
        if (shownOffer == 2) {
            if (oldNumber > newNumber && newNumber <= baseNumber && GetLanguage() == 10)
                CmdSetLanguage(1);
            if (!systemState.udisk) {
                ShowMsgbox(textOopsUSBDriveNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            } else {
                lv_label_set_text(labelProgress, "");
                SetPrinterItem(UI_SET_START_DEVICE_UPGRADE, 1, "2");
                lv_obj_clear_flag(labelProgress, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(buttonUpgrade, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_bg_color(buttonUpgrade, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_add_flag(buttonDismiss, LV_OBJ_FLAG_HIDDEN);
                isBoxUpdating = false;
            }
            return;
        }
        if (shownOffer == 1) {
            if (oldNumber > newNumber && newNumber <= baseNumber && GetLanguage() == 10)
                CmdSetLanguage(1);
            lv_label_set_text(labelProgress, "");
            SetPrinterItem(UI_SET_START_DEVICE_UPGRADE, 1, "1");
            lv_obj_clear_flag(labelProgress, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(barProgress, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonUpgrade, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUpgrade, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_add_flag(buttonDismiss, LV_OBJ_FLAG_HIDDEN);
            isBoxUpdating = false;
        }
    }
}

static void ui_event_buttonUsbUpgrade(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (!IsNotPrinting()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:821",
                     "can't UpdateVersion, because the print_state:%d ", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (ColorBoxIsBusy()) {
            ShowMsgbox(textPreloadingOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (!systemState.udisk) {
            ShowMsgbox(textOopsUSBDriveNotDetected[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char boxes = 0;
        int count = 4;
        for (int i = 0; i < count; i++) {
            if (usbBoxes[i] == NULL)
                continue;
            if (!lv_obj_has_state(usbBoxes[i], LV_STATE_CHECKED))
                continue;
            int box = FindBoxText(lv_checkbox_get_text(usbBoxes[i]));
            if (box < 0)
                continue;
            boxes = 1 << box | boxes;
        }
        if (boxes != 0) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:855", "upgrade cfs %0x, com %0x", boxes,
                     boxesOffered);
            boxesOffered = boxesOffered & ~boxes;
            boxesAwaited = GetCfsBoxMask();
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:859",
                     "upgrade cfs com %0x, !upgrade cfs %0x, cur cfs id com :%0x", boxesOffered, ~boxes, boxesAwaited);
            lv_label_set_text(labelUsbProgress, "");
            CmdUpgradeBoxesFromUsb(boxes);
            lv_obj_clear_flag(labelUsbProgress, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonUsbUpgrade, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUsbUpgrade, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_add_flag(buttonUsbDismiss, LV_OBJ_FLAG_HIDDEN);
            isBoxUpdating = true;
        }
    }
}

static void ui_event_buttonOnlineDownload(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (!IsNotPrinting()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:881",
                     "can't UpdateVersion, because the print_state:%d ", systemState.printState);
            ShowMsgbox(textPrintingPleaseDoNotOperate[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        if (ColorBoxIsBusy()) {
            ShowMsgbox(textPreloadingOfRetractionInProgressUnable[GetLanguage()], NULL, 1000, lv_scr_act());
            return;
        }
        char boxes = 0;
        if (checkedBox != 0 && checkedBox <= 4)
            boxes = 1 << (checkedBox - 1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:898", "------------ota cfs id %d, upgrade cfs %d",
                 checkedBox, boxes);
        if (boxes != 0) {
            boxesAwaited = GetCfsBoxMask();
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:902", "--------cfs ota upgrade cfs id com : %0x",
                     boxesAwaited);
            lv_label_set_text(labelOnlineProgress, "");
            CmdUpgradeBoxesOnline(boxes);
            lv_obj_clear_flag(labelOnlineProgress, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(barOnline, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(buttonOnlineDownload, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonOnlineDownload, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_add_flag(buttonOnlineDismiss, LV_OBJ_FLAG_HIDDEN);
            isBoxUpdating = true;
        }
    }
}

static void ui_event_boxDismiss(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        CloseUpdate();
        if (IsVersionCheckShown())
            LoadScreen(ui_Screen_VersionCheck, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:931", "-----------clear cfs upgrade id com 12");
        boxesAwaited = 0;
        if (labelUsbLatest != NULL)
            lv_label_set_text_fmt(labelUsbLatest, "%s:", textLatestVersion[GetLanguage()]);
    }
}

static void ui_event_buttonDismiss(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:947", "---------start cancel upgrade %p", panelPrinter);
        if (!lv_obj_has_flag(panelPrinter, LV_OBJ_FLAG_HIDDEN)) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:950", "---------upgrade btn label %p",
                     labelUpgrade);
            char *text = lv_label_get_text(labelUpgrade);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:952", "---------upgrade btn text ptr %p", text);
            if (strcmp(text, textUpgrade[GetLanguage()]) == 0)
                EnterUpdatePage(6);
        }
        CloseUpdate();
    }
}

static void ui_event_buttonOk(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        CloseUpdate();
    }
}

static void ui_event_buttonNothingDismiss(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        CloseUpdate();
    }
}

void EnterUpdatePage(int mode)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:981", "enter the updatepage,mode :%d", mode);
    switch (mode) {
    case 0:
        break;
    case 1:
        GetPrinterItem(UI_GET_DEVICE_UPGRADE_INFO, 1, "1");
        break;
    case 2:
        GetPrinterItem(UI_GET_DEVICE_UPGRADE_INFO, 1, "2");
        break;
    case 3:
        GetPrinterItem(UI_GET_DEVICE_UPGRADE_INFO, 1, "3");
        break;
    case 4:
        GetPrinterItem(UI_GET_DEVICE_UPGRADE_INFO, 1, "4");
        break;
    case 5:
        if (GetCfsBoxMask() != 0)
            CmdGetBoxUpgradeOnline(GetCfsBoxMask());
        break;
    case 6:
        if (GetCfsBoxMask() != 0)
            CmdGetBoxUpgradeUsb(GetCfsBoxMask());
        break;
    default:
        break;
    }
}

void UpdateversionShowProgress(unsigned char state, const char *percent)
{
    if (state > 8)
        return;
    if (SelftestVersionCheckIsRunning())
        return;
    if (lv_obj_has_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN))
        return;
    if (!isBoxUpdating) {
        switch (state) {
        case 0:
            lv_label_set_text(labelProgress, textDownloadSuccessfully[GetLanguage()]);
            lv_obj_add_flag(barProgress, LV_OBJ_FLAG_HIDDEN);
            break;
        case 1:
            lv_label_set_text(labelProgress, textDownloading[GetLanguage()]);
            break;
        case 2:
            lv_label_set_text(labelProgress, textDownloadFailed[GetLanguage()]);
            lv_obj_clear_flag(buttonUpgrade, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            if (shownOffer == 1 && isRequired != 0) {
                failures++;
                HideDismiss(1);
                break;
            }
            HideDismiss(0);
            break;
        case 3:
            lv_label_set_text(labelProgress, textUnzippingCompleted[GetLanguage()]);
            break;
        case 4:
            lv_label_set_text(labelProgress, textUnzipping[GetLanguage()]);
            break;
        case 5:
            lv_label_set_text(labelProgress, textUnzipFailed[GetLanguage()]);
            lv_obj_clear_flag(buttonUpgrade, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            if (shownOffer == 1 && isRequired != 0) {
                failures++;
                HideDismiss(1);
                break;
            }
            HideDismiss(0);
            break;
        case 6:
            lv_label_set_text(labelProgress, textInstallationCompleted[GetLanguage()]);
            break;
        case 7:
            lv_label_set_text(labelProgress, textInstalling[GetLanguage()]);
            break;
        case 8:
            lv_label_set_text(labelProgress, textInstallationFailed[GetLanguage()]);
            lv_obj_clear_flag(buttonUpgrade, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            if (shownOffer == 1 && isRequired != 0) {
                failures++;
                HideDismiss(1);
                break;
            }
            HideDismiss(0);
            break;
        default:
            break;
        }
        if (shownOffer == 1 && isRequired != 0 && failures > 2) {
            dismissTime = NowMsAsInt();
            CloseUpdate();
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1084", "download flag:%d,upgrade_progress:%s.", state,
                 percent);
        lv_bar_set_value(barProgress, atoi(percent), LV_ANIM_OFF);
    } else {
        switch (state) {
        case 0:
            lv_label_set_text(labelOnlineProgress, textDownloadSuccessfully[GetLanguage()]);
            lv_obj_add_flag(barOnline, LV_OBJ_FLAG_HIDDEN);
            break;
        case 1:
            lv_label_set_text(labelOnlineProgress, textDownloading[GetLanguage()]);
            break;
        case 2: {
            lv_label_set_text(labelOnlineProgress, textDownloadFailed[GetLanguage()]);
            lv_obj_clear_flag(buttonOnlineDownload, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonOnlineDownload, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(buttonOnlineDismiss, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_state(buttonOnlineDownload, LV_STATE_DISABLED);
            isBoxUpdating = false;
            asksVersions = false;
            lv_timer_t *timer = lv_timer_create(AskVersions, 60000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            break;
        }
        case 3:
            lv_label_set_text(labelOnlineProgress, textUnzippingCompleted[GetLanguage()]);
            break;
        case 4:
            lv_label_set_text(labelOnlineProgress, textUnzipping[GetLanguage()]);
            break;
        case 5: {
            lv_label_set_text(labelOnlineProgress, textUnzipFailed[GetLanguage()]);
            lv_obj_clear_flag(buttonOnlineDownload, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonOnlineDownload, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(buttonOnlineDismiss, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_state(buttonOnlineDownload, LV_STATE_DISABLED);
            isBoxUpdating = false;
            asksVersions = false;
            lv_timer_t *timer = lv_timer_create(AskVersions, 60000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            break;
        }
        case 6: {
            isBoxUpdating = false;
            if (lv_obj_is_visible(panelOnline)) {
                lv_label_set_text(labelOnlineProgress, textInstallationCompleted[GetLanguage()]);
                lv_timer_t *timer = lv_timer_create(CloseAfterUpdate, 1000, NULL);
                lv_timer_set_repeat_count(timer, 1);
                checkedBox = 0;
                break;
            }
            if (boxesOffered != 0) {
                lv_label_set_text(labelUsbProgress, textInstallationCompleted[GetLanguage()]);
                lv_obj_clear_flag(buttonUsbUpgrade, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_bg_color(buttonUsbUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_clear_flag(buttonUsbDismiss, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_state(buttonUsbUpgrade, LV_STATE_DISABLED);
                waitsAfterUsb = true;
                lv_timer_t *timer = lv_timer_create(EndUsbWaitByTimer, 240000, NULL);
                lv_timer_set_repeat_count(timer, 1);
                asksVersions = false;
                lv_timer_t *timer6 = lv_timer_create(AskVersions, 60000, NULL);
                lv_timer_set_repeat_count(timer6, 1);
                LockUpdatedBoxes();
                break;
            }
            lv_label_set_text(labelUsbProgress, textInstallationCompleted[GetLanguage()]);
            lv_obj_clear_flag(buttonUsbUpgrade, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUsbUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(buttonUsbDismiss, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_state(buttonUsbUpgrade, LV_STATE_DISABLED);
            lv_timer_t *timer = lv_timer_create(CloseAfterUpdate, 1000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            LockUpdatedBoxes();
            break;
        }
        case 7:
            lv_label_set_text(labelOnlineProgress, textInstalling[GetLanguage()]);
            lv_label_set_text(labelUsbProgress, textInstalling[GetLanguage()]);
            break;
        case 8: {
            isBoxUpdating = false;
            if (lv_obj_is_visible(panelOnline)) {
                lv_label_set_text(labelOnlineProgress, textInstallationFailed[GetLanguage()]);
                lv_obj_clear_flag(buttonOnlineDownload, LV_OBJ_FLAG_HIDDEN);
                lv_obj_set_style_bg_color(buttonOnlineDownload, lv_color_hex(0x17CC5F),
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
                lv_obj_clear_flag(buttonOnlineDismiss, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_state(buttonOnlineDownload, LV_STATE_DISABLED);
                waitsAfterOnline = true;
                asksVersions = false;
                lv_timer_t *timer = lv_timer_create(AskVersions, 60000, NULL);
                lv_timer_set_repeat_count(timer, 1);
                break;
            }
            lv_label_set_text(labelUsbProgress, textInstallationFailed[GetLanguage()]);
            lv_obj_clear_flag(buttonUsbUpgrade, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUsbUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_clear_flag(buttonUsbDismiss, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_state(buttonUsbUpgrade, LV_STATE_DISABLED);
            waitsAfterUsb = true;
            asksVersions = false;
            lv_timer_t *timer = lv_timer_create(AskVersions, 60000, NULL);
            lv_timer_set_repeat_count(timer, 1);
            break;
        }
        default:
            break;
        }
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1217", "cfs download flag:%d,upgrade_progress:%s.",
                 state, percent);
        lv_bar_set_value(barOnline, atoi(percent), LV_ANIM_OFF);
    }
}

void UpdateversionShowNew(int mode, char *model, char *version, char *size, char *text, int there,
                          bool important)
{
    if (mode == 1 && SelftestVersionCheckIsRunning())
        return;
    if (!IsPrintIdle())
        return;
    if (IsScreenOff())
        CloseScreenOff();
    lv_obj_set_parent(panelUpdate, lv_layer_top());
    lv_obj_add_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
    ShowWaiting(false);
    if (mode != 5 && mode != 6) {
        lv_obj_add_flag(labelProgress, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(barProgress, LV_OBJ_FLAG_HIDDEN);
        if (there != 0) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1256", "has new version!");
            char line[100];
            lv_obj_scroll_to(panelNotes, 0, 0, LV_ANIM_OFF);
            if (text != NULL) {
                lv_label_set_text(labelNotes, text);
            } else {
                lv_label_set_text(labelNotes, "");
            }
            if (*model != '\0') {
                char *plain = model;
                if (*model == 'V' || *model == 'v')
                    plain = &model[1];
                sprintf(line, "%s:%s", textYourVersion[GetLanguage()], plain);
                lv_label_set_text(labelYours, line);
            }
            if (*version != '\0') {
                char *plain = version;
                if (*version == 'V' || *version == 'v')
                    plain = &version[1];
                sprintf(line, "%s:%s", textLatestVersion[GetLanguage()], plain);
                lv_label_set_text(labelLatest, line);
            }
            if (*size != '\0') {
                float megabytes = (float)atoi(size);
                megabytes = (float)(megabytes / 1024.0 / 1024.0);
                if (megabytes < 0.1) {
                    lv_obj_add_flag(labelSize, LV_OBJ_FLAG_HIDDEN);
                } else {
                    lv_obj_clear_flag(labelSize, LV_OBJ_FLAG_HIDDEN);
                }
                char sizeText[32] = {0};
                snprintf(sizeText, sizeof(sizeText), "%.2fMB", megabytes);
                lv_label_set_text(labelSize, sizeText);
            }
            switch (mode) {
            case 0:
                break;
            case 1: {
                if (labelUpgrade != NULL) {
                    lv_label_set_text(labelUpgrade, textDownload[GetLanguage()]);
                    FitLabel(labelUpgrade, lv_font24.font, 0, 0, 300, 0);
                    lv_obj_update_layout(buttonUpgrade);
                    FitButton(buttonUpgrade, labelUpgrade, 5, 0, 146, 60);
                }
                if (labelDismiss != NULL) {
                    lv_label_set_text(labelDismiss, textNotNow_1[GetLanguage()]);
                    FitLabel(labelDismiss, lv_font24.font, 0, 0, 300, 0);
                    lv_obj_update_layout(buttonDismiss);
                    FitButton(buttonDismiss, labelDismiss, 5, 0, 146, 60);
                }
                bool required = false;
                if (dismissTime != 0) {
                    if (NowMsAsInt() - dismissTime > 86399999 && important != 0) {
                        required = true;
                        dismissTime = 0;
                        failures = 0;
                    }
                } else if (important != 0) {
                    required = true;
                    dismissTime = 0;
                    failures = 0;
                }
                ShowAutoNote(1, required);
                shownOffer = 1;
                isRequired = required;
                break;
            }
            case 2:
                if (labelUpgrade != NULL) {
                    lv_label_set_text(labelUpgrade, textUpgrade[GetLanguage()]);
                    FitLabel(labelUpgrade, lv_font24.font, 0, 0, 300, 0);
                    lv_obj_update_layout(buttonUpgrade);
                    FitButton(buttonUpgrade, labelUpgrade, 5, 0, 146, 60);
                }
                if (labelDismiss != NULL) {
                    lv_label_set_text(labelDismiss, textDismiss[GetLanguage()]);
                    FitLabel(labelDismiss, lv_font24.font, 0, 0, 300, 0);
                    lv_obj_update_layout(buttonDismiss);
                    FitButton(buttonDismiss, labelDismiss, 5, 0, 146, 60);
                }
                ShowAutoNote(0, important);
                shownOffer = 2;
                isRequired = 0;
                failures = 0;
                break;
            case 3:
                break;
            case 4:
                break;
            default:
                break;
            }
            lv_obj_clear_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelPrinter, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelNothing, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelUsb, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelOnline, LV_OBJ_FLAG_HIDDEN);
            HideSideBar();
        } else if (mode == 2) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1389", "----------get usb linux failed");
            EnterUpdatePage(6);
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1394", "not new version!");
            lv_obj_clear_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelPrinter, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelNothing, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelUsb, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelOnline, LV_OBJ_FLAG_HIDDEN);
            HideSideBar();
        }
    } else if (there != 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1412", "has new version!");
        boxesAwaited = 0;
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1414", "-----------clear cfs upgrade id com 10");
        if (mode == 6) {
            char line[100];
            boxesOffered = there;
            boxesShown = boxesOffered;
            lv_obj_add_flag(labelUsbSize, LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_bg_color(buttonUsbUpgrade, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
            if (*version != '\0') {
                char *plain = version;
                if (*version == 'V' || *version == 'v')
                    plain = &version[1];
                sprintf(line, "%s:%s", textLatestVersion[GetLanguage()], plain);
                lv_label_set_text(labelUsbLatest, line);
            }
            if (*size != '\0') {
                float megabytes = (float)atoi(size);
                megabytes = (float)(megabytes / 1024.0 / 1024.0);
                if (megabytes < 0.1) {
                    lv_obj_add_flag(labelUsbSize, LV_OBJ_FLAG_HIDDEN);
                } else {
                    lv_obj_clear_flag(labelUsbSize, LV_OBJ_FLAG_HIDDEN);
                }
                char sizeText[32] = {0};
                snprintf(sizeText, sizeof(sizeText), "%.2fMB", megabytes);
                lv_label_set_text(labelUsbSize, sizeText);
            }
            logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1450", "-----------cfs result %d", there);
            ClearUsbBoxes();
            int rows = 0;
            int count = 4;
            for (int i = 0; i < count; i++) {
                if ((there >> i & 1) == 0)
                    continue;
                const char *name = GetBoxText(i);
                char isShown = 0;
                if (usbBoxes[rows] != NULL && name != NULL) {
                    lv_obj_add_state(usbBoxes[rows], LV_STATE_CHECKED);
                    lv_obj_clear_flag(usbBoxes[rows], LV_OBJ_FLAG_HIDDEN);
                    lv_checkbox_set_text(usbBoxes[rows], name);
                    isShown = 1;
                }
                const char *boxVersion = GetCfsBoxVersion(i + 1);
                if (usbVersions[rows] != NULL && isShown != 0) {
                    lv_obj_clear_flag(usbVersions[rows], LV_OBJ_FLAG_HIDDEN);
                    if (boxVersion != NULL) {
                        lv_label_set_text_fmt(usbVersions[rows], "%s %s", textYourVersion[GetLanguage()], boxVersion);
                    } else {
                        lv_label_set_text_fmt(usbVersions[rows], "%s ", textYourVersion[GetLanguage()]);
                    }
                }
                if (isShown != 0)
                    rows++;
            }
            if (rows > 0) {
                lv_obj_clear_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(panelPrinter, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(panelNothing, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clear_flag(panelUsb, LV_OBJ_FLAG_HIDDEN);
                lv_obj_add_flag(panelOnline, LV_OBJ_FLAG_HIDDEN);
                if (labelUsbProgress != NULL)
                    lv_label_set_text(labelUsbProgress, "");
                if (buttonUsbUpgrade != NULL) {
                    lv_obj_clear_flag(buttonUsbUpgrade, LV_OBJ_FLAG_HIDDEN);
                    lv_obj_clear_state(buttonUsbUpgrade, LV_STATE_DISABLED);
                    lv_obj_set_style_bg_color(buttonUsbUpgrade, lv_color_hex(0x17CC5F),
                                              LV_PART_MAIN | LV_STATE_DEFAULT);
                }
                if (buttonUsbDismiss != NULL)
                    lv_obj_clear_flag(buttonUsbDismiss, LV_OBJ_FLAG_HIDDEN);
                HideSideBar();
                shownOffer = 6;
            }
        } else {
            lv_obj_add_flag(labelOnlineSize, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(barOnline, LV_OBJ_FLAG_HIDDEN);
            if (labelOnlineProgress != NULL)
                lv_label_set_text(labelOnlineProgress, "");
            if (buttonOnlineDownload != NULL) {
                lv_obj_clear_flag(buttonOnlineDownload, LV_OBJ_FLAG_HIDDEN);
                lv_obj_clear_state(buttonOnlineDownload, LV_STATE_DISABLED);
                lv_obj_set_style_bg_color(buttonOnlineDownload, lv_color_hex(0x17CC5F),
                                          LV_PART_MAIN | LV_STATE_DEFAULT);
            }
            if (buttonOnlineDismiss != NULL)
                lv_obj_clear_flag(buttonOnlineDismiss, LV_OBJ_FLAG_HIDDEN);
            lv_obj_scroll_to(panelOnlineNotes, 0, 0, LV_ANIM_OFF);
            if (text != NULL) {
                lv_label_set_text(labelOnlineNotes, text);
            } else {
                lv_label_set_text(labelOnlineNotes, "");
            }
            char latest[100] = {0};
            if (*version != '\0') {
                char *plain = version;
                if (*version == 'V' || *version == 'v')
                    plain = &version[1];
                sprintf(latest, "%s:%s", textLatestVersion[GetLanguage()], plain);
                lv_label_set_text(labelOnlineLatest, latest);
            }
            if (*size != '\0') {
                float megabytes = (float)atoi(size);
                megabytes = (float)(megabytes / 1024.0 / 1024.0);
                if (megabytes < 0.1) {
                    lv_obj_add_flag(labelOnlineSize, LV_OBJ_FLAG_HIDDEN);
                } else {
                    lv_obj_clear_flag(labelOnlineSize, LV_OBJ_FLAG_HIDDEN);
                }
                char sizeText[32] = {0};
                snprintf(sizeText, sizeof(sizeText), "%.2fMB", megabytes);
                lv_label_set_text(labelOnlineSize, sizeText);
            }
            const char *boxVersion = GetCfsBoxVersion(checkedBox);
            if (boxVersion != NULL) {
                lv_label_set_text_fmt(labelOnlineYours, "%s %s", textYourVersion[GetLanguage()], boxVersion);
            } else {
                lv_label_set_text_fmt(labelOnlineYours, "%s ", textYourVersion[GetLanguage()]);
            }
            lv_obj_clear_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelPrinter, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelNothing, LV_OBJ_FLAG_HIDDEN);
            lv_obj_add_flag(panelUsb, LV_OBJ_FLAG_HIDDEN);
            lv_obj_clear_flag(panelOnline, LV_OBJ_FLAG_HIDDEN);
            HideSideBar();
            shownOffer = 5;
        }
    } else if (mode == 5) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1597", "not new version!");
        lv_obj_clear_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelPrinter, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelNothing, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelUsb, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(panelOnline, LV_OBJ_FLAG_HIDDEN);
        HideSideBar();
    }
}

void UpdateversionShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (labelUpgrade != NULL)
        lv_label_set_text(labelUpgrade, textUpgrade[language]);
    if (labelDismiss != NULL)
        lv_label_set_text(labelDismiss, textDismiss[language]);
    if (labelTitle != NULL)
        lv_label_set_text(labelTitle, textNewPrinterVersionAvailable[language]);
    if (labelAuto != NULL)
        lv_label_set_text(labelAuto, textWillAutoUpgradeTheSystemBetween[language]);
    if (labelYours != NULL) {
        char *text = lv_label_get_text(labelYours);
        char *found = NULL;
        if (text != NULL)
            found = strchr(text, ':');
        lv_label_set_text_fmt(labelYours, "%s%s", textYourVersion[language], found != NULL ? found : ":");
    }
    if (labelLatest != NULL) {
        char *old = lv_label_get_text(labelLatest);
        char *found = NULL;
        if (old != NULL)
            found = strchr(old, ':');
        char text[50] = {0};
        if (found != NULL) {
            if (found[1] != 0) {
                strcpy(text, textLatestVersion[language]);
                strcat(text, found);
            } else {
                strcpy(text, textLatestVersion[language]);
                strcat(text, ":");
            }
        } else {
            strcpy(text, textLatestVersion[language]);
            strcat(text, ":");
        }
        lv_label_set_text(labelLatest, text);
    }
    if (labelNothingTitle != NULL)
        lv_label_set_text(labelNothingTitle, textTips[language]);
    if (labelNothing != NULL)
        lv_label_set_text(labelNothing, textYouAreRunningTheLatestVersion[language]);
    if (labelOk != NULL)
        lv_label_set_text(labelOk, textOK_2[language]);
    if (labelNothingDismiss != NULL)
        lv_label_set_text(labelNothingDismiss, textDismiss[language]);
    if (labelUsbUpgrade != NULL) {
        lv_label_set_text(labelUsbUpgrade, textUpgrade[language]);
        FitLabel(labelUsbUpgrade, lv_font24.font, 0, 0, 300, 0);
        lv_obj_update_layout(buttonUsbUpgrade);
        FitButton(buttonUsbUpgrade, labelUsbUpgrade, 5, 0, 146, 60);
    }
    if (labelUsbDismiss != NULL)
        lv_label_set_text(labelUsbDismiss, textDismiss[language]);
    if (labelUsbTitle != NULL)
        lv_label_set_text(labelUsbTitle, textNewCFSVersionAvailable[language]);
    if (labelUsbSelect != NULL)
        lv_label_set_text(labelUsbSelect, textPleaseSelectTheCFSToUpgrade[language]);
    if (labelOnlineDownload != NULL) {
        lv_label_set_text(labelOnlineDownload, textDownload[language]);
        FitLabel(labelOnlineDownload, lv_font24.font, 0, 0, 300, 0);
        lv_obj_update_layout(buttonOnlineDownload);
        FitButton(buttonOnlineDownload, labelOnlineDownload, 5, 0, 146, 60);
    }
    if (labelOnlineDismiss != NULL)
        lv_label_set_text(labelOnlineDismiss, textDismiss[language]);
    if (labelOnlineTitle != NULL)
        lv_label_set_text(labelOnlineTitle, textNewCFSVersionAvailable[language]);
}

static void ClearUsbBoxes(void)
{
    int count = 4;
    for (int i = 0; i < count; i++) {
        if (usbBoxes[i] == NULL)
            continue;
        lv_obj_add_flag(usbBoxes[i], LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_state(usbBoxes[i], LV_STATE_CHECKED | LV_STATE_DISABLED);
        lv_checkbox_set_text(usbBoxes[i], "");
    }
    count = 4;
    for (int i = 0; i < count; i++) {
        if (usbVersions[i] == NULL)
            continue;
        lv_obj_add_flag(usbVersions[i], LV_OBJ_FLAG_HIDDEN);
        lv_checkbox_set_text(usbVersions[i], "");
        lv_obj_clear_state(usbVersions[i], LV_STATE_DISABLED);
    }
}

static void EndUsbWait(char isReady)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1749",
             "-------upgrade_set_klipper_state_after_usb_upgrade_cfs starting: %d, klipper %d", isReady, waitsAfterUsb);
    asksVersions = false;
    if (isReady != 0 && waitsAfterUsb) {
        if (buttonUsbUpgrade != NULL)
            lv_obj_clear_state(buttonUsbUpgrade, LV_STATE_DISABLED);
        waitsAfterUsb = false;
    }
}

void UpdateversionUsbReady(int unused)
{
    LV_UNUSED(unused);
    if (waitsAfterUsb)
        EndUsbWait(1);
}

static void EndUsbWaitByTimer(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    if (waitsAfterUsb)
        EndUsbWait(1);
}

void UpdateversionUsbBooting(int unused)
{
    LV_UNUSED(unused);
    if (waitsAfterUsb && labelUsbProgress != NULL)
        lv_label_set_text(labelUsbProgress, textBootingUpThePrinter[GetLanguage()]);
}

static void EndOnlineWait(char isReady)
{
    asksVersions = false;
    if (isReady != 0 && waitsAfterOnline) {
        if (buttonOnlineDownload != NULL)
            lv_obj_clear_state(buttonOnlineDownload, LV_STATE_DISABLED);
        waitsAfterOnline = false;
    }
}

void UpdateversionOnlineReady(int unused)
{
    LV_UNUSED(unused);
    if (waitsAfterOnline)
        EndOnlineWait(1);
}

void UpdateversionOnlineBooting(int unused)
{
    LV_UNUSED(unused);
    if (waitsAfterOnline && labelOnlineProgress != NULL)
        lv_label_set_text(labelOnlineProgress, textBootingUpThePrinter[GetLanguage()]);
}

static void CloseAfterUpdate(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    CloseUpdate();
    if (IsVersionCheckShown())
        ChangePage(PAGE_SETTINGS);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1827", "-----------clear cfs upgrade id com 11");
    boxesAwaited = 0;
    if (labelUsbLatest != NULL)
        lv_label_set_text_fmt(labelUsbLatest, "%s:", textLatestVersion[GetLanguage()]);
}

static void AskVersions(lv_timer_t *timer)
{
    LV_UNUSED(timer);
    asksVersions = true;
    CmdGetCfs();
}

void UpdateversionSetFromCheck(unsigned char box)
{
    checkedBox = box;
}

void UpdateversionShowUsbBoxVersion(unsigned char box, const char *version)
{
    if (box > 3 || version == NULL)
        return;
    if (panelUsb == NULL || !lv_obj_is_visible(panelUsb))
        return;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1852", "--------cfs usb upgrade %d, version %s", box,
             version);
    const char *name = GetBoxText(box);
    if (name == NULL)
        return;
    char *colon __attribute__((unused)) = strchr(lv_label_get_text(labelUsbLatest), ':');
    char wasWaiting = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1859",
             "------------------update_version_update_cfs_version_string cfs id com : %d", boxesAwaited);
    if (boxesAwaited != 0)
        wasWaiting = 1;
    int count = 4;
    for (int i = 0; i < count; i++) {
        if (usbBoxes[i] == NULL)
            continue;
        const char *text = lv_checkbox_get_text(usbBoxes[i]);
        if (text == NULL || *text == '\0')
            continue;
        if (strcmp(text, name) == 0) {
            if (usbVersions[i] != NULL)
                lv_label_set_text_fmt(usbVersions[i], "%s %s", textYourVersion[GetLanguage()], version);
            if (!asksVersions)
                continue;
            if ((boxesAwaited >> i & 1) != 0)
                boxesAwaited = boxesAwaited & ~(signed char)(1 << i);
        }
    }
    if (wasWaiting != 0 && boxesAwaited == 0)
        EndUsbWait(1);
}

void UpdateversionShowOnlineBoxVersion(unsigned char box, const char *version)
{
    if (box > 3 || version == NULL)
        return;
    if (panelOnline == NULL || !lv_obj_is_visible(panelOnline))
        return;
    char wasWaiting = 0;
    logcImpl(1, "k1_horizontal_ui/ui_Screen_Updateversion.c:1902",
             "------------------update_version_update_ota_cfs_version_string cfs id com : %d", boxesAwaited);
    if (boxesAwaited != 0)
        wasWaiting = 1;
    if (!asksVersions)
        return;
    if ((boxesAwaited >> box & 1) != 0)
        boxesAwaited = boxesAwaited & ~(signed char)(1 << box);
    if (wasWaiting != 0 && boxesAwaited == 0)
        EndOnlineWait(1);
}

static void LockUpdatedBoxes(void)
{
    if (boxesShown == 0)
        return;
    int count = 4;
    for (int i = 0; i < count; i++) {
        if ((boxesShown >> i & 1) == 0)
            continue;
        if ((boxesOffered >> i & 1) != 0)
            continue;
        const char *name = GetBoxText(i);
        if (name == NULL)
            continue;
        for (int j = 0; j < count; j++) {
            if (usbBoxes[j] == NULL)
                continue;
            const char *text = lv_checkbox_get_text(usbBoxes[j]);
            if (text == NULL || *text == '\0')
                continue;
            if (strcmp(text, name) == 0) {
                lv_obj_clear_state(usbBoxes[j], LV_STATE_CHECKED);
                lv_obj_add_state(usbBoxes[j], LV_STATE_DISABLED);
                if (usbVersions[j] != NULL)
                    lv_obj_add_state(usbVersions[j], LV_STATE_DISABLED);
                break;
            }
        }
    }
}

static void ShowAutoNote(char there, char required)
{
    char unusedMove = 0;
    char unusedZero = 0;
    SystemConfig systemConfig = GetSystemConfig();
    char hidesDismiss = 0;
    unsigned short unusedHeight = 0;
    unsigned char language = GetLanguage();
    if (there != 0) {
        if (required != 0) {
            lv_obj_clear_flag(labelAuto, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelAuto, textAnUpdateIsRequiredToContinue[language]);
            lv_obj_update_layout(labelAuto);
            unusedHeight = lv_obj_get_height(labelAuto) - 29;
            unusedMove = 34;
            hidesDismiss = 1;
        } else if (systemConfig.darkUpgradeSw != 0) {
            lv_obj_clear_flag(labelAuto, LV_OBJ_FLAG_HIDDEN);
            lv_label_set_text(labelAuto, textWillAutoUpgradeTheSystemBetween[language]);
            lv_obj_update_layout(labelAuto);
            unusedHeight = lv_obj_get_height(labelAuto) - 29;
            unusedMove = 34;
        } else {
            lv_obj_add_flag(labelAuto, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        lv_obj_add_flag(labelAuto, LV_OBJ_FLAG_HIDDEN);
    }
    HideDismiss(hidesDismiss);
    lv_obj_set_y(labelYours, unusedHeight + 59 + unusedMove);
    lv_obj_set_y(labelLatest, unusedHeight + 93 + unusedMove);
    lv_obj_set_y(labelSize, unusedHeight + 93 + unusedMove);
    lv_obj_set_y(panelNotes, unusedHeight + 139 + unusedMove);
    lv_obj_set_height(panelNotes, unusedZero + 173 - unusedHeight - unusedMove);
}

static void HideDismiss(char hidden)
{
    if (hidden != 0) {
        lv_obj_add_flag(buttonDismiss, LV_OBJ_FLAG_HIDDEN);
        lv_obj_align(buttonUpgrade, LV_ALIGN_BOTTOM_MID, 0, -15);
    } else {
        lv_obj_clear_flag(buttonDismiss, LV_OBJ_FLAG_HIDDEN);
        lv_obj_align(buttonUpgrade, LV_ALIGN_BOTTOM_RIGHT, -40, -15);
    }
}

static void CloseUpdate(void)
{
    shownOffer = 7;
    lv_obj_add_flag(panelUpdate, LV_OBJ_FLAG_HIDDEN);
    ShowSideBar();
}

unsigned long long UpdateversionGetDismissTime(void)
{
    return dismissTime;
}
