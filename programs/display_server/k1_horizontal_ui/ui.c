/* Builds every page at the start and changes from one to the other.
 * display-server 1.1.8.0's k1_horizontal_ui/ui.c (0x4f3d0-0x5036c), 1:1 reference. GPLv3. */
#include "ui.h"

#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "commu_thread.h"
#include "custom.h"
#include "language.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "ServerMessage.h"
#include "ShareState.h"
#include "stock_data.h"
#include "ui_comp.h"
#include "ui_custom_messagebox.h"
#include "ui_custom_numbers_keys.h"
#include "ui_Screen_AboutDevice.h"
#include "ui_Screen_AutoDrySetting.h"
#include "ui_screen_AxisMove.h"
#include "ui_Screen_BedMeshAdjust.h"
#include "ui_screen_camera_settings.h"
#include "ui_screen_CameraList.h"
#include "ui_screen_cfs_consumable_parts_replacement.h"
#include "ui_Screen_Changelanguage.h"
#include "ui_screen_consumable_parts_replacement.h"
#include "ui_Screen_CustomerService.h"
#include "ui_screen_daily_maintenance.h"
#include "ui_screen_DetectionAI.h"
#include "ui_Screen_Devicebinding.h"
#include "ui_Screen_ExcludeObject.h"
#include "ui_screen_ExpertHotPid.h"
#include "ui_Screen_ExpertMode.h"
#include "ui_screen_ExpertTraffic.h"
#include "ui_screen_ExpertZoffset.h"
#include "ui_Screen_Exportlog.h"
#include "ui_Screen_FactoryTest.h"
#include "ui_screen_FileManage.h"
#include "ui_Screen_MachineTest.h"
#include "ui_Screen_ManualDrySetting.h"
#include "ui_screen_ModuleTest.h"
#include "ui_screen_multi_color_common.h"
#include "ui_Screen_NetworkInfo.h"
#include "ui_Screen_OFF.h"
#include "ui_screen_Preview.h"
#include "ui_screen_PrintHistory.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_ResetMachine.h"
#include "ui_Screen_RootAccountInfo.h"
#include "ui_Screen_RootPolicy.h"
#include "ui_Screen_SelftestAll.h"
#include "ui_Screen_SelftestClearArea.h"
#include "ui_Screen_SelftestCompleted.h"
#include "ui_Screen_SelftestDevicebinding.h"
#include "ui_Screen_SelftestNetwork.h"
#include "ui_Screen_SelftestPrivacyPolicy.h"
#include "ui_Screen_SelftestScrews.h"
#include "ui_Screen_SelftestTips.h"
#include "ui_Screen_SelftestVersionCheck.h"
#include "ui_Screen_Settings.h"
#include "ui_screen_smart_light_settings.h"
#include "ui_screen_SubDir.h"
#include "ui_Screen_TimezoneSettings.h"
#include "ui_Screen_Updateversion.h"
#include "ui_screen_VedioInfo.h"
#include "ui_Screen_VersionCheck.h"
#include "ui_Screen_Widgets.h"

void *uiUnused1 = NULL;
int checkVersionFlag = 0;
signed char checkCfsVersionFlag = 0;
bool firstUpgradeCheck = 0;
bool updateAsked = 0;
void *uiUnused2 = NULL;
CurrentPrint currentPrint = {0};
static Page currentPage = PAGE_NONE;
static struct {
    int unused;
    int busy; /* 0 idle */
} machine;

static void PrintLvglLog(const char *text);

void UiInit(UiStart start)
{
    lv_log_register_print_cb(PrintLvglLog);
    LV_EVENT_GET_COMP_CHILD = lv_event_register_id();
    lv_disp_t *display = lv_disp_get_default();
    lv_theme_t *theme = lv_theme_default_init(display, lv_palette_main(LV_PALETTE_BLUE), lv_palette_main(LV_PALETTE_RED), false, LV_FONT_DEFAULT);
    ColorDataInit();
    lv_disp_set_theme(display, theme);
    ui_screen_camera_settings_screen_init();
    ui_screen_CameraList_screen_init();
    ui_screen_VedioInfo_screen_init();
    ui_Screen_Changelanguage_screen_init();
    ui_Screen_Exportlog_screen_init();
    ui_Screen_Settings_screen_init();
    ui_Screen_Updateversion_screen_init();
    ui_Screen_AboutDevice_screen_init();
    ui_Screen_ResetMachine_screen_init();
    ui_Screen_SelftestPrivacyPolicy_screen_init();
    ui_Screen_SelftestAll_screen_init();
    ui_Screen_NetworkInfo_screen_init();
    ui_Screen_OFF_screen_init();
    ui_Screen_TimezoneSettings_screen_init();
    ui_screen_AxisMove_screen_init();
    ui_screen_FileManage_screen_init();
    ui_screen_SubDir_screen_init();
    ui_screen_PrintHistory_screen_init();
    ui_screen_Preview_screen_init();
    ui_Screen_CustomerService_screen_init();
    ui_Screen_ExcludeObject_screen_init();
    ui_Screen_ExpertMode_screen_init();
    ui_screen_ExpertZoffset_screen_init();
    ui_screen_ExpertTraffic_screen_init();
    ui_screen_ExpertHotPid_screen_init();
    ui_Screen_VersionCheck_screen_init();
    ui_Screen_RootAccountInfo_screen_init();
    ui_Screen_RootPolicy_screen_init();
    ui_screen_daily_maintenance_screen_init();
    ui_screen_consumable_parts_replacement_screen_init();
    ui_screen_cfs_consumable_parts_replacement_screen_init();
    ui_screen_ModuleTest_screen_init();
    ui_screen_PrintHome_screen_init();
    ui_screen_smart_light_settings_screen_init();
    ui_Screen_AutoDrySetting_screen_init();
    ui_Screen_ManualDrySetting_screen_init();
    CreateMsgbox();
    CreateSideBar();
    CreatePrintCompletedMsg();
    CreateAppraisalMsgbox();
    CmdGetLanguage();
    if (deviceModel == 1013 || deviceModel == 1014 || deviceModel == 1015 || deviceModel == 1016 ||
        deviceModel == 1017 || deviceModel == 1018) {
        GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "d");
    }
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "4");
    GetPrinterItem(UI_GET_XYZ_AXIS_RANGE, 2, "1");
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "o");
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "7");
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "l");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "b");
    GetPrinterItem(UI_GET_DEVICE_STATE_PUSH, 2, "5");
    CmdGetWifi();
    CmdGetLight();
    CmdGetFans();
    GetPrinterItem(UI_GET_DEVICE_CONFIG_STATE, 2, "p");
    AxisMoveSetZDirection(start.zDirection);
    if (systemState.udisk) {
        char mark[256] = {0};
        DeviceState state = GetDeviceState();
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wformat-truncation" /* stock leaves room for 256, not for the whole path */
        snprintf(mark, sizeof(mark), "%s/%s", state.udiskPath, GetFirstStartMark());
#pragma GCC diagnostic pop
        logcImpl(1, "k1_horizontal_ui/ui.c:143", "the path %s", mark);
        if (access(mark, F_OK) == 0) {
            isFirstStart = true;
            ChangePage(PAGE_SELFTEST_ALL);
            return;
        }
    }
    firstUpgradeCheck = true;
    CmdGetFileScan();
    if (!isFirstStart) {
        ChangePage(PAGE_PRINT_HOME);
        CmdGetPrintState();
        EnterUpdatePage(1);
        settingsVersionFlag++;
        if (settingsVersionFlag <= 0) {
            settingsVersionFlag = 1;
        }
        CmdGetCfs();
    } else {
        ui_Screen_SelftestScrews_screen_init();
        ui_Screen_SelftestCompleted_screen_init();
        ui_Screen_SelftestTips_screen_init();
        ui_Screen_SelftestClearArea_screen_init();
        ui_Screen_SelftestDevicebinding_screen_init();
        ui_Screen_SelftestNetwork_screen_init();
        ui_Screen_SelftestVersionCheck_screen_init();
        ChangePage(PAGE_CHANGE_LANGUAGE);
    }
    if (IsFactoryTest()) {
        ui_Screen_FactoryTest_screen_init();
        ChangePage(PAGE_FACTORY_TEST);
    }
    if (IsMachineTest()) {
        ui_Screen_MachineTest_screen_init();
        ChangePage(PAGE_MACHINE_TEST);
    }
}

static void PrintLvglLog(const char *text)
{
    logcImpl(1, "k1_horizontal_ui/ui.c:196", "%s", text);
}

void ChangePage(int page)
{
    if (page > PAGE_MANUAL_DRY_SETTING) {
        logcImpl(3, "k1_horizontal_ui/ui.c:204", "page number error, exit");
        return;
    }
    logcImpl(1, "k1_horizontal_ui/ui.c:207", "change cur page %d,pagenumber:%d", currentPage, page);
    CloseMessagebox();
    HideNumberKeys();
    if (currentPage == (Page)page && currentPage != PAGE_SELFTEST_PRIVACY_POLICY) {
        return;
    }
    currentPage = page;
    switch (page) {
    case PAGE_PRINT_HOME:
        PrintHomeLoad();
        ShowSideBar();
        SelectSideBar(0);
        break;
    case PAGE_AXIS_MOVE:
        AxisMoveLoad();
        ShowSideBar();
        SelectSideBar(1);
        break;
    case PAGE_FILE_MANAGE:
        FileManageLoad();
        ShowSideBar();
        SelectSideBar(2);
        break;
    case PAGE_SETTINGS:
        SettingsLoad();
        ShowSideBar();
        SelectSideBar(3);
        break;
    case PAGE_CUSTOMER_SERVICE:
        CustomerServiceLoad();
        ShowSideBar();
        SelectSideBar(4);
        break;
    case PAGE_EXPERT_MODE:
        LoadScreen(ui_Screen_ExpertMode, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_BED_MESH_ADJUST:
        if (ui_Screen_BedMeshAdjust != NULL) {
            LoadScreen(ui_Screen_BedMeshAdjust, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        }
        return;
    case PAGE_ABOUT_DEVICE:
        LoadScreen(ui_Screen_AboutDevice, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        break;
    case PAGE_SELFTEST_SCREWS:
        LoadScreen(ui_Screen_SelftestScrews, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_SELFTEST_CLEAR_AREA:
        LoadScreen(ui_Screen_SelftestClearArea, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_CAMERA_SETTINGS:
        LoadScreen(ui_screen_camera_settings, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_CAMERA_LIST:
        LoadScreen(ui_screen_CameraList, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_CHANGE_LANGUAGE:
        LoadScreen(ui_Screen_Changelanguage, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_DETECTION_AI:
        DetectionAILoad();
        ShowSideBar();
        break;
    case PAGE_DEVICE_BINDING:
        if (ui_Screen_Devicebinding != NULL) {
            LoadScreen(ui_Screen_Devicebinding, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        }
        return;
    case PAGE_EXCLUDE_OBJECT:
        LoadScreen(ui_Screen_ExcludeObject, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_EXPORT_LOG:
        LoadScreen(ui_Screen_Exportlog, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_NETWORK_INFO:
        LoadScreen(ui_Screen_NetworkInfo, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_PREVIEW:
        PreviewLoad();
        ShowSideBar();
        break;
    case PAGE_PRINT_HISTORY:
        PrintHistoryLoad();
        ShowSideBar();
        break;
    case PAGE_RESET_MACHINE:
        LoadScreen(ui_Screen_ResetMachine, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_SELFTEST_ALL:
        LoadScreen(ui_Screen_SelftestAll, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_SELFTEST_COMPLETED:
        LoadScreen(ui_Screen_SelftestCompleted, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_SELFTEST_DEVICE_BINDING:
        LoadScreen(ui_Screen_SelftestDevicebinding, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_SELFTEST_NETWORK:
        LoadScreen(ui_Screen_SelftestNetwork, LV_SCR_LOAD_ANIM_MOVE_LEFT, 500, 0);
        HideSideBar();
        break;
    case PAGE_SELFTEST_PRIVACY_POLICY:
        LoadScreen(ui_Screen_SelftestPrivacyPolicy, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_SELFTEST_TIPS:
        LoadScreen(ui_Screen_SelftestTips, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_SUB_DIR:
        SubDirLoad();
        ShowSideBar();
        break;
    case PAGE_TIMEZONE:
        LoadScreen(ui_Screen_TimezoneSettings, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_VIDEO_INFO:
        LoadScreen(ui_screen_VedioInfo, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_UPDATE_VERSION:
        LoadScreen(ui_Screen_VersionCheck, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_FACTORY_TEST:
        FactoryTestLoad();
        HideSideBar();
        break;
    case PAGE_MACHINE_TEST:
        MachineTestLoad();
        HideSideBar();
        break;
    case PAGE_DAILY_MAINTENANCE:
        LoadScreen(ui_screen_daily_maintenance, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_CONSUMABLE_PARTS:
        LoadScreen(ui_screen_consumable_parts_replacement, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_CFS_CONSUMABLE_PARTS:
        LoadScreen(ui_screen_cfs_consumable_parts_replacement, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_MODULE_TEST:
        ModuleTestLoad();
        break;
    case PAGE_ROOT_ACCOUNT_INFO:
        RootAccountInfoLoad();
        ShowSideBar();
        break;
    case PAGE_ROOT_POLICY:
        RootPolicyLoad();
        HideSideBar();
        break;
    case PAGE_SMART_LIGHT:
        LoadScreen(ui_screen_smart_light_settings, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_SELFTEST_VERSION_CHECK:
        if (ui_Screen_SelftestVersionCheck == NULL) {
            return;
        }
        LoadScreen(ui_Screen_SelftestVersionCheck, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        HideSideBar();
        break;
    case PAGE_AUTO_DRY_SETTING:
        LoadScreen(ui_Screen_AutoDrySetting, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    case PAGE_MANUAL_DRY_SETTING:
        LoadScreen(ui_Screen_ManualDrySetting, LV_SCR_LOAD_ANIM_FADE_IN, 500, 0);
        ShowSideBar();
        break;
    default:
        logcImpl(2, "k1_horizontal_ui/ui.c:285", "don't match the numberpage");
        break;
    }
}

Page GetCurrentPage(void)
{
    return currentPage;
}

void SetMachineBusy(int what)
{
    machine.busy = what;
}

bool CanChangeState(void)
{
    if (machine.busy == 0) {
        logcImpl(1, "k1_horizontal_ui/ui.c:303", "machine is idle, change state");
        return true;
    }
    logcImpl(2, "k1_horizontal_ui/ui.c:308", "machine is busy, can't change state");
    switch (machine.busy) {
    case 1:
        ShowMsgbox(textTheMachineIsInOperationPlease[GetLanguage()], NULL, 1000, lv_layer_top());
        break;
    case 2:
        ShowMsgbox(textTheMachineIsInOperationPlease[GetLanguage()], NULL, 1000, lv_layer_top());
        break;
    case 3:
        ShowMsgbox(textTheMachineIsInOperationPlease[GetLanguage()], NULL, 1000, lv_layer_top());
        break;
    }
    return false;
}

void LabelSetValue(lv_obj_t *label, const char *value)
{
    char name[256] = {0};
    char *text = NULL;
    char *colon = NULL;
    if (label != NULL) {
        text = lv_label_get_text(label);
        memset(name, 0, sizeof(name));
        colon = strchr(text, ':');
        if (colon != NULL) {
            strncpy(name, text, colon - text + 1);
        } else {
            snprintf(name, sizeof(name), "%s:", text);
        }
        if (value != NULL) {
            lv_label_set_text_fmt(label, "%s %s", name, value);
        } else {
            lv_label_set_text_fmt(label, "%s %s", name, "");
        }
    }
}

void LabelSetName(lv_obj_t *label, const char *name)
{
    if (label != NULL && name != NULL) {
        char value[256] = {0};
        char *text = lv_label_get_text(label);
        char *colon = strchr(text, ':');
        if (colon != NULL) {
            strncpy(value, colon, sizeof(value) - 1);
        } else {
            strncpy(value, ":", sizeof(value) - 1);
        }
        lv_label_set_text_fmt(label, "%s%s", name, value);
    }
}

void PauseGif(lv_obj_t *gif)
{
    lv_gif_t *player = (lv_gif_t *)gif;
    if (player != NULL && player->timer != NULL) {
        lv_timer_pause(player->timer);
    }
}

void ResumeGif(lv_obj_t *gif)
{
    lv_gif_t *player = (lv_gif_t *)gif;
    if (player != NULL && player->timer != NULL) {
        lv_timer_resume(player->timer);
        lv_timer_reset(player->timer);
    }
}

void LoadScreen(lv_obj_t *screen, lv_scr_load_anim_t anim, unsigned int time, unsigned int delay)
{
    (void)anim;
    (void)time;
    (void)delay;
    lv_disp_load_scr(screen);
}
