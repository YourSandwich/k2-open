/* The data of boxes, slots and materials that the pages share: display-server 1.1.8.0's
 * k1_horizontal_ui/ui_screen_multi_color_common.c, by stock entry. Names are ours: stock is stripped. GPLv3. */
#ifndef UI_SCREEN_MULTI_COLOR_COMMON_H
#define UI_SCREEN_MULTI_COLOR_COMMON_H

#include <stdbool.h>

#include "lvgl/lvgl.h"
#include <json-c/json.h>

#define NO_COLOR 0x525151 /* of a slot whose filament is not known */

/* What the page of the CFS shows of a slot. */
typedef struct {
    lv_obj_t *ring;                 /* 0x110 */
    lv_obj_t *disc;
    lv_obj_t *ticks[4];
    lv_obj_t *mark;                 /* 0x128: "?" or "/" */
    lv_obj_t *typeLabel;
    lv_obj_t *tabMark;              /* 0x130: the same on the tab of its box */
    lv_obj_t *tabDisc;
    lv_obj_t *colorBar;             /* 0x138 */
    lv_obj_t *colorBorder;
    lv_obj_t *button;
    lv_obj_t *stateIcon;
    lv_obj_t *numberLabel;
    lv_obj_t *numberBox;            /* 0x14c */
    lv_obj_t *officialIcon;         /* 0x150: of the spool holder */
} SlotObjects;
_Static_assert(sizeof(SlotObjects) == 0x44, "stock size");

/* One slot of a CFS, and the spool holder. */
typedef struct {
    int state;                      /* 0 empty, 1 there, 2 known by its tag */
    unsigned int color;             /* 0xRRGGBB */
    unsigned char percent;          /* what is left */
    unsigned char editState;        /* 1 known, 2 not */
    unsigned char loaded;           /* in the nozzle; of the spool holder: there is filament */
    unsigned char official;
    char filamentId[12];
    unsigned short minTemp;
    unsigned short maxTemp;
    char name[0x68];
    char type[0x20];
    char brand[0x68];
    float pressure;                 /* pressure advance */
    SlotObjects objects;            /* 0x110 */
    unsigned char matched;          /* 0x154 */
    unsigned char maxVSpeed;
    unsigned char position;         /* 0x156: 0 to 15 */
    unsigned char isRack;           /* the spool holder, not a slot */
    float diameter;
    unsigned short maxChamberTemp;  /* 0x15c */
    unsigned short inPrint;
    unsigned char scrap;
} CfsSlot;
_Static_assert(sizeof(CfsSlot) == 0x164, "stock size");

/* One box: four slots, and one or two chambers that dry. The second chamber's fields end in B. */
typedef struct {
    CfsSlot slots[4];
    unsigned char present;          /* 0x590 */
    unsigned char humidity;
    unsigned char connected;
    unsigned char number;           /* 1 to 4 */
    char version[0x20];
    char serial[0x20];
    unsigned int rfidScrap;         /* 0x5d4 */
    unsigned short isPro;           /* a CFS-Pro: it dries */
    unsigned short ac;
    unsigned char unused5dc[2];
    unsigned char humidityA;        /* 0x5de */
    unsigned char temperatureA;
    unsigned char autoDryA;
    unsigned char modeA;
    unsigned char progressA;
    unsigned char fanA;
    unsigned char reasonA;
    unsigned char humidityB;        /* 0x5e5 */
    unsigned char temperatureB;
    unsigned char autoDryB;
    unsigned char modeB;
    unsigned char progressB;
    unsigned char fanB;
    unsigned char reasonB;
    unsigned short leftTimeA;       /* 0x5ec */
    unsigned short totalTimeA;
    unsigned short leftTimeB;
    unsigned short totalTimeB;
} CfsBox;
_Static_assert(sizeof(CfsBox) == 0x5f4, "stock size");

bool IsNoFilamentLoaded(void);                                  /* 0x1be934: as the CFS says */
void SetFilamentLoaded(int loaded);                             /* 0x1be968 */
bool IsCfsEnabled(void);                               /* 0x1be9d8: 0 without a box */
void SetCfsEnabled(bool on);                                    /* 0x1bea0c */
CfsSlot *GetRackSlot(void);                                     /* 0x1bea88: the spool holder */
void SetRackEmpty(bool empty);                                  /* 0x1beaa8: draws it too */
CfsBox *GetCfsBox(unsigned char index);                         /* 0x1bebd4: 0 to 3, else NULL */
CfsBox *GetFirstCfsBox(void);                                   /* 0x1bec24: the first one that is there */
CfsSlot *GetCfsSlot(unsigned char position);                    /* 0x1becb8: 0 to 15 */
int CountCfsBoxes(void);                                        /* 0x1bed40 */
unsigned char CfsPosition(unsigned char box, unsigned char slot); /* 0x1bedc0: box 1 to 4, slot 0 to 3; 255 else */
int GetFirstCfsBoxIndex(void);                                  /* 0x1bee4c */
bool HasCfsBox(unsigned char index);                            /* 0x1beed0 */
bool IsCfsPosition(unsigned char position);                     /* 0x1bef3c */
/* this and the next ten keep a slot's picture in all four boxes */
void SetSlotMark(lv_obj_t *mark, unsigned char slot); /* 0x1befa4 */
void SetSlotTypeLabel(lv_obj_t *label, unsigned char slot);     /* 0x1bf02c */
void SetSlotColorBar(lv_obj_t *bar, unsigned char slot);        /* 0x1bf0b4 */
bool IsCfsSlotLoaded(void);                                     /* 0x1bf13c: one of the sixteen is in the nozzle */
void SetSlotColorBorder(lv_obj_t *border, unsigned char slot);  /* 0x1bf1f4 */
void SetSlotTicks(lv_obj_t *top, lv_obj_t *bottom, lv_obj_t *left, lv_obj_t *right, unsigned char slot); /* 0x1bf27c */
void SetSlotRing(lv_obj_t *ring, unsigned char slot);           /* 0x1bf338 */
void SetSlotDisc(lv_obj_t *disc, unsigned char slot);           /* 0x1bf3c0 */
void SetSlotButton(lv_obj_t *button, unsigned char slot);       /* 0x1bf448 */
void SetSlotStateIcon(lv_obj_t *icon, unsigned char slot);      /* 0x1bf4d0 */
void SetSlotNumberLabel(lv_obj_t *label, unsigned char slot);   /* 0x1bf558 */
void SetSlotNumberBox(lv_obj_t *box, unsigned char slot);       /* 0x1bf5e0 */
unsigned int GetPaletteColor(unsigned char index);              /* 0x1bf690: 0 to 23 */
int FindPaletteColor(unsigned int color);                       /* 0x1bf6e8: 24 when it is none of them */
int GetPaletteSize(void);                                       /* 0x1bf768: 24 */
lv_color_t ContrastColor(unsigned int color);                   /* 0x1bf784: black or white */
unsigned int ContrastRgb(unsigned int color);                   /* 0x1bf7c0 */
bool IsColorDark(unsigned int color);                           /* 0x1bf830: nearer to black than to white */
void ClearCfsBox(unsigned char box);                            /* 0x1bf944: 1 to 4 */
void ForgetCfsBoxes(void); /* 0x1bfa98: none is there until the next list says so */
void ClearCfsSlotsInPrint(void);                                /* 0x1bfb44 */
void ClearRackInPrint(void);                                    /* 0x1bfbe0 */
void SetRackInPrint(void);                                      /* 0x1bfc14 */
void SetCfsBoxMaterUsingInPrint(void);                          /* 0x1bfc48 */
void ClearCfsMatched(void);                                     /* 0x1c0170 */
void InitCfsSlot(CfsSlot *slot);                                /* 0x1c0354 */
const char *GetCfsSlotType(unsigned char position);             /* 0x1c0448: PLA and so on */
const char *CfsSlotShortName(unsigned char position);           /* 0x1c054c: "1A", with the box's own number */
const char *CfsSlotName(unsigned char position);                /* 0x1c061c: "T1A", with the box's own number */
const char *CfsPositionName(unsigned char position);            /* 0x1c06ec: "T1A", by position */
unsigned char FindCfsBox(unsigned char number);                 /* 0x1c0798: its index, 255 without */
int FindCfsPosition(const char *name);                          /* 0x1c083c: of "T1A" */
int HexToInt(const char *text);                                 /* 0x1c0aa8 */
unsigned short TextToUshort(char *text);                        /* 0x1c0b5c: cuts it at the point */
float TextToFloat(const char *text);                            /* 0x1c0bc8 */
void FitLabelFont(lv_obj_t *label, unsigned short height, const lv_font_t *large,
                  const lv_font_t *small, int unused); /* 0x1c0c0c */
void SetObjRect(lv_obj_t *obj, int x, int y, int width, int height); /* 0x1c0cb0 */
void SetObjBackground(lv_obj_t *obj, lv_style_selector_t selector, lv_color_t color, unsigned char opa,
                      int border); /* 0x1c0d18 */
lv_obj_t *CreateBox(lv_obj_t *parent, int x, int y, int width, int height, lv_color_t color, unsigned char opa,
                    int border);                                /* 0x1c0d84 */
lv_obj_t *CreateLabel(lv_obj_t *parent, const char *text, int x, int y, int width, int height, const lv_font_t *font,
                      lv_style_selector_t selector);            /* 0x1c0fec */
lv_obj_t *CreateImage(lv_obj_t *parent, const void *source, int x, int y, int width, int height,
                      unsigned char align); /* 0x1c10dc */
lv_obj_t *CreatePanel(lv_obj_t *parent, int x, int y, int width, int height, lv_style_selector_t selector,
                      lv_color_t color, unsigned char opa, int border); /* 0x1c11a0 */
lv_obj_t *CreateButton(lv_obj_t *parent, int x, int y, int width, int height, lv_style_selector_t selector,
                       lv_color_t color, unsigned char opa, int border); /* 0x1c1244 */
lv_obj_t *CreateTextButton(lv_obj_t *parent, int x, int y, int width, int height, lv_style_selector_t selector,
                           lv_color_t color, unsigned char opa, int border, const char *text, lv_event_cb_t pressed,
                           void *data);                         /* 0x1c1338 */
lv_obj_t *CreateRoundButton(lv_obj_t *parent, int x, int y, lv_style_selector_t selector, lv_color_t color,
                            unsigned char opa, int radius, const char *text, lv_event_cb_t pressed); /* 0x1c1508 */
lv_obj_t *CreateLine(lv_obj_t *parent, int width, const lv_point_t *points, unsigned short count,
                     lv_color_t color); /* 0x1c176c */
int ui_event_CloseCfsDialog(lv_event_t *e);                     /* 0x1c1c20: with user data on to the page for drying */
signed char FindBoxText(const char *text);                      /* 0x1c1cbc: 0 to 3 of the four names of boxes */
const char *GetBoxText(signed char index);                      /* 0x1c1d60 */
const char *GetCfsBoxVersion(signed char number);               /* 0x1c1dc0: 1 to 4 */
unsigned char GetCfsBoxMask(void);                              /* 0x1c1ec4: a bit per box that is there */
void DeleteObj(lv_obj_t **obj);                                 /* 0x1c1fb0: and clears the pointer */
void ReadMaterialDatabase(const char *name, CfsSlot *slot);     /* 0x1c2004 */
int ColorDataInit(void);                                        /* 0x1c2460: always 0 */
int SendCfsSlot(CfsSlot *slot);                                 /* 0x1c2480: an edited slot, as JSON */
int ParseCfsSlot(json_object *json, CfsSlot *slot, unsigned char official); /* 0x1c2b00 */
short ParseMaterialChange(const char *json);                    /* 0x1c30f8: a slot was changed: which */
void SendRefreshRfidCmd(int box, int slot);                     /* 0x1c3338: reads the tag again */
/* for a drop-down list */
int GetMaterNameOptionsFromFile(const char *brand, const char *type, char *options, int size); /* 0x1c344c */
int GetMaterTypeOptionsFromFile(const char *brand, char *options, int size); /* 0x1c35ec */
int GetBrandOptionsFromFile(char *options, int size);           /* 0x1c384c */
void WriteMaterialOptions(void); /* 0x1c3a54: the three lists above, out of the database */
int ParseFileColors(json_object *json);                         /* 0x1c3f70: colours and materials of a gcode file */
void MakeMaterialDryInfo(void);                                 /* 0x1c485c: writes the file when it is missing */
void ShowCfsDrying(void);                                       /* 0x1c4890: the sign on the home page */
void ShowCfsVersions(void);                                     /* 0x1c4994 */
bool IsDrying(unsigned char mode, unsigned char percent);       /* 0x1c5030 */
bool IsDryingOrAuto(unsigned char mode, unsigned char percent); /* 0x1c50a4: mode 2 counts too */

/* nothing in stock's program calls these */
int IsNoFilament(void);                                         /* 0x1be8f0 */
unsigned char CountCfsSlots(void);                              /* 0x1bef74 */
void SetSlotNothing(int unused, unsigned char slot);            /* 0x1bf668 */
void ClearCfsBoxes(void);                                       /* 0x1bfa34 */
void SetCfsMatched(int position, int matched);                  /* 0x1c00c8 */
int FindNearestPaletteColor(int color);                         /* 0x1c0218 */
int GetCfsSlotColor(unsigned char position);                    /* 0x1c02d4 */
int GetCfsSlotChamberTemp(unsigned char position);              /* 0x1c04cc */
lv_obj_t *CreateCheckbox(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, const char *text); /* 0x1c0e3c */
lv_obj_t *CreateHiddenDisc(lv_obj_t *parent);                   /* 0x1c16cc */
lv_obj_t *ShowQuestion(const char *text, const char *leftText, const char *rightText, lv_event_cb_t left, lv_event_cb_t right); /* 0x1c188c */
void SendRefresh1ERfidCmd(void);                                /* 0x1c33f0 */
const char *GetMaterialType(const char *id);                    /* 0x1c4a8c */
int GetMaterialChamberTemp(const char *id);                     /* 0x1c4b78 */

#endif
