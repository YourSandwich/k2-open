/* Bind the printer to a cloud account, in the first start: a code to scan, the region, or the account it is bound to.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c (0xd912c-0xdd6d0), 1:1 reference. GPLv3. */
#include "ui_Screen_SelftestDevicebinding.h"

#include <stdio.h>
#include <string.h>

#include "commu_thread.h"
#include "custom.h"
#include "FileManager.h"
#include "language.h"
#include "logc.h"
#include "mystyle.h"
#include "ServerMessage.h"
#include "stock_data.h"
#include "ui.h"
#include "ui_Screen_Settings.h"
#include "ui_Screen_Widgets.h"

/* stock puts "S:" before a path of up to 255 letters into 256 */
#pragma GCC diagnostic ignored "-Wformat-truncation"

lv_obj_t *ui_Screen_SelftestDevicebinding;
static lv_obj_t *panelRefresh;
static bool waitsForCode;
static unsigned int waitStart;
static bool shownBefore;
static unsigned char listStyled;
static lv_style_t styleSelected;
static lv_style_t styleList;
static lv_style_t styleScrollbar;
lv_obj_t *selftestDevicebindingLabelNext;
lv_obj_t *imageHelpArrow;
lv_obj_t *selftestDevicebindingButtonSkip;
lv_obj_t *selftestDevicebindingLabelSkip;
lv_obj_t *imageUserMask;
lv_obj_t *selftestDevicebindingLabelLogout;
lv_obj_t *selftestDevicebindingButtonNext;
lv_obj_t *panelBind;
lv_obj_t *labelCodeState;
lv_obj_t *selftestDevicebindingLabelHint;
lv_obj_t *panelUserPicture;
lv_obj_t *selftestDevicebindingButtonPrev;
lv_obj_t *selftestDevicebindingDropdownRegion;
lv_obj_t *labelUser;
lv_obj_t *labelBound;
lv_obj_t *panelHelp;
lv_obj_t *selftestDevicebindingPanelUser;
lv_obj_t *selftestDevicebindingButtonLogout;
lv_obj_t *selftestDevicebindingLabelRegion;
lv_obj_t *labelRegionHelp;
lv_obj_t *selftestDevicebindingLabelTitle;
lv_obj_t *labelHelp;
lv_obj_t *selftestDevicebindingImageUser;
lv_obj_t *imageNoCode;
lv_obj_t *selftestDevicebindingQrcode;
lv_obj_t *selftestDevicebindingLabelUserName;
lv_obj_t *selftestDevicebindingLabelPrev;
lv_obj_t *selftestDevicebindingLabelUserId;

static void ui_event_buttonPrev(lv_event_t *e);
static void ui_event_buttonNext(lv_event_t *e);
static void ui_event_buttonSkip(lv_event_t *e);
static void ui_event_Screen_SelftestDevicebinding(lv_event_t *e);
static void ui_event_dropdownRegion(lv_event_t *e);
static void ui_event_buttonLogout(lv_event_t *e);
static void ShowLanguage(void);
static bool IsShown(void);
static void ShowRegionHelp(char show);
static void ui_event_panelHelp(lv_event_t *e);
static void ui_event_panelRefresh(lv_event_t *e);
static void CodeTimedOut(lv_timer_t *timer);
static void ShowNoCodeYet(void);
static void ShowCode(unsigned int state);
static void ShowUserPanel(char bound);
static void LogoutAccepted(void);
static void LogoutDeclined(void);

void ui_Screen_SelftestDevicebinding_screen_init(void)
{
    char path[256] = {0};
    ui_Screen_SelftestDevicebinding = lv_obj_create(NULL);
    lv_obj_clear_flag(ui_Screen_SelftestDevicebinding, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(ui_Screen_SelftestDevicebinding, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(ui_Screen_SelftestDevicebinding, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingLabelTitle = lv_label_create(ui_Screen_SelftestDevicebinding);
    lv_obj_set_width(selftestDevicebindingLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestDevicebindingLabelTitle, LV_SIZE_CONTENT);
    lv_obj_set_x(selftestDevicebindingLabelTitle, 0);
    lv_obj_set_y(selftestDevicebindingLabelTitle, 20);
    lv_obj_set_align(selftestDevicebindingLabelTitle, LV_ALIGN_TOP_MID);
    lv_label_set_text(selftestDevicebindingLabelTitle, textCrealityCloudLogin[GetLanguage()]);
    lv_obj_set_style_text_color(selftestDevicebindingLabelTitle, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestDevicebindingLabelTitle, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingLabelTitle, lv_font28.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingButtonPrev = lv_btn_create(ui_Screen_SelftestDevicebinding);
    lv_obj_set_width(selftestDevicebindingButtonPrev, 146);
    lv_obj_set_height(selftestDevicebindingButtonPrev, 60);
    lv_obj_set_x(selftestDevicebindingButtonPrev, 200);
    lv_obj_set_y(selftestDevicebindingButtonPrev, 400);
    lv_obj_set_align(selftestDevicebindingButtonPrev, LV_ALIGN_TOP_LEFT);
    lv_obj_add_flag(selftestDevicebindingButtonPrev, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestDevicebindingButtonPrev, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestDevicebindingButtonPrev, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestDevicebindingButtonPrev, lv_color_hex(0x50535A), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestDevicebindingButtonPrev, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestDevicebindingButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestDevicebindingButtonPrev, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingLabelPrev = lv_label_create(selftestDevicebindingButtonPrev);
    lv_obj_set_width(selftestDevicebindingLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestDevicebindingLabelPrev, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestDevicebindingLabelPrev, LV_ALIGN_CENTER);
    lv_label_set_text(selftestDevicebindingLabelPrev, "上一步");
    lv_obj_set_style_text_font(selftestDevicebindingLabelPrev, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingButtonNext = lv_btn_create(ui_Screen_SelftestDevicebinding);
    lv_obj_set_width(selftestDevicebindingButtonNext, 146);
    lv_obj_set_height(selftestDevicebindingButtonNext, 60);
    lv_obj_set_x(selftestDevicebindingButtonNext, -200);
    lv_obj_set_y(selftestDevicebindingButtonNext, 400);
    lv_obj_set_align(selftestDevicebindingButtonNext, LV_ALIGN_TOP_RIGHT);
    lv_obj_add_flag(selftestDevicebindingButtonNext, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestDevicebindingButtonNext, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestDevicebindingButtonNext, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestDevicebindingButtonNext, lv_color_hex(0x17CC5F), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestDevicebindingButtonNext, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestDevicebindingButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestDevicebindingButtonNext, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingLabelNext = lv_label_create(selftestDevicebindingButtonNext);
    lv_obj_set_width(selftestDevicebindingLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestDevicebindingLabelNext, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestDevicebindingLabelNext, LV_ALIGN_CENTER);
    lv_label_set_text(selftestDevicebindingLabelNext, "下一步");
    lv_obj_set_style_text_font(selftestDevicebindingLabelNext, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingButtonSkip = lv_btn_create(ui_Screen_SelftestDevicebinding);
    lv_obj_set_width(selftestDevicebindingButtonSkip, 90);
    lv_obj_set_height(selftestDevicebindingButtonSkip, 50);
    lv_obj_set_x(selftestDevicebindingButtonSkip, 697);
    lv_obj_set_y(selftestDevicebindingButtonSkip, 14);
    lv_obj_add_flag(selftestDevicebindingButtonSkip, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestDevicebindingButtonSkip, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestDevicebindingButtonSkip, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestDevicebindingButtonSkip, lv_color_hex(0x28292D), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestDevicebindingButtonSkip, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestDevicebindingButtonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestDevicebindingButtonSkip, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(selftestDevicebindingButtonSkip, LV_OBJ_FLAG_HIDDEN);
    selftestDevicebindingLabelSkip = lv_label_create(selftestDevicebindingButtonSkip);
    lv_obj_set_width(selftestDevicebindingLabelSkip, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestDevicebindingLabelSkip, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestDevicebindingLabelSkip, LV_ALIGN_CENTER);
    lv_label_set_text(selftestDevicebindingLabelSkip, "跳过");
    lv_obj_set_style_text_font(selftestDevicebindingLabelSkip, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelBind = lv_obj_create(ui_Screen_SelftestDevicebinding);
    lv_obj_set_width(panelBind, 800);
    lv_obj_set_height(panelBind, 310);
    lv_obj_align(panelBind, LV_ALIGN_TOP_MID, 0, 75);
    lv_obj_clear_flag(panelBind, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelBind, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelBind, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelBind, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingLabelHint = lv_label_create(panelBind);
    lv_obj_set_width(selftestDevicebindingLabelHint, 780);
    lv_obj_set_height(selftestDevicebindingLabelHint, LV_SIZE_CONTENT);
    lv_obj_align(selftestDevicebindingLabelHint, LV_ALIGN_TOP_MID, 0, 0);
    lv_label_set_text(selftestDevicebindingLabelHint, "请使用创想云APP扫码绑定设备");
    lv_obj_set_style_text_color(selftestDevicebindingLabelHint, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestDevicebindingLabelHint, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingLabelHint, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestDevicebindingLabelHint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(selftestDevicebindingLabelHint, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(selftestDevicebindingLabelHint, LV_OBJ_FLAG_HIDDEN);
    selftestDevicebindingLabelRegion = lv_label_create(panelBind);
    lv_label_set_text(selftestDevicebindingLabelRegion, "区域");
    lv_obj_set_width(selftestDevicebindingLabelRegion, 200);
    lv_obj_set_height(selftestDevicebindingLabelRegion, 28);
    lv_obj_align(selftestDevicebindingLabelRegion, LV_ALIGN_TOP_LEFT, 20, 15);
    lv_obj_set_style_text_font(selftestDevicebindingLabelRegion, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(selftestDevicebindingLabelRegion, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestDevicebindingLabelRegion, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN | LV_STATE_DEFAULT);
    char regions[150] = {0};
    sprintf(regions, "%s\n%s", "中国大陆", "海外服务器");
    selftestDevicebindingDropdownRegion = lv_dropdown_create(panelBind);
    lv_dropdown_set_options(selftestDevicebindingDropdownRegion, regions);
    lv_obj_set_width(selftestDevicebindingDropdownRegion, 363);
    lv_obj_set_height(selftestDevicebindingDropdownRegion, 52);
    lv_obj_align_to(selftestDevicebindingDropdownRegion, selftestDevicebindingLabelRegion, LV_ALIGN_OUT_RIGHT_MID, 10,
                    0);
    lv_obj_add_flag(selftestDevicebindingDropdownRegion, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_set_style_text_color(selftestDevicebindingDropdownRegion, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestDevicebindingDropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(selftestDevicebindingDropdownRegion, LV_TEXT_ALIGN_AUTO,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingDropdownRegion, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(selftestDevicebindingDropdownRegion, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestDevicebindingDropdownRegion, lv_color_hex(0x252729),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestDevicebindingDropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(selftestDevicebindingDropdownRegion, lv_color_hex(0x4A4E57),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(selftestDevicebindingDropdownRegion, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestDevicebindingDropdownRegion, 2, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(selftestDevicebindingDropdownRegion, lv_color_hex(0xFFFFFF),
                                LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestDevicebindingDropdownRegion, 255, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingDropdownRegion, lv_font24.font,
                               LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_dropdown_set_symbol(selftestDevicebindingDropdownRegion, &ui_img_shared_21x18);
    selftestDevicebindingQrcode = lv_qrcode_create(panelBind, 160, lv_color_hex(0xFFFFFF), lv_color_hex(0x000000));
    lv_obj_set_width(selftestDevicebindingQrcode, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestDevicebindingQrcode, LV_SIZE_CONTENT);
    lv_obj_align(selftestDevicebindingQrcode, LV_ALIGN_TOP_MID, 0, 75);
    lv_obj_add_flag(selftestDevicebindingQrcode, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(selftestDevicebindingQrcode, LV_OBJ_FLAG_SCROLLABLE);
    imageNoCode = lv_img_create(panelBind);
    lv_obj_set_width(imageNoCode, 160);
    lv_obj_set_height(imageNoCode, 160);
    lv_obj_align(imageNoCode, LV_ALIGN_TOP_MID, 0, 75);
    lv_obj_add_flag(imageNoCode, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageNoCode, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_qrcode_tips.png");
    lv_img_set_src(imageNoCode, path);
    panelRefresh = lv_obj_create(panelBind);
    lv_obj_set_width(panelRefresh, 160);
    lv_obj_set_height(panelRefresh, 160);
    lv_obj_align(panelRefresh, LV_ALIGN_TOP_MID, 0, 75);
    lv_obj_clear_flag(panelRefresh, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelRefresh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelRefresh, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelRefresh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRefresh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelRefresh, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelRefresh, 1, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_color(panelRefresh, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_border_opa(panelRefresh, 255, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_add_flag(panelRefresh, LV_OBJ_FLAG_HIDDEN);
    lv_obj_t *image = lv_img_create(panelRefresh);
    lv_obj_set_width(image, LV_SIZE_CONTENT);
    lv_obj_set_height(image, LV_SIZE_CONTENT);
    lv_obj_align(image, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_refresh.png");
    lv_img_set_src(image, path);
    labelCodeState = lv_label_create(panelBind);
    lv_obj_set_width(labelCodeState, lv_pct(94));
    lv_obj_set_height(labelCodeState, LV_SIZE_CONTENT);
    lv_obj_align_to(labelCodeState, imageNoCode, LV_ALIGN_OUT_BOTTOM_MID, 0, 10);
    lv_label_set_long_mode(labelCodeState, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelCodeState, textLoadingPleaseWait[GetLanguage()]);
    lv_obj_set_style_text_color(labelCodeState, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelCodeState, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelCodeState, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelCodeState, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelCodeState, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_style_text_line_space(labelCodeState, -2, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelHelp = lv_obj_create(panelBind);
    lv_obj_set_width(panelHelp, 30);
    lv_obj_set_height(panelHelp, 30);
    lv_obj_align_to(panelHelp, selftestDevicebindingDropdownRegion, LV_ALIGN_OUT_RIGHT_MID, 20, 0);
    lv_obj_clear_flag(panelHelp, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelHelp, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelHelp, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_left(panelHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_right(panelHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_top(panelHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_bottom(panelHelp, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelHelp, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(panelHelp, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_opa(panelHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panelHelp, LV_OBJ_FLAG_CHECKABLE);
    lv_obj_set_ext_click_area(panelHelp, 15);
    labelHelp = lv_label_create(panelHelp);
    lv_obj_set_width(labelHelp, LV_SIZE_CONTENT);
    lv_obj_set_height(labelHelp, LV_SIZE_CONTENT);
    lv_obj_align(labelHelp, LV_ALIGN_CENTER, 0, 0);
    lv_label_set_long_mode(labelHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelHelp, "?");
    lv_obj_set_style_text_color(labelHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    imageHelpArrow = lv_img_create(panelBind);
    lv_obj_set_width(imageHelpArrow, LV_SIZE_CONTENT);
    lv_obj_set_height(imageHelpArrow, LV_SIZE_CONTENT);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "ui_img_dir_up.png");
    lv_img_set_src(imageHelpArrow, path);
    lv_obj_align_to(imageHelpArrow, panelHelp, LV_ALIGN_OUT_BOTTOM_MID, 0, 5);
    lv_obj_add_flag(imageHelpArrow, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageHelpArrow, LV_OBJ_FLAG_SCROLLABLE);
    labelRegionHelp = lv_label_create(panelBind);
    lv_obj_set_width(labelRegionHelp, 441);
    lv_obj_set_height(labelRegionHelp, LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(labelRegionHelp, 10, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_align_to(labelRegionHelp, imageHelpArrow, LV_ALIGN_OUT_BOTTOM_RIGHT, 30, -1);
    lv_label_set_long_mode(labelRegionHelp, LV_LABEL_LONG_WRAP);
    lv_label_set_text(labelRegionHelp, textYourPrintersRegionMustMatchYour[GetLanguage()]);
    lv_obj_set_style_text_color(labelRegionHelp, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelRegionHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelRegionHelp, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_align(labelRegionHelp, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(labelRegionHelp, lv_color_hex(0x565962), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(labelRegionHelp, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_radius(labelRegionHelp, 4, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingPanelUser = lv_obj_create(ui_Screen_SelftestDevicebinding);
    lv_obj_set_width(selftestDevicebindingPanelUser, 800);
    lv_obj_set_height(selftestDevicebindingPanelUser, 300);
    lv_obj_align(selftestDevicebindingPanelUser, LV_ALIGN_TOP_MID, 0, 75);
    lv_obj_clear_flag(selftestDevicebindingPanelUser, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestDevicebindingPanelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestDevicebindingPanelUser, lv_color_hex(0x000000), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestDevicebindingPanelUser, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestDevicebindingPanelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(selftestDevicebindingPanelUser, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    panelUserPicture = lv_obj_create(selftestDevicebindingPanelUser);
    lv_obj_set_width(panelUserPicture, 85);
    lv_obj_set_height(panelUserPicture, 85);
    lv_obj_align(panelUserPicture, LV_ALIGN_TOP_LEFT, 30, 74);
    lv_obj_clear_flag(panelUserPicture, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(panelUserPicture, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panelUserPicture, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(panelUserPicture, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panelUserPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(panelUserPicture, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingImageUser = lv_img_create(panelUserPicture);
    lv_obj_set_width(selftestDevicebindingImageUser, LV_SIZE_CONTENT);
    lv_obj_set_height(selftestDevicebindingImageUser, LV_SIZE_CONTENT);
    lv_obj_align(selftestDevicebindingImageUser, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(selftestDevicebindingImageUser, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(selftestDevicebindingImageUser, LV_OBJ_FLAG_SCROLLABLE);
    imageUserMask = lv_img_create(panelUserPicture);
    snprintf(path, sizeof(path), "S:%s/%s", FileManagerGetDefaultUIResourceK1Path(), "img_new_binding_user_mask.png");
    lv_img_set_src(imageUserMask, path);
    lv_obj_set_width(imageUserMask, LV_SIZE_CONTENT);
    lv_obj_set_height(imageUserMask, LV_SIZE_CONTENT);
    lv_obj_align(imageUserMask, LV_ALIGN_CENTER, 0, 0);
    lv_obj_add_flag(imageUserMask, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(imageUserMask, LV_OBJ_FLAG_SCROLLABLE);
    labelUser = lv_label_create(selftestDevicebindingPanelUser);
    lv_obj_set_width(labelUser, LV_SIZE_CONTENT);
    lv_obj_set_height(labelUser, 30);
    lv_obj_align_to(labelUser, panelUserPicture, LV_ALIGN_OUT_RIGHT_TOP, 10, 4);
    lv_label_set_long_mode(labelUser, LV_LABEL_LONG_WRAP);
    lv_label_set_text_fmt(labelUser, "%s:", textUserName[GetLanguage()]);
    lv_obj_set_style_text_color(labelUser, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(labelUser, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelUser, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_update_layout(labelUser);
    lv_coord_t width = lv_obj_get_width(labelUser);
    selftestDevicebindingLabelUserName = lv_label_create(selftestDevicebindingPanelUser);
    lv_obj_set_width(selftestDevicebindingLabelUserName, 468 - width + 2);
    lv_obj_set_height(selftestDevicebindingLabelUserName, 30);
    lv_obj_align_to(selftestDevicebindingLabelUserName, labelUser, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    lv_label_set_long_mode(selftestDevicebindingLabelUserName, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text_fmt(selftestDevicebindingLabelUserName, "%s", "");
    lv_obj_set_style_text_color(selftestDevicebindingLabelUserName, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestDevicebindingLabelUserName, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingLabelUserName, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_anim_speed(selftestDevicebindingLabelUserName, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingLabelUserId = lv_label_create(selftestDevicebindingPanelUser);
    lv_obj_set_width(selftestDevicebindingLabelUserId, 480);
    lv_obj_set_height(selftestDevicebindingLabelUserId, 30);
    lv_obj_align_to(selftestDevicebindingLabelUserId, labelUser, LV_ALIGN_OUT_BOTTOM_LEFT, 0, 5);
    lv_label_set_long_mode(selftestDevicebindingLabelUserId, LV_LABEL_LONG_WRAP);
    lv_label_set_text(selftestDevicebindingLabelUserId, "ID:");
    lv_obj_set_style_text_color(selftestDevicebindingLabelUserId, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestDevicebindingLabelUserId, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingLabelUserId, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingButtonLogout = lv_btn_create(selftestDevicebindingPanelUser);
    lv_obj_set_width(selftestDevicebindingButtonLogout, 106);
    lv_obj_set_height(selftestDevicebindingButtonLogout, 52);
    lv_obj_align(selftestDevicebindingButtonLogout, LV_ALIGN_TOP_RIGHT, -30, 86);
    lv_obj_add_flag(selftestDevicebindingButtonLogout, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(selftestDevicebindingButtonLogout, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(selftestDevicebindingButtonLogout, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(selftestDevicebindingButtonLogout, lv_color_hex(0x2D2E31),
                              LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(selftestDevicebindingButtonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_color(selftestDevicebindingButtonLogout, lv_color_hex(0x60FF8B),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_opa(selftestDevicebindingButtonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(selftestDevicebindingButtonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(selftestDevicebindingButtonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(selftestDevicebindingButtonLogout, lv_color_hex(0x17CC5F),
                                  LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(selftestDevicebindingButtonLogout, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(selftestDevicebindingButtonLogout, lv_color_hex(0xFFFFFF),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_opa(selftestDevicebindingButtonLogout, 255, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingButtonLogout, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_pad_all(selftestDevicebindingButtonLogout, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    selftestDevicebindingLabelLogout = lv_label_create(selftestDevicebindingButtonLogout);
    lv_obj_set_width(selftestDevicebindingLabelLogout, lv_pct(100));
    lv_obj_set_height(selftestDevicebindingLabelLogout, LV_SIZE_CONTENT);
    lv_obj_set_align(selftestDevicebindingLabelLogout, LV_ALIGN_CENTER);
    lv_label_set_long_mode(selftestDevicebindingLabelLogout, LV_LABEL_LONG_WRAP);
    lv_label_set_text(selftestDevicebindingLabelLogout, textLogout[GetLanguage()]);
    lv_obj_set_style_text_align(selftestDevicebindingLabelLogout, LV_TEXT_ALIGN_CENTER,
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(selftestDevicebindingLabelLogout, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(selftestDevicebindingLabelLogout, lv_color_hex(0x17CC5F),
                                LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_line_space(selftestDevicebindingLabelLogout, -6, LV_PART_MAIN | LV_STATE_DEFAULT);
    labelBound = lv_label_create(selftestDevicebindingPanelUser);
    lv_obj_set_width(labelBound, lv_pct(100));
    lv_obj_set_height(labelBound, LV_SIZE_CONTENT);
    lv_obj_align(labelBound, LV_ALIGN_TOP_MID, 0, 20);
    lv_label_set_long_mode(labelBound, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_label_set_text(labelBound, textAlreadyBoundToCrealityCloud[GetLanguage()]);
    lv_obj_set_style_text_align(labelBound, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(labelBound, lv_font24.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(labelBound, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(labelBound, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(selftestDevicebindingPanelUser, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(selftestDevicebindingButtonPrev, ui_event_buttonPrev, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(selftestDevicebindingButtonNext, ui_event_buttonNext, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(selftestDevicebindingButtonSkip, ui_event_buttonSkip, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(ui_Screen_SelftestDevicebinding, ui_event_Screen_SelftestDevicebinding, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestDevicebindingDropdownRegion, ui_event_dropdownRegion, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(selftestDevicebindingButtonLogout, ui_event_buttonLogout, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(panelHelp, ui_event_panelHelp, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(panelRefresh, ui_event_panelRefresh, LV_EVENT_ALL, NULL);
}

static void ui_event_buttonPrev(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        ChangePage(PAGE_TIMEZONE);
    }
}

static void ui_event_buttonNext(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (uiStart.agreePrivacy == 0 || !HasNetwork()) {
            ChangePage(PAGE_SELFTEST_TIPS);
        } else {
            ChangePage(PAGE_SELFTEST_VERSION_CHECK);
        }
    }
}

static void ui_event_buttonSkip(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        PlayTouchTone(1);
        if (uiStart.agreePrivacy == 0 || !HasNetwork()) {
            ChangePage(PAGE_SELFTEST_TIPS);
        } else {
            ChangePage(PAGE_SELFTEST_VERSION_CHECK);
        }
    }
}

static void ui_event_privacyQuestion(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    void *decline = lv_event_get_user_data(e);
    if (code == LV_EVENT_CLICKED) {
        if (target == decline) {
            lv_label_set_recolor(selftestDevicebindingLabelHint, 1);
            lv_label_set_text(selftestDevicebindingLabelHint, textYourConsentToThePrivacyPolicy[GetLanguage()]);
            ShowCode(1);
            ShowUserPanel(0);
        } else {
            GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "p");
            if (!HasNetwork()) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:519",
                         "device binding network unconnected");
                ShowCode(1);
            } else if (systemState.mqttState != 0) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:525", "device binding qrcode exist");
                ShowCode(2);
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:530",
                         "device binding qrcode not exist");
                ShowCode(1);
            }
        }
    }
}

static void ui_event_Screen_SelftestDevicebinding(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_SCREEN_LOADED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:544", "Load SelftestDevice bingding page");
        ShowLanguage();
        ShowRegionHelp(0);
        if (deviceModel == 1017) {
            lv_obj_clear_flag(selftestDevicebindingDropdownRegion, LV_OBJ_FLAG_CLICKABLE);
        }
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowPrivacyMsgbox(textYourConsentToThePrivacyPolicy[language], textReconsider[language],
                              textAgree[language], ui_event_privacyQuestion, ui_event_privacyQuestion);
            return;
        }
        lv_label_set_text(selftestDevicebindingLabelHint, textUseTheCrealityCloudAppTo_2[GetLanguage()]);
        GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "p");
        if (!HasNetwork()) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:565", "device binding network unconnected");
            ShowCode(1);
        } else if (systemState.mqttState != 0) {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:571", "device binding qrcode exist");
            if (!SettingsHasUser()) {
                if (shownBefore) {
                    ShowCode(2);
                } else {
                    shownBefore = 1;
                    ShowNoCodeYet();
                    waitsForCode = 1;
                    waitStart = lv_tick_get();
                    ShowWaiting(1);
                    SetWaitingPos(0, -10);
                    lv_timer_t *timer = lv_timer_create(CodeTimedOut, 15000, NULL);
                    lv_timer_set_repeat_count(timer, 1);
                }
            }
        } else {
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:593", "device binding qrcode not exist");
            ShowCode(1);
        }
    }
}

static void ui_event_dropdownRegion(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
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
        lv_obj_set_style_bg_color(list, lv_color_hex(0x17CC5F), LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_SELECTED | LV_STATE_PRESSED);
        lv_obj_set_style_bg_color(list, lv_color_hex(0x17CC5F), LV_PART_SELECTED | LV_STATE_CHECKED);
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
    } else if (code == LV_EVENT_VALUE_CHANGED) {
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowPrivacyMsgbox(textYourConsentToThePrivacyPolicy[language], textReconsider[language],
                              textAgree[language], ui_event_privacyQuestion, ui_event_privacyQuestion);
        } else {
            int selected = lv_dropdown_get_selected(target);
            ShowRegionHelp(0);
            if (!HasNetwork()) {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:681",
                         "device binding network unconnected");
                ShowCode(1);
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:686", "Change the Serveroptions:%d",
                         selected);
                if (GetConfig().serverOpt != 2) {
                    char text[10] = {0};
                    snprintf(text, sizeof(text), "p%d", selected + 1);
                    SetPrinterItem(UI_SET_DEVICE_CONFIG_STATE, 3, text);
                }
                ShowNoCodeYet();
                waitsForCode = 1;
                waitStart = lv_tick_get();
                ShowWaiting(1);
                SetWaitingPos(0, -10);
                lv_timer_t *timer = lv_timer_create(CodeTimedOut, 15000, NULL);
                lv_timer_set_repeat_count(timer, 1);
            }
        }
    }
}

static void LogoutAccepted(void)
{
    PlayTouchTone(1);
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:715", "log out cxyclound");
    SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, 3, "61");
    CloseSelftestMsgbox();
    SettingsForgetUser();
    ShowNoCodeYet();
    waitsForCode = 1;
    waitStart = lv_tick_get();
    ShowWaiting(1);
    SetWaitingPos(0, -10);
    lv_timer_t *timer = lv_timer_create(CodeTimedOut, 15000, NULL);
    lv_timer_set_repeat_count(timer, 1);
}

static void LogoutDeclined(void)
{
    PlayTouchTone(1);
    CloseSelftestMsgbox();
}

static void ui_event_buttonLogout(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:739", "user sure log out");
        MsgboxAction actions[2] = {LogoutDeclined, LogoutAccepted};
        ShowSelftestMsgbox(textAreYouSure[GetLanguage()], textIfYouLogOutYouWill[GetLanguage()],
                           textCancel_1[GetLanguage()], textLogout[GetLanguage()], actions);
    }
}

static void ShowLanguage(void)
{
    unsigned char language = GetLanguage();
    if (selftestDevicebindingLabelHint != NULL) {
        lv_label_set_text(selftestDevicebindingLabelHint, textUseTheCrealityCloudAppTo_2[language]);
    }
    if (selftestDevicebindingLabelSkip != NULL) {
        lv_label_set_text(selftestDevicebindingLabelSkip, textSkip[language]);
    }
    if (selftestDevicebindingLabelNext != NULL) {
        lv_label_set_text(selftestDevicebindingLabelNext, textNext[language]);
    }
    if (selftestDevicebindingLabelPrev != NULL) {
        lv_label_set_text(selftestDevicebindingLabelPrev, textPrev[language]);
    }
    if (selftestDevicebindingLabelTitle != NULL) {
        lv_label_set_text(selftestDevicebindingLabelTitle, textCrealityCloudLogin[language]);
    }
    if (selftestDevicebindingLabelRegion != NULL) {
        lv_label_set_text(selftestDevicebindingLabelRegion, textRegion[language]);
    }
    if (selftestDevicebindingDropdownRegion != NULL) {
        char regions[150] = {0};
        memset(regions, 0, sizeof(regions));
        if (GetConfig().serverOpt == 2) {
            sprintf(regions, "%s",
                    GetConfig().serverLocal == 1 ? textChinasMainland[language] : textInternational[language]);
        } else {
            snprintf(regions, sizeof(regions), "%s\n%s", textChinasMainland[language], textInternational[language]);
        }
        char selected = lv_dropdown_get_selected(selftestDevicebindingDropdownRegion);
        lv_dropdown_clear_options(selftestDevicebindingDropdownRegion);
        lv_dropdown_set_options(selftestDevicebindingDropdownRegion, regions);
        lv_dropdown_set_selected(selftestDevicebindingDropdownRegion, GetConfig().serverOpt != 2 ? selected : 0);
    }
    if (labelBound != NULL) {
        lv_label_set_text(labelBound, textAlreadyBoundToCrealityCloud[language]);
    }
    if (selftestDevicebindingLabelLogout != NULL) {
        lv_label_set_text(selftestDevicebindingLabelLogout, textLogout[language]);
        if (strlen(textLogout[language]) > 7) {
            lv_obj_set_width(selftestDevicebindingButtonLogout, 156);
        } else {
            lv_obj_set_width(selftestDevicebindingButtonLogout, 106);
        }
    }
    if (selftestDevicebindingDropdownRegion != NULL && selftestDevicebindingLabelRegion != NULL) {
        lv_obj_align_to(selftestDevicebindingDropdownRegion, selftestDevicebindingLabelRegion, LV_ALIGN_OUT_RIGHT_MID,
                        10, 0);
    }
    if (labelUser != NULL) {
        lv_label_set_text_fmt(labelUser, "%s:", textUserName[language]);
        lv_obj_update_layout(labelUser);
        lv_coord_t width = lv_obj_get_width(labelUser);
        lv_obj_set_width(selftestDevicebindingLabelUserName, 468 - width + 2);
        lv_obj_align_to(selftestDevicebindingLabelUserName, labelUser, LV_ALIGN_OUT_RIGHT_MID, 10, 0);
    }
    if (labelRegionHelp != NULL) {
        lv_label_set_text(labelRegionHelp, textYourPrintersRegionMustMatchYour[GetLanguage()]);
    }
}

void SelftestDevicebindingShowUser(bool bound, CloudUser user)
{
    if (!IsShown()) {
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:820",
             "Load cloud user information,Device bingding page");
    if (!bound) {
        ShowUserPanel(0);
    } else {
        ShowUserPanel(1);
        if (selftestDevicebindingLabelUserName != NULL) {
            lv_label_set_text(selftestDevicebindingLabelUserName, user.name);
        }
        if (selftestDevicebindingLabelUserId != NULL) {
            lv_label_set_text_fmt(selftestDevicebindingLabelUserId, "ID:%s", user.id);
        }
        if (selftestDevicebindingImageUser != NULL) {
            char path[256] = {0};
            snprintf(path, sizeof(path), "%s:%s", "S", user.picture);
            logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:844", "UserImg file path: %s", path);
            lv_obj_clear_flag(selftestDevicebindingImageUser, LV_OBJ_FLAG_HIDDEN);
            lv_img_set_src(selftestDevicebindingImageUser, path);
            lv_obj_update_layout(selftestDevicebindingImageUser);
            int width = lv_obj_get_width(selftestDevicebindingImageUser);
            int height = lv_obj_get_height(selftestDevicebindingImageUser);
            if (width > 0 && height > 0) {
                int zoom = 21760 / width;
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:853",
                         "UserImg width: %d,height:%d, scale:%d", width, height, zoom);
                lv_img_set_zoom(selftestDevicebindingImageUser, zoom);
            } else {
                logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:859", "UserImg width: %d,height:%d",
                         width, height);
                lv_obj_add_flag(selftestDevicebindingImageUser, LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
}

void SelftestDevicebindingShowServerOption(int option)
{
    logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:867", "selftestdevicepage Change Server Option:%d",
             option);
    if (selftestDevicebindingDropdownRegion != NULL && ui_Screen_SelftestDevicebinding != NULL) {
        lv_dropdown_set_selected(selftestDevicebindingDropdownRegion, GetConfig().serverOpt != 2 ? (option - 1) : 0);
    }
}

static bool IsShown(void)
{
    if (lv_scr_act() == ui_Screen_SelftestDevicebinding && ui_Screen_SelftestDevicebinding != NULL) {
        return 1;
    }
    return 0;
}

void SelftestDevicebindingShowQrcode(void)
{
    if (!IsShown()) {
        return;
    }
    if (systemState.mqttState != 0) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:886", "selftest device binding qrcode exist");
        ShowWaiting(0);
        waitsForCode = 0;
        ShowCode(2);
    } else {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:894", "device binding qrcode not exist, ");
        if (waitsForCode) {
            return;
        }
        ShowCode(1);
    }
}

static void ShowRegionHelp(char show)
{
    if (show != 0) {
        if (imageHelpArrow != NULL) {
            lv_obj_clear_flag(imageHelpArrow, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelRegionHelp != NULL) {
            lv_obj_clear_flag(labelRegionHelp, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        if (imageHelpArrow != NULL) {
            lv_obj_add_flag(imageHelpArrow, LV_OBJ_FLAG_HIDDEN);
        }
        if (labelRegionHelp != NULL) {
            lv_obj_add_flag(labelRegionHelp, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void ui_event_panelHelp(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (labelRegionHelp != NULL && lv_obj_is_visible(labelRegionHelp)) {
            ShowRegionHelp(0);
        } else {
            ShowRegionHelp(1);
        }
    }
}

static void ui_event_panelRefresh(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    LV_UNUSED(target);
    if (code == LV_EVENT_CLICKED) {
        if (uiStart.agreePrivacy == 0) {
            int language = GetLanguage();
            ShowPrivacyMsgbox(textYourConsentToThePrivacyPolicy[language], textReconsider[language],
                              textAgree[language], ui_event_privacyQuestion, ui_event_privacyQuestion);
            return;
        }
        GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "p");
        ShowNoCodeYet();
        waitsForCode = 1;
        waitStart = lv_tick_get();
        ShowWaiting(1);
        SetWaitingPos(0, -10);
        lv_timer_t *timer = lv_timer_create(CodeTimedOut, 15000, NULL);
        lv_timer_set_repeat_count(timer, 1);
        if (panelRefresh != NULL) {
            lv_obj_add_flag(panelRefresh, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static void CodeTimedOut(lv_timer_t *timer)
{
    (void)timer;
    int waited = lv_tick_get() - waitStart;
    if (waitsForCode && waited > 13999) {
        logcImpl(1, "k1_horizontal_ui/ui_Screen_SelftestDevicebinding.c:972",
                 "selftest device binding qrcode timerout");
        ShowWaiting(0);
        waitsForCode = 0;
        SelftestDevicebindingShowQrcode();
    }
}

static void ShowNoCodeYet(void)
{
    ShowUserPanel(0);
    ShowCode(0);
}

/* state: 0 waits for the code, 1 there is none, 2 shows it */
static void ShowCode(unsigned int state)
{
    ShowUserPanel(0);
    char text[80];
    switch (state) {
    case 0:
        lv_obj_add_flag(selftestDevicebindingQrcode, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(imageNoCode, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelCodeState, textLoadingPleaseWait[GetLanguage()]);
        lv_obj_clear_flag(labelCodeState, LV_OBJ_FLAG_HIDDEN);
        if (panelRefresh != NULL) {
            lv_obj_add_flag(panelRefresh, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 1:
        lv_obj_add_flag(selftestDevicebindingQrcode, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(imageNoCode, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelCodeState, textOppsWeCouldntRefreshTheQR[GetLanguage()]);
        lv_obj_clear_flag(labelCodeState, LV_OBJ_FLAG_HIDDEN);
        if (panelRefresh != NULL) {
            lv_obj_clear_flag(panelRefresh, LV_OBJ_FLAG_HIDDEN);
        }
        break;
    case 2:
        memset(text, 0, sizeof(text));
        snprintf(text, sizeof(text), "https://qr.creality.com/scan-code?n=%s&e=%d", GetConfig().dn, GetLoginSite());
        lv_qrcode_update(selftestDevicebindingQrcode, text, strlen(text));
        if (panelRefresh != NULL) {
            lv_obj_add_flag(panelRefresh, LV_OBJ_FLAG_HIDDEN);
        }
        lv_obj_add_flag(imageNoCode, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(selftestDevicebindingQrcode, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(labelCodeState, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(labelCodeState, textUseTheCrealityCloudAppTo_2[GetLanguage()]);
        GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "6");
        break;
    }
}

static void ShowUserPanel(char bound)
{
    if (bound != 0) {
        lv_obj_add_flag(panelBind, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(selftestDevicebindingPanelUser, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(selftestDevicebindingPanelUser, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clear_flag(panelBind, LV_OBJ_FLAG_HIDDEN);
    }
}
