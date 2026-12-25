/* The data of boxes, slots and materials that the pages share.
 * display-server 1.1.8.0's k1_horizontal_ui/ui_screen_multi_color_common.c (0x1be838-0x1c5128), 1:1 reference. GPLv3. */
#include "ui_screen_multi_color_common.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <json-c/json.h>

#include "commu_thread.h"
#include "FileManager.h"
#include "logc.h"
#include "lvgl_cmd.h"
#include "multiColor.h"
#include "mystyle.h"
#include "return_nothing.h"
#include "ShareState.h"
#include "ui.h"
#include "ui_screen_multi_color_box.h"
#include "ui_screen_multi_color_printer.h"
#include "ui_screen_PrintHome.h"
#include "ui_Screen_Updateversion.h"

/* Stock has functions with a result that end without one. */
#pragma GCC diagnostic ignored "-Wreturn-type"

typedef struct Rgb {
    unsigned char red;
    unsigned char green;
    unsigned char blue;
} Rgb;

typedef struct MaterialChamber {
    char id[12];
    unsigned int maxChamberTemp;
    char type[16];
} MaterialChamber;
static const unsigned int palette[24] = {
    0xF4E076, 0xFF614B, 0x6C84FF, 0x9CFF4F, 0xBA552A, 0xFF1E1E, 0xFFFFFF, 0x9EA7AE,
    0xCE58F8, 0x26EEEE, 0x66DBA2, 0xFC9DA9, 0xFF8B1F, 0x1B04AE, 0x000000, 0x7A92AC,
    0x00A3FF, 0x72A530, 0x3DDF57, 0xFF37AF, 0xFFF014, 0xB2A1E1, 0x8A43FF, 0xFFA800,
};

static bool isCfsEnabled = true;
static char *boxTexts[4] = {"CFS 1", "CFS 2", "CFS 3", "CFS 4"};
static CfsBox cfsBoxes[4];
static CfsSlot rackSlot;
static int isFilamentLoaded;
static MaterialChamber *materials;
static unsigned int materialCount;
static char shortName[8];
static char slotName[8];
static char positionName[8];

static double ColorDistance(unsigned int first, unsigned int second);
static void ReadMaterials(void);

int IsNoFilament(void)
{
    int empty = 0;
    if (isFilamentLoaded == 0)
        empty = 1;
    return empty;
}

bool IsNoFilamentLoaded(void)
{
    return isFilamentLoaded == 0;
}

void SetFilamentLoaded(int loaded)
{
    isFilamentLoaded = loaded;
    if (CountCfsBoxes() && IsCfsEnabled()) {
        bool empty __attribute__((unused)) = false;
        if (isFilamentLoaded == 0)
            empty = true;
    }
}

bool IsCfsEnabled(void)
{
    if (CountCfsBoxes() == 0)
        return false;
    return isCfsEnabled;
}

void SetCfsEnabled(bool on)
{
    isCfsEnabled = on;
    if (!isCfsEnabled) {
        CmdGetMaterialState();
        ColorBoxSetEnabled(0);
    } else if (CountCfsBoxes() != 0) {
        SetRackEmpty(1);
        ColorBoxSetEnabled(1);
    }
}

CfsSlot *GetRackSlot(void)
{
    return &rackSlot;
}

void SetRackEmpty(bool empty)
{
    rackSlot.loaded = !empty;
    ColorBoxDrawSlot(&rackSlot);
}

static void InitRackSlot(void)
{
    rackSlot.color = NO_COLOR;
    rackSlot.percent = 100;
    rackSlot.editState = 2;
    rackSlot.minTemp = 190;
    rackSlot.maxTemp = 230;
    rackSlot.pressure = 0.04f;
    rackSlot.state = 1;
    rackSlot.loaded = 0;
    rackSlot.brand[0] = '\0';
    rackSlot.type[0] = '\0';
    rackSlot.name[0] = '\0';
    rackSlot.maxChamberTemp = 40;
}

CfsBox *GetCfsBox(unsigned char index)
{
    if (index > 3)
        return NULL;
    return &cfsBoxes[index];
}

CfsBox *GetFirstCfsBox(void)
{
    CfsBox *box = NULL;
    for (int i = 0; i < 4; i++) {
        if (cfsBoxes[i].present) {
            box = &cfsBoxes[i];
            break;
        }
    }
    return box;
}

CfsSlot *GetCfsSlot(unsigned char position)
{
    unsigned char box = 0;
    unsigned char slot = 0;
    if (position >= 16)
        return NULL;
    box = position / 4;
    slot = position % 4;
    return &cfsBoxes[box].slots[slot];
}

int CountCfsBoxes(void)
{
    unsigned char i = 0;
    unsigned char count = 0;
    while (i < 4) {
        if (cfsBoxes[i].present)
            count++;
        i++;
    }
    return count;
}

unsigned char CfsPosition(unsigned char box, unsigned char slot)
{
    if (box == 0 || box > 4)
        return 255;
    if (slot > 3)
        return 255;
    return (box - 1) * 4 + slot % 4;
}

int GetFirstCfsBoxIndex(void)
{
    int index = 0;
    for (unsigned char i = 0; i < 4; i++) {
        if (cfsBoxes[i].present) {
            index = i;
            break;
        }
    }
    return (signed char)index;
}

bool HasCfsBox(unsigned char index)
{
    if (index > 3)
        return false;
    if (cfsBoxes[index].present != 0)
        return true;
    return false;
}

bool IsCfsPosition(unsigned char position)
{
    return position <= 15;
}

unsigned char CountCfsSlots(void)
{
    unsigned char boxes = CountCfsBoxes();
    return boxes * 4;
}

void SetSlotMark(lv_obj_t *mark, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.mark = mark;
}

void SetSlotTypeLabel(lv_obj_t *label, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.typeLabel = label;
}

void SetSlotColorBar(lv_obj_t *bar, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.colorBar = bar;
}

bool IsCfsSlotLoaded(void)
{
    unsigned char i = 0;
    unsigned char j = 0;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++) {
            if (cfsBoxes[i].slots[j].loaded != 0)
                return true;
        }
    }
    return false;
}

void SetSlotColorBorder(lv_obj_t *border, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.colorBorder = border;
}

void SetSlotTicks(lv_obj_t *top, lv_obj_t *bottom, lv_obj_t *left, lv_obj_t *right, unsigned char slot)
{
    unsigned char i = 0;
    CfsSlot *item = NULL;
    for (i = 0; i < 4; i++) {
        item = &cfsBoxes[i].slots[slot];
        item->objects.ticks[0] = top;
        item->objects.ticks[1] = bottom;
        item->objects.ticks[2] = left;
        item->objects.ticks[3] = right;
    }
}

void SetSlotRing(lv_obj_t *ring, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.ring = ring;
}

void SetSlotDisc(lv_obj_t *disc, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.disc = disc;
}

void SetSlotButton(lv_obj_t *button, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.button = button;
}

void SetSlotStateIcon(lv_obj_t *icon, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.stateIcon = icon;
}

void SetSlotNumberLabel(lv_obj_t *label, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.numberLabel = label;
}

void SetSlotNumberBox(lv_obj_t *box, unsigned char slot)
{
    unsigned char i = 0;
    for (i = 0; i < 4; i++)
        cfsBoxes[i].slots[slot].objects.numberBox = box;
}

void SetSlotNothing(int unused, unsigned char slot)
{
    LV_UNUSED(unused);
    LV_UNUSED(slot);
}

unsigned int GetPaletteColor(unsigned char index)
{
    int count = 24;
    if (index >= count)
        return NO_COLOR;
    return palette[index];
}

int FindPaletteColor(unsigned int color)
{
    int i = 0;
    int count = 24;
    for (i = 0; i < count; i++) {
        if (color == palette[i])
            break;
    }
    return i;
}

int GetPaletteSize(void)
{
    return 24;
}

lv_color_t ContrastColor(unsigned int color)
{
    unsigned int contrast = ContrastRgb(color & 0xFFFFFF);
    return lv_color_hex(contrast);
}

unsigned int ContrastRgb(unsigned int color)
{
    unsigned int contrast = 0xFFFFFF;
    if (ColorDistance(0xFFFFFF, color) < ColorDistance(0, color))
        contrast = 0;
    else
        contrast = 0xFFFFFF;
    return contrast;
}

bool IsColorDark(unsigned int color)
{
    bool dark = false;
    if (ColorDistance(0xFFFFFF, color) < ColorDistance(0, color))
        dark = true;
    return dark;
}

static void InitCfsBox(CfsBox *box, unsigned char index)
{
    unsigned char i = 0;
    if (box == NULL)
        return;
    for (; i < 4; i++)
        InitCfsSlot(&box->slots[i]);
    box->present = box->connected = 0;
    box->humidity = 0;
    box->number = index + 1;
}

void ClearCfsBox(unsigned char box)
{
    if (box == 0 || box > 4)
        return;
    InitCfsBox(&cfsBoxes[box - 1], box - 1);
}

static void InitCfsBoxes(void)
{
    bzero(cfsBoxes, sizeof(cfsBoxes));
    for (unsigned char i = 0; i < 4; i++)
        InitCfsBox(&cfsBoxes[i], i);
}

void ClearCfsBoxes(void)
{
    for (unsigned char i = 0; i < 4; i++)
        InitCfsBox(&cfsBoxes[i], i);
}

void ForgetCfsBoxes(void)
{
    for (unsigned char i = 0; i < 4; i++)
        cfsBoxes[i].present = cfsBoxes[i].connected = 0;
}

void ClearCfsSlotsInPrint(void)
{
    for (unsigned char i = 0; i < 4; i++) {
        for (unsigned char j = 0; j < 4; j++)
            cfsBoxes[i].slots[j].inPrint = 0;
    }
}

void ClearRackInPrint(void)
{
    CfsSlot *slot = GetRackSlot();
    slot->inPrint = 0;
}

void SetRackInPrint(void)
{
    CfsSlot *slot = GetRackSlot();
    slot->inPrint = 1;
}

void SetCfsBoxMaterUsingInPrint(void)
{
    int count = GetAutoRefillCount();
    RefillItem *items = GetAutoRefillItems();
    if (count <= 0 || items == NULL)
        return;
    int i = 0;
    char name[8] = {0};
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_common.c:588", "setCfsBoxMaterUsingInPrint print ");
    for (i = 0; i < 4; i++) {
        if (!cfsBoxes[i].present)
            continue;
        for (int j = 0; j < 4; j++) {
            if (!cfsBoxes[i].slots[j].inPrint)
                continue;
            int position = CfsPosition(cfsBoxes[i].number, j);
            for (int k = 0; k < count; k++) {
                if (items[k].positions == NULL)
                    continue;
                int size = items[k].positions[0];
                bool found = false;
                for (int m = 1; m <= size; m++) {
                    if (position == items[k].positions[m]) {
                        found = true;
                        break;
                    }
                }
                if (!found)
                    continue;
                for (int m = 1; m <= size; m++) {
                    CfsSlot *slot = GetCfsSlot(items[k].positions[m]);
                    strncpy(name, CfsSlotName(items[k].positions[m]), sizeof(name) - 1);
                    if (slot != NULL)
                        slot->inPrint = 1;
                }
            }
        }
    }
}

static void SplitColor(unsigned int color, Rgb *rgb)
{
    rgb->red = color >> 16;
    rgb->green = color >> 8;
    rgb->blue = color;
}

static double ColorDistance(unsigned int first, unsigned int second)
{
    Rgb a;
    SplitColor(first, &a);
    Rgb b;
    SplitColor(second, &b);
    int mean = (a.red + b.red) / 2;
    int red = a.red - b.red;
    int green = a.green - b.green;
    int blue = a.blue - b.blue;
    return sqrt(((512 + mean) * red * red >> 8) + 4 * green * green + ((767 - mean) * blue * blue >> 8));
}

void SetCfsMatched(int position, int matched)
{
    int box = position < 16 ? position / 4 : 0;
    int slot = position % 4;
    cfsBoxes[box].slots[slot].matched = matched;
}

void ClearCfsMatched(void)
{
    int i = 0;
    int j = 0;
    for (i = 0; i < 4; i++) {
        for (j = 0; j < 4; j++)
            cfsBoxes[i].slots[j].matched = 0;
    }
}

int FindNearestPaletteColor(int color)
{
    int i = 0;
    int nearest = 255;
    double distance = 0;
    double least = 0xFFFFFFF;
    for (i = 0; i < 24; i++) {
        distance = ColorDistance(color, GetPaletteColor(i));
        if (distance < least) {
            least = distance;
            nearest = i;
        }
    }
    return nearest;
}

int GetCfsSlotColor(unsigned char position)
{
    unsigned char box = position / 4;
    if (box > 3)
        return 0;
    unsigned char slot = position % 4;
    return cfsBoxes[box].slots[slot].color;
}

void InitCfsSlot(CfsSlot *slot)
{
    if (slot == NULL)
        return;
    slot->editState = 2;
    slot->percent = 100;
    slot->pressure = 0.04f;
    slot->minTemp = 190;
    slot->maxTemp = 230;
    slot->state = 1;
    slot->color = NO_COLOR;
    memset(slot->brand, 0, 104);
    memset(slot->type, 0, 32);
    memset(slot->name, 0, 104);
    slot->maxChamberTemp = 40;
    slot->inPrint = 0;
}

const char *GetCfsSlotType(unsigned char position)
{
    unsigned char box = position / 4;
    if (box > 3)
        return "";
    unsigned char slot = position % 4;
    return cfsBoxes[box].slots[slot].type;
}

int GetCfsSlotChamberTemp(unsigned char position)
{
    unsigned char box = position / 4;
    if (box > 3)
        return 40;
    unsigned char slot = position % 4;
    return cfsBoxes[box].slots[slot].maxChamberTemp;
}

const char *CfsSlotShortName(unsigned char position)
{
    const char *letters[4] = {"A", "B", "C", "D"};
    bzero(shortName, sizeof(shortName));
    CfsBox *box = GetCfsBox(position / 4);
    if (box == NULL || box->number > 4)
        return "--";
    snprintf(shortName, sizeof(shortName), "%d%s", box->number, letters[position % 4]);
    return shortName;
}

const char *CfsSlotName(unsigned char position)
{
    const char *letters[4] = {"A", "B", "C", "D"};
    bzero(slotName, sizeof(slotName));
    CfsBox *box = GetCfsBox(position / 4);
    if (box == NULL || box->number > 4)
        return slotName;
    snprintf(slotName, sizeof(slotName), "T%d%s", box->number, letters[position % 4]);
    return slotName;
}

const char *CfsPositionName(unsigned char position)
{
    const char *letters[4] = {"A", "B", "C", "D"};
    bzero(positionName, sizeof(positionName));
    if (position >= 16)
        return positionName;
    snprintf(positionName, sizeof(positionName), "T%d%s", position / 4 + 1, letters[position % 4]);
    return positionName;
}

unsigned char FindCfsBox(unsigned char number)
{
    unsigned char i = 0;
    CfsBox *box = NULL;
    for (i = 0; i < 4; i++) {
        box = GetCfsBox(i);
        if (box != NULL && number == box->number)
            break;
    }
    return i < 4 ? i : 255;
}

int FindCfsPosition(const char *name)
{
    const char *names[24] = {"T1A", "T1B", "T1C", "T1D", "T2A", "T2B", "T2C", "T2D",
                             "T3A", "T3B", "T3C", "T3D", "T4A", "T4B", "T4C", "T4D"};
    unsigned char i = 0;
    unsigned char box = 0;
    unsigned char count = 16;
    if (name == NULL)
        return 255;
    for (i = 0; i < count; i++) {
        if (strcmp(name, names[i]) == 0) {
            box = FindCfsBox(i / 4 + 1);
            if (box == 255)
                return 255;
            return (unsigned char)(box * 4 + i % 4);
        }
    }
    return 255;
}

static int HexDigitBase(char digit)
{
    int base;
    if (digit >= '0' && digit <= '9')
        base = '0';
    else if (digit >= 'a' && digit <= 'f')
        base = 'a' - 10;
    else if (digit >= 'A' && digit <= 'F')
        base = 'A' - 10;
    else
        return -1;
    return base;
}

int HexToInt(const char *text)
{
    int i = 0;
    int number = 0;
    const char *digits = text;
    int length = strlen(digits);
    for (i = 0; i < length; i++)
        number = number * 16 + (digits[i] - HexDigitBase(digits[i]));
    return number;
}

unsigned short TextToUshort(char *text)
{
    char *number = text;
    if (number != NULL) {
        char *point = strchr(number, '.');
        if (point != NULL)
            *point = '\0';
        return atoi(number);
    }
}

float TextToFloat(const char *text)
{
    const char *number = text;
    if (number != NULL)
        return atof(number);
}

void FitLabelFont(lv_obj_t *label, unsigned short height, const lv_font_t *large, const lv_font_t *small, int unused)
{
    LV_UNUSED(unused);
    if (label == NULL || height == 0 || small == NULL || large == NULL)
        return;
    lv_obj_set_style_text_font(label, large, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_update_layout(label);
    lv_coord_t needed = lv_obj_get_height(label);
    if (needed > height)
        lv_obj_set_style_text_font(label, small, LV_PART_MAIN | LV_STATE_DEFAULT);
}

void SetObjRect(lv_obj_t *obj, int x, int y, int width, int height)
{
    if (obj == NULL)
        return;
    lv_obj_set_x(obj, x);
    lv_obj_set_y(obj, y);
    lv_obj_set_width(obj, width);
    lv_obj_set_height(obj, height);
}

void SetObjBackground(lv_obj_t *obj, lv_style_selector_t selector, lv_color_t color, unsigned char opa, int border)
{
    if (obj == NULL)
        return;
    lv_obj_set_style_bg_color(obj, color, selector);
    lv_obj_set_style_bg_opa(obj, opa, selector);
    lv_obj_set_style_border_width(obj, border, selector);
}

lv_obj_t *CreateBox(lv_obj_t *parent, int x, int y, int width, int height, lv_color_t color, unsigned char opa,
                    int border)
{
    if (parent == NULL)
        return NULL;
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL)
        return NULL;
    SetObjRect(panel, x, y, width, height);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    SetObjBackground(panel, LV_PART_MAIN | LV_STATE_DEFAULT, color, opa, border);
    lv_obj_set_style_border_color(panel, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    return panel;
}

lv_obj_t *CreateCheckbox(lv_obj_t *parent, lv_coord_t x, lv_coord_t y, const char *text)
{
    if (parent == NULL)
        return NULL;
    lv_obj_t *checkbox = lv_checkbox_create(parent);
    if (checkbox == NULL)
        return NULL;
    lv_obj_set_pos(checkbox, x, y);
    lv_obj_add_flag(checkbox, LV_OBJ_FLAG_EVENT_BUBBLE);
    lv_obj_set_style_radius(checkbox, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_checkbox_set_text(checkbox, text);
    lv_obj_set_style_text_font(checkbox, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_CHECKED);
    lv_obj_set_style_border_width(checkbox, 2, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x9B9FA5), LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(checkbox, lv_color_hex(0x2D2E31), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(checkbox, 0, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(checkbox, 0, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_img_src(checkbox, NULL, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_pad_column(checkbox, 20, LV_PART_MAIN | LV_STATE_DEFAULT);
    return checkbox;
}

lv_obj_t *CreateLabel(lv_obj_t *parent, const char *text, int x, int y, int width, int height, const lv_font_t *font,
                      lv_style_selector_t selector)
{
    if (parent == NULL || font == NULL)
        return NULL;
    lv_obj_t *label = lv_label_create(parent);
    if (label == NULL)
        return NULL;
    lv_obj_set_width(label, width);
    lv_obj_set_height(label, height);
    lv_label_set_text(label, text);
    lv_obj_align(label, LV_ALIGN_DEFAULT, x, y);
    lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), selector);
    lv_obj_set_style_text_opa(label, 255, selector);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, selector);
    lv_obj_set_style_text_font(label, font, selector);
    return label;
}

lv_obj_t *CreateImage(lv_obj_t *parent, const void *source, int x, int y, int width, int height, unsigned char align)
{
    if (parent == NULL || source == NULL)
        return NULL;
    lv_obj_t *image = lv_img_create(parent);
    if (image == NULL)
        return NULL;
    lv_img_set_src(image, source);
    lv_obj_set_width(image, width);
    lv_obj_set_height(image, height);
    lv_obj_add_flag(image, LV_OBJ_FLAG_ADV_HITTEST);
    lv_obj_clear_flag(image, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_align_to(image, parent, align, x, y);
    return image;
}

lv_obj_t *CreatePanel(lv_obj_t *parent, int x, int y, int width, int height, lv_style_selector_t selector,
                      lv_color_t color, unsigned char opa, int border)
{
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL)
        return NULL;
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    SetObjRect(panel, x, y, width, height);
    SetObjBackground(panel, selector, color, opa, border);
    lv_obj_set_style_pad_all(panel, 0, selector);
    return panel;
}

lv_obj_t *CreateButton(lv_obj_t *parent, int x, int y, int width, int height, lv_style_selector_t selector,
                       lv_color_t color, unsigned char opa, int border)
{
    lv_obj_t *button = lv_btn_create(parent);
    if (button == NULL)
        return NULL;
    SetObjRect(button, x, y, width, height);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 0, selector);
    SetObjBackground(button, selector, color, opa, border);
    lv_obj_set_style_border_color(button, lv_color_hex(0xEBECED), selector);
    lv_obj_set_style_shadow_width(button, 0, selector);
    lv_obj_set_style_shadow_spread(button, 0, selector);
    lv_obj_set_style_pad_all(button, 0, selector);
    return button;
}

lv_obj_t *CreateTextButton(lv_obj_t *parent, int x, int y, int width, int height, lv_style_selector_t selector,
                           lv_color_t color, unsigned char opa, int border, const char *text, lv_event_cb_t pressed,
                           void *data)
{
    lv_obj_t *button = lv_btn_create(parent);
    if (button == NULL)
        return NULL;
    SetObjRect(button, x, y, width, height);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(button, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, opa, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(button, border, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_border_color(button, lv_color_hex(0x83868B), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_width(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_shadow_spread(button, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(button, 111, LV_PART_MAIN | LV_STATE_DISABLED);
    lv_obj_t *label = CreateLabel(button, text, 0, 2, LV_SIZE_CONTENT, height, lv_font25.font, selector);
    if (label != NULL) {
        lv_obj_set_style_align(label, LV_ALIGN_TOP_MID, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_add_event_cb(button, pressed, LV_EVENT_CLICKED, data);
        lv_obj_update_layout(label);
        unsigned short needed;
        needed = lv_obj_get_width(label);
        if (needed > width - 10) {
            lv_obj_set_width(button, needed + 10);
            lv_obj_update_layout(button);
        }
    }
    return button;
}

lv_obj_t *CreateRoundButton(lv_obj_t *parent, int x, int y, lv_style_selector_t selector, lv_color_t color,
                            unsigned char opa, int radius, const char *text, lv_event_cb_t pressed)
{
    int width = radius * 2;
    int height = radius * 2;
    lv_obj_t *button = lv_obj_create(parent);
    if (button == NULL)
        return NULL;
    SetObjRect(button, x, y, width, height);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(button, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(button, radius, selector);
    lv_obj_set_style_bg_color(button, color, selector);
    lv_obj_set_style_bg_opa(button, opa, selector);
    lv_obj_set_style_shadow_width(button, 0, selector);
    lv_obj_set_style_shadow_spread(button, 0, selector);
    lv_obj_set_style_border_width(button, 2, selector);
    lv_obj_set_style_border_color(button, lv_color_hex(0xFFFFFF), selector);
    lv_obj_set_style_pad_all(button, 0, selector);
    lv_obj_add_event_cb(button, pressed, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = lv_label_create(button);
    if (label != NULL) {
        lv_obj_set_width(label, LV_SIZE_CONTENT);
        lv_obj_set_height(label, LV_SIZE_CONTENT);
        lv_obj_set_align(label, LV_ALIGN_CENTER);
        lv_label_set_text(label, text);
        lv_obj_set_style_text_font(label, lv_font22.font, selector);
        lv_obj_set_style_text_color(label, lv_color_hex(0xFFFFFF), selector);
    }
    return button;
}

lv_obj_t *CreateHiddenDisc(lv_obj_t *parent)
{
    if (parent == NULL)
        return NULL;
    lv_obj_t *panel = lv_obj_create(parent);
    if (panel == NULL)
        return NULL;
    lv_obj_set_style_radius(panel, 32767, LV_PART_INDICATOR | LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(panel, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(panel, lv_color_hex(0x2D2E31), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_HIDDEN);
    return panel;
}

lv_obj_t *CreateLine(lv_obj_t *parent, int width, const lv_point_t *points, unsigned short count, lv_color_t color)
{
    if (points == NULL)
        return NULL;
    lv_obj_t *line = lv_line_create(parent);
    if (line == NULL)
        return NULL;
    lv_obj_set_style_pad_all(line, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_line_set_points(line, points, count);
    lv_obj_set_style_line_width(line, width, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_line_color(line, color, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_line_rounded(line, 1, LV_PART_MAIN | LV_STATE_DEFAULT);
    return line;
}

static int ui_event_questionButton(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED && target->parent->parent != NULL)
        lv_obj_del(target->parent->parent);
}

lv_obj_t *ShowQuestion(const char *text, const char *leftText, const char *rightText, lv_event_cb_t left,
                       lv_event_cb_t right)
{
    lv_obj_t *back = lv_obj_create(lv_layer_top());
    if (back == NULL)
        return NULL;
    lv_obj_set_style_pad_all(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_clear_flag(back, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_pos(back, 0, 0);
    lv_obj_set_size(back, 800, 480);
    lv_obj_set_style_border_width(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(back, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *panel = CreatePanel(back, 0, 0, 418, 300, LV_PART_MAIN | LV_STATE_DEFAULT, lv_color_hex(0x29292C), 255,
                                  0);
    if (panel != NULL) {
        lv_obj_set_align(panel, LV_ALIGN_CENTER);
        lv_obj_t *label = CreateLabel(panel, text, 34, 34, 360, 152, lv_font25.font, LV_PART_MAIN | LV_STATE_DEFAULT);
        if (label != NULL)
            lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_t *leftButton = CreateButton(panel, 28, 225, 146, 60, LV_PART_MAIN | LV_STATE_DEFAULT,
                                            lv_color_hex(0x4A4E57), 255, 0);
        if (leftButton != NULL) {
            lv_obj_set_style_radius(leftButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
            if (left != NULL)
                lv_obj_add_event_cb(leftButton, left, LV_EVENT_CLICKED, NULL);
            else
                lv_obj_add_event_cb(leftButton, (void *)ui_event_questionButton, LV_EVENT_CLICKED, NULL);
            lv_obj_t *leftLabel = CreateLabel(leftButton, leftText, 0, 0, 146, 60, lv_font25.font,
                                              LV_PART_MAIN | LV_STATE_DEFAULT);
            if (leftLabel != NULL) {
                lv_obj_set_height(leftLabel, LV_SIZE_CONTENT);
                lv_obj_set_align(leftLabel, LV_ALIGN_CENTER);
            }
        }
        lv_obj_t *rightButton = CreateButton(panel, 224, 225, 146, 60, LV_PART_MAIN | LV_STATE_DEFAULT,
                                             lv_color_hex(0x17CC5F), 255, 0);
        if (leftButton != NULL) {
            lv_obj_set_style_radius(rightButton, 6, LV_PART_MAIN | LV_STATE_DEFAULT);
            if (right != NULL)
                lv_obj_add_event_cb(rightButton, right, LV_EVENT_CLICKED, NULL);
            else
                lv_obj_add_event_cb(rightButton, (void *)ui_event_questionButton, LV_EVENT_CLICKED, NULL);
            lv_obj_t *rightLabel = CreateLabel(rightButton, rightText, 0, 0, 146, 60, lv_font25.font,
                                               LV_PART_MAIN | LV_STATE_DEFAULT);
            if (rightLabel != NULL) {
                lv_obj_set_height(rightLabel, LV_SIZE_CONTENT);
                lv_obj_set_align(rightLabel, LV_ALIGN_CENTER);
            }
        }
    }
    return panel;
}

int ui_event_CloseCfsDialog(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_obj_t *target = lv_event_get_target(e);
    if (code == LV_EVENT_CLICKED && target->parent != NULL) {
        ColorBoxForgetHumidity();
        ColorBoxForgetHubs();
        lv_obj_del(target->parent);
        void *userData = lv_event_get_user_data(e);
        if (userData != NULL && *(unsigned char *)userData != 0)
            ChangePage(PAGE_MANUAL_DRY_SETTING);
    }
}

signed char FindBoxText(const char *text)
{
    int index = -1;
    if (text == NULL)
        return index;
    int count = 4;
    for (int i = 0; i < count; i++) {
        if (strcmp(boxTexts[i], text) == 0)
            index = i;
    }
    return index;
}

const char *GetBoxText(signed char index)
{
    int count = 4;
    if (index < 0 || index >= count)
        return NULL;
    return boxTexts[index];
}

const char *GetCfsBoxVersion(signed char number)
{
    if (number <= 0 || number > 4)
        return "";
    const char *version = "";
    for (int i = 0; i < 4; i++) {
        if (!cfsBoxes[i].present)
            continue;
        if (cfsBoxes[i].number == number) {
            version = cfsBoxes[i].version;
            break;
        }
    }
    return version;
}

unsigned char GetCfsBoxMask(void)
{
    unsigned char mask = 0;
    for (int i = 0; i < 4; i++) {
        if (!cfsBoxes[i].present)
            continue;
        signed char box = cfsBoxes[i].number - 1;
        if (box < 0 || box > 3)
            continue;
        mask |= 1 << box;
    }
    return mask;
}

void DeleteObj(lv_obj_t **obj)
{
    if (obj != NULL && *obj != NULL) {
        lv_obj_del(*obj);
        *obj = NULL;
    }
}

void ReadMaterialDatabase(const char *name, CfsSlot *slot)
{
    int unused1 __attribute__((unused)) = 0;
    int i = 0;
    int count = 0;
    int unused2 __attribute__((unused)) = 0;
    if (name == NULL || slot == NULL || *name == '\0') {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1271", "  path = %s, name = %s,uiMater = %p\n",
                 FileManagerGetMaterialDatabasePath(), name, slot);
        return;
    }
    json_object *root = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (root == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1280", "infoObj = %p\n", root);
        return;
    }
    json_object *result = json_object_object_get(root, "result");
    if (result == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1288", "resultObj = %p\n", result);
        json_object_put(root);
        return;
    }
    json_object *countItem = json_object_object_get(result, "count");
    if (countItem == NULL || !json_object_is_type(countItem, json_type_int)) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1297", "countObj = %p\n", countItem);
        json_object_put(root);
        return;
    }
    count = json_object_get_int(countItem);
    json_object *list = json_object_object_get(result, "list");
    if (list == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1307", "listObj = %p\n", list);
        json_object_put(root);
        return;
    }
    for (i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        if (item == NULL)
            continue;
        json_object *kvParam = json_object_object_get(item, "kvParam");
        if (kvParam != NULL) {
            json_object *pressure = json_object_object_get(kvParam, "pressure_advance");
            slot->pressure = TextToFloat(json_object_get_string(pressure));
        }
        json_object *base = json_object_object_get(item, "base");
        if (base == NULL)
            continue;
        json_object *itemName = json_object_object_get(base, "name");
        if (itemName == NULL || !json_object_is_type(itemName, json_type_string))
            continue;
        if (strcmp(json_object_get_string(itemName), name) == 0) {
            json_object *minTemp = json_object_object_get(base, "minTemp");
            if (minTemp != NULL)
                slot->minTemp = json_object_get_int(minTemp);
            json_object *maxTemp = json_object_object_get(base, "maxTemp");
            if (maxTemp != NULL)
                slot->maxTemp = json_object_get_int(maxTemp);
            json_object *maxChamberTemp = json_object_object_get(base, "maxChamberTemp");
            if (maxChamberTemp != NULL)
                slot->maxChamberTemp = json_object_get_int(maxChamberTemp);
            else
                slot->maxChamberTemp = 40;
            json_object *id = json_object_object_get(base, "id");
            if (id != NULL)
                strncpy(slot->filamentId, json_object_get_string(id), sizeof(slot->filamentId) - 1);
            json_object *diameter = json_object_object_get(base, "diameter");
            if (diameter != NULL)
                slot->diameter = TextToFloat(json_object_get_string(diameter));
            break;
        }
    }
    json_object_put(root);
}

int ColorDataInit(void)
{
    ReadMaterials();
    InitRackSlot();
    InitCfsBoxes();
    return 0;
}

int SendCfsSlot(CfsSlot *slot)
{
    char text[1024] = {0};
    const char *letters[4] = {"A", "B", "C", "D"};
    json_object *message = json_object_new_object();
    json_object *material = json_object_new_object();
    if (slot == NULL || material == NULL || message == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1409", "mInfo= %p,mJson= %p,mbox = %p", slot,
                 material, message);
        return -1;
    }
    if (strlen(slot->brand) == 0)
        text[0] = '\0';
    else
        snprintf(text, sizeof(text), "#%07x", slot->color);
    json_object_object_add(material, "color", json_object_new_string(text));
    if (strlen(slot->brand) == 0) {
        text[0] = '\0';
    } else if (strlen(slot->filamentId) < 6) {
        memset(text, 0, sizeof(text));
        int zeros = 6 - strlen(slot->filamentId);
        for (int i = 0; i < zeros; i++)
            snprintf(text + strlen(text), sizeof(text) - strlen(text), "%d", 0);
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s", slot->filamentId);
    } else {
        snprintf(text, sizeof(text), "%s", slot->filamentId);
    }
    json_object_object_add(material, "filamentId", json_object_new_string(text));
    snprintf(text, sizeof(text), "%g", slot->diameter);
    json_object_object_add(material, "diameter", json_object_new_string(text));
    json_object_object_add(material, "minTemp", json_object_new_int(slot->minTemp));
    json_object_object_add(material, "maxTemp", json_object_new_int(slot->maxTemp));
    json_object_object_add(material, "maxChamberTemp", json_object_new_int(slot->maxChamberTemp));
    snprintf(text, sizeof(text), "%g", slot->pressure);
    json_object_object_add(material, "pressure", json_object_new_string(text));
    snprintf(text, sizeof(text), "%d", slot->maxVSpeed);
    json_object_object_add(material, "maxVSpeed", json_object_new_string(text));
    json_object_object_add(material, "name", json_object_new_string(slot->name));
    json_object_object_add(material, "materialType", json_object_new_string(slot->type));
    json_object_object_add(material, "brand", json_object_new_string(slot->brand));
    if (slot->isRack) {
        json_object_object_add(message, "rackMaterial", material);
    } else {
        CfsBox *box = GetCfsBox(slot->position / 4);
        if (box == NULL) {
            logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1460", "get %d box info in UI, failed",
                     slot->position / 4);
            return -1;
        }
        char boxId[6] = {0};
        snprintf(boxId, sizeof(boxId), "T%d", box->number);
        json_object_object_add(material, "boxID", json_object_new_string(boxId));
        json_object_object_add(material, "materialId", json_object_new_string(letters[slot->position % 4]));
        json_object_object_add(message, "Material", material);
    }
    const char *json = json_object_to_json_string_ext(message, JSON_C_TO_STRING_NOSLASHESCAPE);
    snprintf(text, sizeof(text), "e%s", json);
    json_object_put(message);
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_common.c:1473", "send modify material data");
    SetPrinterItem(UI_SET_DEVICE_STATE_PUSH, strlen(text), text);
    return 0;
}

int ParseCfsSlot(json_object *json, CfsSlot *slot, unsigned char official)
{
    const char *colorText = NULL;
    if (json == NULL || slot == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1491", "mJson= %p,mInfo= %p", json, slot);
        return -1;
    }
    json_object *filamentId = json_object_object_get(json, "filamentId");
    if (filamentId != NULL)
        strncpy(slot->filamentId, json_object_get_string(filamentId), sizeof(slot->filamentId) - 1);
    json_object *minTemp = json_object_object_get(json, "minTemp");
    if (minTemp != NULL)
        slot->minTemp = json_object_get_int(minTemp);
    json_object *maxTemp = json_object_object_get(json, "maxTemp");
    if (maxTemp != NULL)
        slot->maxTemp = json_object_get_int(maxTemp);
    json_object *maxChamberTemp = json_object_object_get(json, "maxChamberTemp");
    if (maxChamberTemp != NULL)
        slot->maxChamberTemp = json_object_get_int(maxChamberTemp);
    else
        slot->maxChamberTemp = 40;
    json_object *pressure = json_object_object_get(json, "pressure");
    if (pressure != NULL)
        slot->pressure = TextToFloat(json_object_get_string(pressure));
    json_object *name = json_object_object_get(json, "name");
    if (name != NULL)
        strncpy(slot->name, json_object_get_string(name), sizeof(slot->name) - 1);
    json_object *type = json_object_object_get(json, "materialType");
    if (type != NULL)
        strncpy(slot->type, json_object_get_string(type), sizeof(slot->type) - 1);
    json_object *brand = json_object_object_get(json, "brand");
    if (brand != NULL)
        strncpy(slot->brand, json_object_get_string(brand), sizeof(slot->brand) - 1);
    json_object *diameter = json_object_object_get(json, "diameter");
    if (diameter != NULL)
        slot->diameter = TextToFloat(json_object_get_string(diameter));
    json_object *maxVSpeed = json_object_object_get(json, "maxVSpeed");
    if (maxVSpeed != NULL)
        slot->maxVSpeed = TextToUshort((char *)json_object_get_string(maxVSpeed));
    json_object *color = json_object_object_get(json, "color");
    if (color != NULL) {
        colorText = json_object_get_string(color);
        if (colorText != NULL)
            slot->color = HexToInt(colorText + 1) & 0x1FFFFFF;
    }
    if (official) {
        if (strlen(slot->brand) == 0 || strlen(slot->type) == 0 || strlen(slot->name) == 0) {
            slot->state = 1;
            slot->percent = 100;
            slot->editState = 2;
            slot->color = NO_COLOR;
        } else {
            slot->state = 2;
            slot->percent = 100;
            slot->editState = 1;
        }
    } else {
        json_object *rfid = json_object_object_get(json, "rfid");
        json_object *editStatus = json_object_object_get(json, "editStatus");
        if (rfid != NULL && editStatus != NULL) {
            int tag = json_object_get_int(rfid);
            int edited = json_object_get_int(editStatus);
            if (tag > 1) {
                slot->official = 1;
                slot->editState = 1;
                slot->state = 1;
                slot->percent = 100;
            } else {
                slot->official = 0;
                if (edited != 1) {
                    edited = 2;
                    slot->color = NO_COLOR;
                }
                slot->editState = edited;
                slot->state = 1;
                slot->percent = 100;
                if (strlen(slot->brand) == 0 || strlen(slot->type) == 0 || strlen(slot->name) == 0) {
                    slot->editState = 2;
                    slot->color = NO_COLOR;
                }
            }
        } else if (strlen(slot->brand) == 0 || strlen(slot->type) == 0 || strlen(slot->name) == 0) {
            slot->state = 1;
            slot->percent = 100;
            slot->editState = 2;
            slot->color = NO_COLOR;
        } else {
            slot->state = 1;
            slot->percent = 100;
            slot->editState = 1;
        }
    }
    return 0;
}

short ParseMaterialChange(const char *json)
{
    int position = 255;
    int box = 0;
    CfsSlot *slot = NULL;
    char letter = 0;
    if (json == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1627", "buff= %p", json);
        return -1;
    }
    json_object *root = json_tokener_parse(json);
    if (root == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1634", "mbox= %p", root);
        return -1;
    }
    json_object *rackMaterial = json_object_object_get(root, "rackMaterial");
    if (rackMaterial != NULL) {
        ParseCfsSlot(rackMaterial, &rackSlot, 0);
        ColorBoxDrawSlot(&rackSlot);
    }
    json_object *material = json_object_object_get(root, "Material");
    if (material != NULL) {
        json_object *boxId = json_object_object_get(material, "boxID");
        json_object *materialId = json_object_object_get(material, "materialId");
        if (boxId != NULL && materialId != NULL) {
            strncpy(&letter, json_object_get_string(materialId), 1);
            char text[6] = {0};
            if (strlen(json_object_get_string(boxId)) != 2)
                RETURN_NOTHING;
            memcpy(text, json_object_get_string(boxId), json_object_get_string_len(boxId));
            box = atoi(text + 1);
            position = (box - 1) * 4 + (letter - 'A');
        }
        slot = GetCfsSlot(position);
        if (slot != NULL)
            ParseCfsSlot(material, slot, 1);
        ColorBoxDrawBox(slot->position / 4);
    }
    return 0;
}

void SendRefreshRfidCmd(int box, int slot)
{
    const char *letters[4] = {"A", "B", "C", "D"};
    char text[8] = {0};
    snprintf(text, sizeof(text), "%d%s", box, letters[slot % 4]);
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_common.c:1682", "send_refresh_rfid_cmd");
    SetPrinterItem(UI_SET_REFRESH_RFID, strlen(text), text);
}

void SendRefresh1ERfidCmd(void)
{
    char text[8] = {0};
    snprintf(text, sizeof(text), "1E");
    SetPrinterItem(UI_SET_REFRESH_RFID, strlen(text), text);
}

int GetMaterNameOptionsFromFile(const char *brand, const char *type, char *options, int size)
{
    int unused1 __attribute__((unused)) = 0;
    int unused2 __attribute__((unused)) = 0;
    if (brand == NULL || type == NULL || options == NULL || size == 0) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1720",
                 " getMaterTypeOptionsFromFile: brand = %p,type = %p,name = %p,size = %d", brand, type, options, size);
        return -1;
    }
    bzero(options, size);
    if (access(FileManagerGetMaterialOptionPath(), F_OK) != 0)
        WriteMaterialOptions();
    json_object *root = json_object_from_file(FileManagerGetMaterialOptionPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        json_object *types = json_object_object_get(root, brand);
        if (types != NULL && json_object_is_type(types, json_type_object)) {
            json_object *names = json_object_object_get(types, type);
            if (names != NULL)
                snprintf(options, size - 1, "%s", json_object_get_string(names));
        }
        json_object_put(root);
    }
    return 0;
}

int GetMaterTypeOptionsFromFile(const char *brand, char *options, int size)
{
    int unused1 __attribute__((unused)) = 0;
    int unused2 __attribute__((unused)) = 0;
    int used = 0;
    if (brand == NULL || options == NULL || size == 0) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1764",
                 " getMaterTypeOptionsFromFile: brand = %p,type = %p,size = %d", brand, options, size);
        return -1;
    }
    bzero(options, size);
    if (access(FileManagerGetMaterialOptionPath(), F_OK) != 0)
        WriteMaterialOptions();
    json_object *root = json_object_from_file(FileManagerGetMaterialOptionPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        json_object *types = json_object_object_get(root, brand);
        if (types != NULL && types != NULL && json_object_is_type(types, json_type_object)) {
            json_object_object_foreach(types, type, names)
            {
                used = strlen(options);
                if (used > size)
                    break;
                if (used)
                    snprintf(options + used, size - 1 - used, "\n%s", type);
                else
                    snprintf(options + used, size - 1 - used, "%s", type);
            }
        }
        json_object_put(root);
    }
    return 0;
}

int GetBrandOptionsFromFile(char *options, int size)
{
    int unused1 __attribute__((unused)) = 0;
    int unused2 __attribute__((unused)) = 0;
    int used = 0;
    if (options == NULL || size == 0) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1820",
                 " getBrandOptionsFromFile: brand = %p,size = %d", options, size);
        return -1;
    }
    bzero(options, size);
    if (access(FileManagerGetMaterialOptionPath(), F_OK) != 0)
        WriteMaterialOptions();
    json_object *root = json_object_from_file(FileManagerGetMaterialOptionPath());
    if (root != NULL && json_object_is_type(root, json_type_object)) {
        json_object_object_foreach(root, brand, types)
        {
            used = strlen(options);
            if (used > size)
                break;
            if (used)
                snprintf(options + used, size - 1 - used, "\n%s", brand);
            else
                snprintf(options + used, size - 1 - used, "%s", brand);
        }
        json_object_put(root);
    }
    return 0;
}

void WriteMaterialOptions(void)
{
    int unused1 __attribute__((unused)) = 0;
    int i = 0;
    int count = 0;
    json_object *brands = NULL;
    char text[1024] = {0};
    json_object *root = NULL;
    root = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (root == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1862", "root= %p\n", root);
        return;
    }
    json_object *result = json_object_object_get(root, "result");
    if (result == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1870", "resultObj = %p\n", result);
        json_object_put(root);
        return;
    }
    json_object *countItem = json_object_object_get(result, "count");
    if (countItem == NULL || !json_object_is_type(countItem, json_type_int)) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1879", "countObj = %p\n", countItem);
        json_object_put(root);
        return;
    }
    count = json_object_get_int(countItem);
    json_object *list = json_object_object_get(result, "list");
    if (list == NULL) {
        json_object_put(root);
        return;
    }
    brands = json_object_new_object();
    if (brands == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:1898", "optionsObj = %p\n", brands);
        json_object_put(root);
        return;
    }
    for (i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        if (item == NULL)
            continue;
        json_object *base = json_object_object_get(item, "base");
        if (base == NULL)
            continue;
        json_object *brand = json_object_object_get(base, "brand");
        json_object *type = json_object_object_get(base, "meterialType");
        json_object *name = json_object_object_get(base, "name");
        if (brand != NULL && type != NULL && name != NULL) {
            json_object *types = json_object_object_get(brands, json_object_get_string(brand));
            if (types != NULL) {
                json_object *names = json_object_object_get(types, json_object_get_string(type));
                if (names != NULL) {
                    char *found = strstr(json_object_get_string(names), json_object_get_string(name));
                    if (found == NULL) {
                        memset(text, 0, sizeof(text));
                        snprintf(text, sizeof(text), "%s\n%s", json_object_get_string(names),
                                 json_object_get_string(name));
                        json_object_object_add(types, json_object_get_string(type), json_object_new_string(text));
                    } else {
                        int length = strlen(json_object_get_string(name));
                        if (found[length] != '\0' && found[length] != '\n') {
                            snprintf(text, sizeof(text), "%s\n%s", json_object_get_string(names),
                                     json_object_get_string(name));
                            json_object_object_add(types, json_object_get_string(type), json_object_new_string(text));
                        }
                    }
                } else {
                    json_object_object_add(types, json_object_get_string(type),
                                           json_object_new_string(json_object_get_string(name)));
                }
            } else {
                json_object *newTypes = json_object_new_object();
                json_object_object_add(newTypes, json_object_get_string(type),
                                       json_object_new_string(json_object_get_string(name)));
                json_object_object_add(brands, json_object_get_string(brand), newTypes);
            }
        }
    }
    json_object_to_file_ext(FileManagerGetMaterialOptionPath(), brands, JSON_C_TO_STRING_PRETTY);
    json_object_put(brands);
    json_object_put(root);
}

int ParseFileColors(json_object *json)
{
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_common.c:1978", "mJson= %p", json);
    if (json == NULL)
        return -1;
    json_object *materialColors = json_object_object_get(json, "materialColors");
    json_object *material = json_object_object_get(json, "material");
    json_object *materialIds = json_object_object_get(json, "materialIds");
    json_object *filamentWeight = json_object_object_get(json, "filamentWeight");
    json_object *match = json_object_object_get(json, "match");
    if (materialColors == NULL || material == NULL || materialIds == NULL || match == NULL || filamentWeight == NULL) {
        logcImpl(2, "k1_horizontal_ui/ui_screen_multi_color_common.c:1987",
                 "Abnormality in obtaining consumables information\n");
        return -2;
    }
    char colors[json_object_get_string_len(materialColors) + 1];
    char types[json_object_get_string_len(material) + 1];
    char ids[json_object_get_string_len(materialIds) + 1];
    char weights[json_object_get_string_len(filamentWeight) + 1];
    char matches[json_object_get_string_len(match) + 1];
    memset(colors, 0, sizeof(colors));
    memset(types, 0, sizeof(types));
    memset(ids, 0, sizeof(ids));
    memset(weights, 0, sizeof(weights));
    memset(matches, 0, sizeof(matches));
    strcpy(colors, json_object_get_string(materialColors));
    strcpy(types, json_object_get_string(material));
    strcpy(ids, json_object_get_string(materialIds));
    strcpy(weights, json_object_get_string(filamentWeight));
    strcpy(matches, json_object_get_string(match));
    SetGcodeColors(colors, ids, types, weights, matches);
    return 0;
}

static void WriteMaterialDryInfo(void)
{
    int unused1 __attribute__((unused)) = 0;
    int i = 0;
    int count = 0;
    json_object *types = NULL;
    char text[1024] __attribute__((unused)) = {0};
    json_object *root = NULL;
    root = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (root == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:2030", "root= %p\n", root);
        return;
    }
    json_object *result = json_object_object_get(root, "result");
    if (result == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:2038", "resultObj = %p\n", result);
        json_object_put(root);
        return;
    }
    json_object *countItem = json_object_object_get(result, "count");
    if (countItem == NULL || !json_object_is_type(countItem, json_type_int)) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:2047", "countObj = %p\n", countItem);
        json_object_put(root);
        return;
    }
    count = json_object_get_int(countItem);
    json_object *list = json_object_object_get(result, "list");
    if (list == NULL) {
        json_object_put(root);
        return;
    }
    types = json_object_new_object();
    if (types == NULL) {
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:2066", "optionsObj = %p\n", types);
        json_object_put(root);
        return;
    }
    for (i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        if (item == NULL)
            continue;
        json_object *base = json_object_object_get(item, "base");
        if (base == NULL)
            continue;
        json_object *brand __attribute__((unused)) = json_object_object_get(base, "brand");
        json_object *type = json_object_object_get(base, "meterialType");
        json_object *name = json_object_object_get(base, "name");
        json_object *temp = json_object_object_get(base, "dryingTemp");
        json_object *minTemp = json_object_object_get(base, "dryingTempLow");
        json_object *maxTemp = json_object_object_get(base, "dryingTempHigh");
        json_object *time = json_object_object_get(base, "dryingTime");
        json_object *minTime = json_object_object_get(base, "dryingMinTime");
        json_object *maxTime = json_object_object_get(base, "dryingMaxTime");
        if (type != NULL) {
            json_object *known = json_object_object_get(types, json_object_get_string(type));
            if (known == NULL) {
                json_object *info = json_object_new_object();
                int degrees = 0;
                if (temp != NULL)
                    degrees = json_object_get_int(temp);
                if (degrees <= 0)
                    degrees = 50;
                json_object_object_add(info, "dryingTemp", json_object_new_int(degrees));
                degrees = 0;
                if (minTemp != NULL)
                    degrees = json_object_get_int(minTemp);
                if (degrees <= 0)
                    degrees = 45;
                json_object_object_add(info, "dryingMinTemp", json_object_new_int(degrees));
                degrees = 0;
                if (maxTemp != NULL)
                    degrees = json_object_get_int(maxTemp);
                if (degrees <= 0)
                    degrees = 85;
                json_object_object_add(info, "dryingMaxTemp", json_object_new_int(degrees));
                int hours = 0;
                if (time != NULL)
                    hours = json_object_get_int(time);
                if (hours <= 0)
                    hours = 12;
                json_object_object_add(info, "dryingTime", json_object_new_int(hours));
                hours = 0;
                if (minTime != NULL)
                    hours = json_object_get_int(minTime);
                if (hours <= 0)
                    hours = 1;
                json_object_object_add(info, "dryingMinTime", json_object_new_int(hours));
                hours = 0;
                if (maxTime != NULL)
                    hours = json_object_get_int(maxTime);
                if (hours <= 0)
                    hours = 24;
                json_object_object_add(info, "dryingMaxTime", json_object_new_int(hours));
                json_object_object_add(info, json_object_get_string(type),
                                       json_object_new_string(json_object_get_string(name)));
                json_object_object_add(types, json_object_get_string(type), info);
            }
        }
    }
    json_object_to_file_ext(FileManagerGetMaterialDryInfoPath(), types, JSON_C_TO_STRING_PRETTY);
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_common.c:2147", "update materrial dry infos finsh");
    json_object_put(types);
    json_object_put(root);
}

void MakeMaterialDryInfo(void)
{
    if (access(FileManagerGetMaterialDryInfoPath(), F_OK) != 0)
        WriteMaterialDryInfo();
}

void ShowCfsDrying(void)
{
    bool drying = false;
    for (int i = 0; i < 4; i++) {
        if (!cfsBoxes[i].present || cfsBoxes[0].isPro != 1)
            continue;
        if (cfsBoxes[i].autoDryA) {
            drying = true;
            break;
        }
        if (cfsBoxes[i].autoDryB) {
            drying = true;
            break;
        }
    }
    PrintHomeShowDrying(drying);
}

void ShowCfsVersions(void)
{
    for (int i = 0; i < 4; i++) {
        if (!cfsBoxes[i].present)
            continue;
        int box = cfsBoxes[i].number - 1;
        UpdateversionShowUsbBoxVersion(box, cfsBoxes[i].version);
        UpdateversionShowOnlineBoxVersion(box, cfsBoxes[i].version);
    }
}

const char *GetMaterialType(const char *id)
{
    const char *type = "--";
    if (materialCount == 0 || materials == NULL || id == NULL)
        return type;
    for (int i = 0; (unsigned int)i < materialCount; i++) {
        if (strcmp(materials[i].id, id) == 0) {
            type = materials[i].type;
            break;
        }
    }
    return type;
}

int GetMaterialChamberTemp(const char *id)
{
    unsigned short temp = 40;
    if (materialCount == 0 || materials == NULL || id == NULL)
        return temp;
    for (int i = 0; (unsigned int)i < materialCount; i++) {
        if (strcmp(materials[i].id, id) == 0) {
            temp = materials[i].maxChamberTemp;
            break;
        }
    }
    return temp;
}

static void FreeMaterials(void)
{
    if (materials != NULL)
        free(materials);
    materials = NULL;
    materialCount = 0;
}

static void SetMaterials(MaterialChamber *list, unsigned int count)
{
    FreeMaterials();
    materials = list;
    materialCount = count;
}

static void ReadMaterials(void)
{
    int count = 0;
    json_object *root = NULL;
    root = json_object_from_file(FileManagerGetMaterialDatabasePath());
    if (root == NULL) {
        SetMaterials(NULL, 0);
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:2274", "root= %p\n", root);
        return;
    }
    json_object *result = json_object_object_get(root, "result");
    if (result == NULL) {
        SetMaterials(NULL, 0);
        logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:2283", "resultObj = %p\n", result);
        json_object_put(root);
        return;
    }
    json_object *list = json_object_object_get(result, "list");
    if (list == NULL) {
        SetMaterials(NULL, 0);
        json_object_put(root);
        return;
    }
    MaterialChamber *chambers = NULL;
    count = json_object_array_length(list);
    if (count > 0) {
        chambers = malloc(count * sizeof(MaterialChamber));
        if (chambers == NULL) {
            logcImpl(3, "k1_horizontal_ui/ui_screen_multi_color_common.c:2304", "malloc base mater arr failed\n");
            SetMaterials(NULL, 0);
            json_object_put(root);
            return;
        }
    }
    memset(chambers, 0, count * sizeof(MaterialChamber));
    for (int i = 0; i < count; i++) {
        json_object *item = json_object_array_get_idx(list, i);
        if (item == NULL)
            continue;
        json_object *base = json_object_object_get(item, "base");
        if (base == NULL)
            continue;
        json_object *type = json_object_object_get(base, "meterialType");
        json_object *id = json_object_object_get(base, "id");
        json_object *maxChamberTemp = json_object_object_get(base, "maxChamberTemp");
        if (id != NULL && type != NULL) {
            strncpy(chambers[i].id, json_object_get_string(id), sizeof(chambers[i].id) - 1);
            strncpy(chambers[i].type, json_object_get_string(type), sizeof(chambers[i].type) - 1);
        }
        if (maxChamberTemp != NULL)
            chambers[i].maxChamberTemp = json_object_get_int(maxChamberTemp);
        else
            chambers[i].maxChamberTemp = 40;
    }
    SetMaterials(chambers, count);
    logcImpl(1, "k1_horizontal_ui/ui_screen_multi_color_common.c:2347", "update materrial options finsh");
    json_object_put(root);
}

bool IsDrying(unsigned char mode, unsigned char percent)
{
    bool drying = false;
    if (mode != 0 && mode <= 4 && mode != 2 && percent <= 100)
        drying = true;
    return drying;
}

bool IsDryingOrAuto(unsigned char mode, unsigned char percent)
{
    bool drying = false;
    if (mode != 0 && mode <= 4) {
        if (mode == 2)
            drying = true;
        else if (percent <= 100)
            drying = true;
    }
    return drying;
}
