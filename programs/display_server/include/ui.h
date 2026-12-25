/* Builds every page at the start and changes from one to the other: display-server 1.1.8.0's k1_horizontal_ui/ui.c,
 * by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_H
#define UI_H

#include <stdbool.h>

#include "lvgl/lvgl.h"

#include "custom.h"

/* The running print. */
typedef struct {
    char name[0x100];
    char picture[0x100];
    char software[0x100]; /* that made the file */
    int startPixel;      /* 0x300: where the model begins in its picture, and ends */
    int endPixel;
    double modelHeight;  /* mm */
    double layerHeight;
    int layer;           /* 0x318 */
    int layers;
} CurrentPrint;
_Static_assert(sizeof(CurrentPrint) == 0x320, "stock size");

/* What ChangePage loads. */
typedef enum {
    PAGE_PRINT_HOME,
    PAGE_AXIS_MOVE,
    PAGE_FILE_MANAGE,
    PAGE_SETTINGS,
    PAGE_CUSTOMER_SERVICE,
    PAGE_EXPERT_MODE,
    PAGE_BED_MESH_ADJUST,
    PAGE_ABOUT_DEVICE,
    PAGE_SELFTEST_SCREWS,
    PAGE_SELFTEST_CLEAR_AREA,
    PAGE_CAMERA_SETTINGS,
    PAGE_CAMERA_LIST,
    PAGE_CHANGE_LANGUAGE,
    PAGE_DETECTION_AI,
    PAGE_DEVICE_BINDING,
    PAGE_EXCLUDE_OBJECT,
    PAGE_EXPORT_LOG,
    PAGE_NETWORK_INFO,
    PAGE_PREVIEW,
    PAGE_PRINT_HISTORY,
    PAGE_RESET_MACHINE,
    PAGE_SELFTEST_ALL,
    PAGE_SELFTEST_COMPLETED,
    PAGE_SELFTEST_DEVICE_BINDING,
    PAGE_SELFTEST_NETWORK,
    PAGE_SELFTEST_PRIVACY_POLICY,
    PAGE_SELFTEST_TIPS,
    PAGE_SUB_DIR,
    PAGE_TIMEZONE,
    PAGE_VIDEO_INFO,
    PAGE_UPDATE_VERSION,
    PAGE_FACTORY_TEST,
    PAGE_MACHINE_TEST,
    PAGE_DAILY_MAINTENANCE,
    PAGE_CONSUMABLE_PARTS,
    PAGE_CFS_CONSUMABLE_PARTS,
    PAGE_MODULE_TEST,
    PAGE_ROOT_ACCOUNT_INFO,
    PAGE_ROOT_POLICY,
    PAGE_SMART_LIGHT,
    PAGE_SELFTEST_VERSION_CHECK,
    PAGE_AUTO_DRY_SETTING,
    PAGE_MANUAL_DRY_SETTING,
    PAGE_NONE, /* before the first */
} Page;

extern int checkVersionFlag;            /* 0x137ad94: answers to come that only the version page wants */
extern signed char checkCfsVersionFlag; /* 0x137ad98: the same for the boxes */
extern bool firstUpgradeCheck;          /* 0x137ad99: the first question for updates was not sent */
extern bool updateAsked;                /* 0x137ad9a: once after the first contact with the cloud */
extern CurrentPrint currentPrint;       /* 0x137ada0 */

void UiInit(UiStart start);                             /* 0x4f3f4 */
void ChangePage(int page);                              /* 0x4f890 */
Page GetCurrentPage(void);                              /* 0x4ff4c */
void SetMachineBusy(int what); /* 0x4ff70: 0 idle; nothing calls these two */
bool CanChangeState(void);     /* 0x4ffa0: says so when not */
void LabelSetValue(lv_obj_t *label, const char *value); /* 0x500c0: behind the colon */
void LabelSetName(lv_obj_t *label, const char *name);   /* 0x501d0: before the colon */
void PauseGif(lv_obj_t *gif);                           /* 0x5028c */
void ResumeGif(lv_obj_t *gif);                          /* 0x502dc */
/* at once, whatever the last three say */
void LoadScreen(lv_obj_t *screen, lv_scr_load_anim_t anim, unsigned int time, unsigned int delay); /* 0x5033c */

#endif
