/* Usage records of the filament boxes (CFS): key557 a box comes or goes, key558 loading, key559 filament used, key560
 * filament running out, key561 to key563 drying. Keeps its own copy of each box and slot, so that a record is written
 * once per change. Names are ours where no log text gives them. GPLv3. */
#include "DataTrackingCfs.h"

#include <ctype.h>
#include <json-c/json.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "DataTrackingKeys.h"
#include "DataTrackingUtils.h"
#include "MaterialDetect.h"
#include "SaveFile.h"
#include "ShareState.h"
#include "logc.h"
#include "multiColor.h"

#define BOXES 4
#define SLOTS 4

typedef struct CfsBox {
    char sn[64];
    char uuid[48];
    char fallbackSn[80]; /* "<dn>_T1" for a box that names neither */
    char version[32];
    char state[12];
    char type[32];
    char lastStatus[16]; /* the last key557 */
    uint64_t lastStatusMs;
    bool wasConnected;
} CfsBox;

typedef struct SlotRemain {
    int percent;
    int tenthsUsed;   /* key559 is written once per tenth of a spool */
    int lowThreshold; /* key560 is written at 75, 50, 25 and 0 % */
    bool known;
} SlotRemain;

typedef struct DrySession {
    bool active;
    TrackingDryMode mode;
    TrackingDryPhase phase;
    uint64_t start;
    uint64_t lastReport;
    int firstHumidity;
    int humidity;
    int temp;
    double tempSum;
    int tempCount;
    float maxTemp;
    int pauses;
    uint64_t pausedMs;
    uint64_t pauseStart;
    bool paused;
    int progress;
    int boxMode;
    int targetTemp;
    int targetHumidity;
    int totalMin;
} DrySession;

static CfsBox boxes[BOXES];
static SlotRemain remains[BOXES * SLOTS];
static BoxMaterial slots[BOXES][SLOTS];
static char pendingAction[16]; /* what key558 will report once it has ended */
static char pendingSlot[16];
static char lastSlot[16];
static bool feedFailed;
static DrySession drySessions[BOXES][2];
static TrackingDryMode dryModes[BOXES][2];
static bool dryModeKnown[BOXES][2];
static char lastPrintId[128];
static uint64_t lastPrintEnd;

static const struct {
    const char *name;
    unsigned char red;
    unsigned char green;
    unsigned char blue;
} colors[] = {
    {"WHITE", 0xff, 0xff, 0xff},  {"BLACK", 0x00, 0x00, 0x00},  {"RED", 0xe6, 0x00, 0x12},
    {"BLUE", 0x00, 0x66, 0xcc},   {"GREEN", 0x00, 0xaa, 0x00},  {"YELLOW", 0xff, 0xff, 0x00},
    {"ORANGE", 0xff, 0x66, 0x00}, {"PURPLE", 0x99, 0x33, 0xcc}, {"PINK", 0xff, 0x69, 0xb4},
    {"GRAY", 0x80, 0x80, 0x80},   {"BROWN", 0x8b, 0x45, 0x13},  {"CYAN", 0x00, 0xff, 0xff},
    {"TEAL", 0x00, 0x80, 0x80},   {"GOLD", 0xff, 0xd7, 0x00},   {"SILVER", 0xc0, 0xc0, 0xc0},
    {"BEIGE", 0xf5, 0xf5, 0xdc},  {"MAROON", 0x80, 0x00, 0x00}, {"LIME", 0x00, 0xff, 0x00},
};

static bool HasFilament(const BoxMaterial *material);

static int ReadPercent(const char *text)
{
    if (text == NULL || *text == '\0')
        return -1;
    return atoi(text);
}

static int QuarterAbove(int percent)
{
    if (percent <= 0)
        return 0;
    if (percent <= 25)
        return 25;
    if (percent <= 50)
        return 50;
    if (percent <= 75)
        return 75;
    return 100;
}

static bool ReadColor(const char *text, unsigned char *red, unsigned char *green, unsigned char *blue)
{
    if (text == NULL || *text == '\0' || red == NULL || green == NULL || blue == NULL)
        return false;
    const char *at = text;
    if (*at == '#')
        at++;
    char digits[16] = {0};
    size_t count = 0;
    while (at[count] != '\0' && isxdigit((unsigned char)at[count]) && count < sizeof(digits) - 1) {
        digits[count] = tolower((unsigned char)at[count]);
        count++;
    }
    if (count < 6)
        return false;
    unsigned int rgb = strtoul(digits, NULL, 16);
    rgb &= 0xffffff;
    *red = rgb >> 16;
    *green = rgb >> 8;
    *blue = rgb;
    return true;
}

static const char *ColorName(const char *color, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return "UNKNOWN";
    *out = '\0';
    if (color != NULL && *color != '\0' && *color != '#') {
        size_t length = strlen(color);
        bool letters = length > 2;
        for (size_t i = 0; letters && color[i] != '\0'; i++) {
            if (!isalpha((unsigned char)color[i]))
                letters = false;
        }
        if (letters) {
            for (size_t i = 0; color[i] != '\0' && i + 1 < size; i++)
                out[i] = toupper((unsigned char)color[i]);
            out[length < size ? length : size - 1] = '\0';
            return out;
        }
    }
    unsigned char red = 0;
    unsigned char green = 0;
    unsigned char blue = 0;
    if (!ReadColor(color, &red, &green, &blue)) {
        snprintf(out, size, "UNKNOWN");
        return out;
    }
    int nearest = INT_MAX;
    const char *name = "UNKNOWN";
    for (size_t i = 0; i < sizeof(colors) / sizeof(colors[0]); i++) {
        int dr = red - colors[i].red;
        int dg = green - colors[i].green;
        int db = blue - colors[i].blue;
        int distance = dr * dr + dg * dg + db * db;
        if (distance < nearest) {
            nearest = distance;
            name = colors[i].name;
        }
    }
    snprintf(out, size, "%s", name);
    return out;
}

static const char *ColorCode(const char *color, char *out, size_t size)
{
    if (out == NULL || size < 8)
        return "#000000";
    unsigned char red = 0;
    unsigned char green = 0;
    unsigned char blue = 0;
    if (!ReadColor(color, &red, &green, &blue)) {
        snprintf(out, size, "#000000");
        return out;
    }
    snprintf(out, size, "#%02x%02x%02x", red, green, blue);
    return out;
}

static const char *TypeName(const char *type, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return "cfs";
    *out = '\0';
    if (type == NULL || *type == '\0' || strcmp(type, "None") == 0 || strcmp(type, "-1") == 0) {
        snprintf(out, size, "%s", "cfs");
        return out;
    }
    if (strcasecmp(type, "CFS-Pro") == 0 || strcasecmp(type, "CFS Pro") == 0) {
        snprintf(out, size, "%s", "cfs_pro");
        return out;
    }
    if (strcasecmp(type, "CFS-C") == 0 || strcasecmp(type, "CFS C") == 0) {
        snprintf(out, size, "%s", "cfs_c");
        return out;
    }
    if (strcasecmp(type, "CFS-lite") == 0 || strcasecmp(type, "CFS lite") == 0) {
        snprintf(out, size, "%s", "cfs_lite");
        return out;
    }
    if (strcasecmp(type, "CFS-mini") == 0 || strcasecmp(type, "CFS mini") == 0) {
        snprintf(out, size, "%s", "cfs_mini");
        return out;
    }
    if (strcasecmp(type, "CFS-Nano") == 0 || strcasecmp(type, "CFS Nano") == 0) {
        snprintf(out, size, "%s", "cfs_nano");
        return out;
    }
    if (strcasecmp(type, "CFS") == 0) {
        snprintf(out, size, "%s", "cfs");
        return out;
    }
    snprintf(out, size, "%s", type);
    for (size_t i = 0; out[i] != '\0'; i++) {
        if (out[i] == ' ')
            out[i] = '_';
        else
            out[i] = tolower((unsigned char)out[i]);
    }
    return out;
}

static bool IsSn(const char *text)
{
    if (text == NULL || *text == '\0' || strcmp(text, "-1") == 0 || strcasecmp(text, "None") == 0)
        return false;
    bool good = false;
    for (const char *at = text; *at != '\0'; at++) {
        if (*at == 0xff || *at == '?')
            continue;
        if (isalnum((unsigned char)*at) || *at == '-' || *at == '_') {
            good = true;
            break;
        }
        if (*at >= ' ' && *at <= '~') {
            good = true;
            break;
        }
    }
    return good;
}

static bool IsUuid(const char *text)
{
    if (text == NULL || *text == '\0' || strcasecmp(text, "None") == 0)
        return false;
    if (strncmp(text, "uuid_", 5) == 0 && text[5] != '\0')
        return true;
    return IsSn(text);
}

static void SetFallbackSn(unsigned char index, CfsBox *box)
{
    if (box == NULL || index == 0 || index > BOXES)
        return;
    if (IsSn(box->sn) || IsUuid(box->uuid)) {
        box->fallbackSn[0] = '\0';
        return;
    }
    const char *dn = SaveFileGetSystemConfig().dn;
    if (dn != NULL && *dn != '\0')
        snprintf(box->fallbackSn, sizeof(box->fallbackSn), "%s_T%u", dn, index);
    else
        snprintf(box->fallbackSn, sizeof(box->fallbackSn), "cfs_box_T%u", index);
}

static void UuidText(struct json_object *uuid, char *out, size_t size)
{
    if (out == NULL || size == 0)
        return;
    *out = '\0';
    if (uuid == NULL || !json_object_is_type(uuid, json_type_array))
        return;
    size_t length = snprintf(out, size, "uuid_");
    int count = json_object_array_length(uuid);
    for (int i = 0; i < count; i++) {
        struct json_object *item = json_object_array_get_idx(uuid, i);
        if (item == NULL || !json_object_is_type(item, json_type_int))
            continue;
        if (length + 2 >= size)
            break;
        int written = snprintf(out + length, size - length, "%02X", (unsigned char)json_object_get_int(item));
        if (written <= 0)
            break;
        length += written;
    }
    if (length <= strlen("uuid_"))
        *out = '\0';
}

static const char *StatusName(TrackingConnection status)
{
    switch (status) {
    case TRACKING_CONNECTION_CONNECTING:
        return "connecting";
    case TRACKING_CONNECTION_SUCCESS:
        return "success";
    case TRACKING_CONNECTION_FAILED:
        return "failed";
    case TRACKING_CONNECTION_REMOVED:
        return "removed";
    default:
        return NULL;
    }
}

static const char *BoxType(unsigned char index)
{
    if (index == 0 || index > BOXES)
        return "cfs";
    if (boxes[index - 1].type[0] != '\0')
        return boxes[index - 1].type;
    return "cfs";
}

static void UpdateBox(unsigned char index, const char *sn, const char *version, const char *state, const char *type,
                      const char *uuid)
{
    if (index == 0 || index > BOXES)
        return;
    CfsBox *box = &boxes[index - 1];
    if (IsSn(sn))
        snprintf(box->sn, sizeof(box->sn), "%s", sn);
    if (IsUuid(uuid))
        snprintf(box->uuid, sizeof(box->uuid), "%s", uuid);
    else if (uuid != NULL && (*uuid == '\0' || strcasecmp(uuid, "None") == 0))
        box->uuid[0] = '\0';
    if (version != NULL && *version != '\0' && strcmp(version, "-1") != 0)
        snprintf(box->version, sizeof(box->version), "%s", version);
    if (state != NULL && *state != '\0')
        snprintf(box->state, sizeof(box->state), "%s", state);
    if (type != NULL && *type != '\0')
        TypeName(type, box->type, sizeof(box->type));
    SetFallbackSn(index, box);
}

static CfsBox *BoxAt(unsigned char index)
{
    if (index == 0 || index > BOXES)
        return NULL;
    return &boxes[index - 1];
}

static const char *BoxId(const CfsBox *box)
{
    if (box == NULL)
        return NULL;
    if (IsSn(box->sn))
        return box->sn;
    if (IsUuid(box->uuid))
        return box->uuid;
    if (box->fallbackSn[0] != '\0')
        return box->fallbackSn;
    return NULL;
}

const char *DataTrackingCfsBoxSn(unsigned char box)
{
    return BoxId(BoxAt(box));
}

static bool IsRepeated(const CfsBox *box, const char *status)
{
    if (box == NULL || status == NULL || *status == '\0')
        return false;
    uint64_t now = DataTrackingNowMs();
    if (box->lastStatus[0] != '\0' && strcmp(box->lastStatus, status) == 0 && now >= box->lastStatusMs &&
        now - box->lastStatusMs < 1000)
        return true;
    return false;
}

static void KeepStatus(CfsBox *box, const char *status)
{
    if (box == NULL || status == NULL)
        return;
    snprintf(box->lastStatus, sizeof(box->lastStatus), "%s", status);
    box->lastStatusMs = DataTrackingNowMs();
}

static int ChannelOf(unsigned char box, int slot)
{
    return (box - 1) * SLOTS + slot + 1;
}

/* Every spool counts as one of a kilogram. */
static float SpoolWeight(void)
{
    return 1000.0f;
}

static float WeightOf(int percent)
{
    if (percent < 0)
        percent = 0;
    if (percent > 100)
        percent = 100;
    return SpoolWeight() * (float)percent / 100.0f;
}

static const char *IdentifiedBy(unsigned int rfid, unsigned int editStatus)
{
    if (rfid == 2)
        return "rfid";
    if (rfid == 1 && editStatus == 1)
        return "manual";
    return "manual";
}

static TrackingResult ResultOfProgress(int progress)
{
    return progress != 100 ? TRACKING_RESULT_FAILED : TRACKING_RESULT_SUCCESS;
}

/* "T1A" to "T4D" */
static int ReadSlotName(const char *name, unsigned char *box, int *slot)
{
    if (name == NULL || box == NULL || slot == NULL || *name == '\0')
        return -1;
    const char *at = name;
    if (*at == 'T' || *at == 't')
        at++;
    if (*at < '1' || *at > '4')
        return -1;
    *box = *at - '0';
    at++;
    if (*at < 'A' || *at > 'D')
        return -1;
    *slot = *at - 'A';
    return 0;
}

static BoxMaterial *SlotAt(unsigned char box, int slot)
{
    if (box == 0 || box > BOXES || slot < 0 || slot > SLOTS - 1)
        return NULL;
    return &slots[box - 1][slot];
}

static void PublishSlot(unsigned char box, int slot, const BoxMaterial *material)
{
    if (material == NULL)
        return;
    UpdataPara para = ShareStateGetUpdataPara();
    BoxMaterial *shared = &para.materialBox[box - 1].material[slot];
    if (memcmp(shared, material, sizeof(*shared)) == 0 && strcmp(para.materialBox[box - 1].state, "connect") == 0)
        return;
    *shared = *material;
    if (strcmp(para.materialBox[box - 1].state, "connect") != 0)
        snprintf(para.materialBox[box - 1].state, sizeof(para.materialBox[0].state), "connect");
    para.materialBox[box - 1].boxId = box;
    ShareStateSetUpdataPara(para);
}

static void ReportFeed(unsigned char index, int slot, const char *action, TrackingResult result,
                       const BoxMaterial *material, TrackingResult feedStatus, int64_t completed)
{
    CfsBox *box = BoxAt(index);
    const char *id = BoxId(box);
    if (id == NULL) {
        logcImpl(2, "Control/DataTrackingCFS.c:497",
                 "DataTrackingCFS key558 skip invalid sn/uuid box=%u slot=%d action=%s", index, slot,
                 action != NULL ? action : "");
        return;
    }
    if (box->fallbackSn[0] != '\0' && id == box->fallbackSn)
        logcImpl(1, "Control/DataTrackingCFS.c:503", "DataTrackingCFS key558 use fallback sn=%s box=%u action=%s", id,
                 index, action != NULL ? action : "");
    const char *ids[] = {id};
    const char *types[] = {BoxType(index)};
    const char *type = material != NULL && material->materialType[0] != '\0' ? material->materialType : "unknown";
    const char *color = material != NULL && material->color[0] != '\0' ? material->color : "#000000";
    char code[32];
    const char *colorCode = ColorCode(color, code, sizeof(code));
    const char *method = IdentifiedBy(material != NULL ? material->rfidFlag : 1,
                                      material != NULL ? material->editStatus : 2);
    DataTrackingKey558(ids, 1, types, 1, ChannelOf(index, slot), action, result, type, colorCode, method, feedStatus,
                       completed);
}

static void ReportUsed(unsigned char index, int slot, const char *trigger, const char *printId,
                       const BoxMaterial *material, int percent)
{
    CfsBox *box = BoxAt(index);
    const char *id = BoxId(box);
    if (id == NULL || material == NULL) {
        logcImpl(2, "Control/DataTrackingCFS.c:537", "DataTrackingCFS key559 skip: no sn/uuid box=%u slot=%d remain=%d",
                 index, slot, percent);
        return;
    }
    float full = SpoolWeight();
    float left = WeightOf(percent);
    float used = full - left;
    if (used < 0.0f)
        used = 0.0f;
    const char *ids[] = {id};
    const char *types[] = {BoxType(index)};
    const char *brand = material->brand[0] != '\0' ? material->brand : "unknown";
    const char *name = material->name[0] != '\0' ? material->name : NULL;
    const char *type = material->materialType[0] != '\0' ? material->materialType : "unknown";
    const char *color = material->color[0] != '\0' ? material->color : "#000000";
    char text[32];
    const char *colorName = ColorName(color, text, sizeof(text));
    const char *filamentId = material->filamentId[0] != '\0' ? material->filamentId : "unknown";
    DataTrackingKey559(ids, 1, types, 1, ChannelOf(index, slot), trigger, printId, filamentId, brand, name, type,
                       colorName, left, used, -1.0f, -1, material->rfidFlag == 2);
}

static void ReportLow(unsigned char index, int slot, int threshold, int percent, const BoxMaterial *material,
                      const char *printId)
{
    CfsBox *box = BoxAt(index);
    const char *id = BoxId(box);
    if (id == NULL || material == NULL) {
        logcImpl(2, "Control/DataTrackingCFS.c:582", "DataTrackingCFS key560 skip: no sn/uuid box=%u slot=%d", index,
                 slot);
        return;
    }
    const char *ids[] = {id};
    const char *type = material->materialType[0] != '\0' ? material->materialType : "unknown";
    const char *color = material->color[0] != '\0' ? material->color : "#000000";
    char text[32];
    const char *colorName = ColorName(color, text, sizeof(text));
    DataTrackingKey560(ids, 1, ChannelOf(index, slot), threshold, percent, WeightOf(percent), type, colorName, printId);
}

static void FollowRemain(unsigned char box, int slot, const BoxMaterial *before, const BoxMaterial *after)
{
    static const int lowThresholds[] = {75, 50, 25, 0};
    SlotRemain *remain = &remains[(box - 1) * SLOTS + slot];
    int last = ReadPercent(before != NULL ? before->remainLen : NULL);
    int percent = ReadPercent(after != NULL ? after->remainLen : NULL);
    if (percent < 0)
        return;
    if (!remain->known || remain->percent < 0) {
        remain->percent = percent;
        remain->tenthsUsed = (100 - percent) / 10;
        remain->lowThreshold = QuarterAbove(percent);
        remain->known = true;
        logcImpl(1, "Control/DataTrackingCFS.c:620",
                 "DataTrackingCFS remain cache init box=%u slot=%d pct=%d bucket=%d lowThr=%d", box, slot, percent,
                 remain->tenthsUsed, remain->lowThreshold);
        return;
    }
    if (last < 0)
        last = remain->percent;
    if (percent > last) {
        int quarter = QuarterAbove(percent);
        if (quarter > remain->lowThreshold)
            remain->lowThreshold = quarter;
    }
    int lastTenths = (100 - last) / 10;
    int tenths = (100 - percent) / 10;
    if (tenths > lastTenths && tenths > remain->tenthsUsed) {
        ReportUsed(box, slot, "percentage", NULL, after, percent);
        remain->tenthsUsed = tenths;
    }
    for (size_t i = 0; i < sizeof(lowThresholds) / sizeof(lowThresholds[0]); i++) {
        int threshold = lowThresholds[i];
        if (last > threshold && percent <= threshold && threshold < remain->lowThreshold) {
            ReportLow(box, slot, threshold, percent, after, DataTrackingPrintId());
            remain->lowThreshold = threshold;
        }
    }
    remain->percent = percent;
}

void cfs_box_info_set(unsigned char box, const char *sn, const char *version, const char *type, const char *uuid)
{
    if (box == 0 || box > BOXES)
        return;
    UpdateBox(box, sn, version, NULL, type, uuid);
}

bool DataTrackingCfsIsConnected(void)
{
    for (unsigned char i = 1; i <= BOXES; i++) {
        CfsBox *box = BoxAt(i);
        if (box != NULL && strcmp(box->state, "connect") == 0)
            return true;
    }
    return false;
}

void cfs_box_status_changed(unsigned char index, const char *lastState, const char *state, const char *sn,
                            const char *version, const char *type, const char *uuid)
{
    if (index == 0 || index > BOXES || state == NULL)
        return;
    CfsBox *box = &boxes[index - 1];
    const char *last = lastState != NULL && *lastState != '\0' ? lastState : box->state;
    UpdateBox(index, sn, version, state, type, uuid);
    if (*last != '\0' && strcmp(last, state) == 0)
        return;
    {
        UpdataPara para = ShareStateGetUpdataPara();
        if (strcmp(para.materialBox[index - 1].state, state) != 0) {
            snprintf(para.materialBox[index - 1].state, sizeof(para.materialBox[0].state), "%s", state);
            para.materialBox[index - 1].boxId = index;
            ShareStateSetUpdataPara(para);
        }
    }
    TrackingConnection status;
    int64_t installed = 0;
    int64_t removed = 0;
    if (strcmp(state, "connect") == 0) {
        status = TRACKING_CONNECTION_SUCCESS;
        installed = DataTrackingNowMs();
        box->wasConnected = true;
    } else if (strcmp(state, "disconnect") == 0 || strcmp(state, "None") == 0) {
        status = TRACKING_CONNECTION_REMOVED;
        removed = DataTrackingNowMs();
    } else if (strcmp(state, "connecting") == 0) {
        status = TRACKING_CONNECTION_CONNECTING;
    } else {
        return;
    }
    const char *name = StatusName(status);
    if (name == NULL)
        return;
    if (IsRepeated(box, name)) {
        logcImpl(1, "Control/DataTrackingCFS.c:721", "DataTrackingCFS key557 skip duplicate box=%u status=%s", index,
                 name);
        return;
    }
    const char *id = BoxId(box);
    if (id == NULL) {
        logcImpl(2, "Control/DataTrackingCFS.c:727", "DataTrackingCFS key557 skip invalid sn/uuid box=%u status=%s",
                 index, name);
        return;
    }
    const char *ids[] = {id};
    const char *types[] = {BoxType(index)};
    const char *versions[] = {box->version[0] != '\0' ? box->version : ""};
    DataTrackingKey557(ids, 1, types, 1, versions, 1, NULL, status, 0, installed, removed, index);
    KeepStatus(box, name);
}

void cfs_slot_changed(unsigned char box, int slot, BoxMaterial *before, BoxMaterial *after)
{
    if (box == 0 || box > BOXES || slot < 0 || slot > SLOTS - 1 || after == NULL)
        return;
    int lastRfid = before != NULL ? before->rfidFlag : 0;
    int rfid = after->rfidFlag;
    memcpy(&slots[box - 1][slot], after, sizeof(*after));
    PublishSlot(box, slot, after);
    if (rfid == 2 && lastRfid != 2 && HasFilament(after))
        ReportFeed(box, slot, "auto_feed", TRACKING_RESULT_SUCCESS, after, TRACKING_RESULT_SUCCESS,
                   DataTrackingNowMs());
    FollowRemain(box, slot, before, after);
}

void cfs_slots_report_all(void)
{
    for (unsigned char i = 1; i <= BOXES; i++) {
        CfsBox *box = BoxAt(i);
        if (box == NULL || strcmp(box->state, "connect") != 0)
            continue;
        for (int slot = 0; slot < SLOTS; slot++) {
            BoxMaterial *material = SlotAt(i, slot);
            if (material == NULL || material->materialType[0] == '\0')
                continue;
            SlotRemain *remain = &remains[(i - 1) * SLOTS + slot];
            ReportLow(i, slot, 0, 0, material, DataTrackingPrintId());
            remain->lowThreshold = 0;
            remain->percent = 0;
            remain->tenthsUsed = 10;
        }
    }
}

static PrintInfoText *BoxObject(unsigned char box)
{
    PrintInfo *info = ShareStateGetPrintInfo();
    if (info == NULL)
        return NULL;
    switch (box) {
    case 1:
        return &info->boxObject.unit[0];
    case 2:
        return &info->boxObject.unit[1];
    case 3:
        return &info->boxObject.unit[2];
    case 4:
        return &info->boxObject.unit[3];
    default:
        return NULL;
    }
}

/* What klippy says about the box goes into our copy. */
static void RefreshBox(unsigned char box)
{
    PrintInfoText *object = BoxObject(box);
    if (object == NULL || object->text == NULL || *object->text == '\0')
        return;
    char *text = strdup(object->text);
    if (text == NULL)
        return;
    struct json_object *root = json_tokener_parse(text);
    free(text);
    if (root == NULL)
        return;
    const char *sn = NULL;
    const char *version = NULL;
    const char *state = NULL;
    const char *type = NULL;
    char uuid[48] = {0};
    struct json_object *snObj = json_object_object_get(root, "sn");
    if (snObj != NULL && json_object_is_type(snObj, json_type_string))
        sn = json_object_get_string(snObj);
    struct json_object *versionObj = json_object_object_get(root, "version");
    if (versionObj != NULL && json_object_is_type(versionObj, json_type_string))
        version = json_object_get_string(versionObj);
    struct json_object *stateObj = json_object_object_get(root, "state");
    if (stateObj != NULL && json_object_is_type(stateObj, json_type_string))
        state = json_object_get_string(stateObj);
    struct json_object *typeObj = json_object_object_get(root, "type");
    if (typeObj != NULL && json_object_is_type(typeObj, json_type_string))
        type = json_object_get_string(typeObj);
    struct json_object *uuidObj = json_object_object_get(root, "uuid");
    if (uuidObj != NULL && json_object_is_type(uuidObj, json_type_array))
        UuidText(uuidObj, uuid, sizeof(uuid));
    UpdateBox(box, sn, version, state, type, uuid[0] != '\0' ? uuid : NULL);
    json_object_put(root);
}

static bool HasFilament(const BoxMaterial *material)
{
    if (material == NULL)
        return false;
    if (material->materialType[0] != '\0')
        return true;
    if (material->filamentId[0] != '\0')
        return true;
    if (material->name[0] != '\0')
        return true;
    return false;
}

/* The slot whose filament klippy names for this box, as "T1A". */
static bool LoadedSlot(unsigned char box, char *out, size_t size)
{
    PrintInfoText *object = BoxObject(box);
    if (object == NULL || *object->text == '\0' || out == NULL || size == 0)
        return false;
    struct json_object *root = json_tokener_parse(object->text);
    if (root == NULL)
        return false;
    struct json_object *filament = json_object_object_get(root, "filament");
    const char *slot = filament != NULL && json_object_is_type(filament, json_type_string)
                           ? json_object_get_string(filament)
                           : NULL;
    json_object_put(root);
    if (slot == NULL || *slot == '\0' || strcmp(slot, "None") == 0)
        return false;
    if (slot[1] != '\0' || slot[0] < 'A' || slot[0] > 'D')
        return false;
    snprintf(out, size, "T%u%c", box, slot[0]);
    return true;
}

void DataTrackingCfsActionStart(const char *action, const char *slot)
{
    pendingAction[0] = '\0';
    pendingSlot[0] = '\0';
    feedFailed = false;
    if (action != NULL && *action != '\0')
        snprintf(pendingAction, sizeof(pendingAction), "%s", action);
    if (slot != NULL && *slot != '\0') {
        snprintf(pendingSlot, sizeof(pendingSlot), "%s", slot);
        snprintf(lastSlot, sizeof(lastSlot), "%s", slot);
    }
}

bool DataTrackingCfsActionStartSelected(const char *action)
{
    UpdataPara para = ShareStateGetUpdataPara();
    for (unsigned char i = 1; i <= BOXES; i++) {
        ShareMaterialBox *box = &para.materialBox[i - 1];
        if (strcmp(box->state, "connect") != 0)
            continue;
        for (int slot = 0; slot < SLOTS; slot++) {
            if (box->material[slot].selected != 1)
                continue;
            char name[8] = {0};
            snprintf(name, sizeof(name), "T%d%c", i, slot + 'A');
            DataTrackingCfsActionStart(action, name);
            return true;
        }
    }
    for (unsigned char i = 1; i <= BOXES; i++) {
        ShareMaterialBox *box = &para.materialBox[i - 1];
        if (strcmp(box->state, "connect") != 0)
            continue;
        char name[8] = {0};
        if (LoadedSlot(i, name, sizeof(name))) {
            DataTrackingCfsActionStart(action, name);
            return true;
        }
    }
    if (lastSlot[0] != '\0') {
        DataTrackingCfsActionStart(action, lastSlot);
        return true;
    }
    return false;
}

void DataTrackingCfsMarkFeedFailed(void)
{
    if (pendingAction[0] == '\0' || pendingSlot[0] == '\0')
        return;
    feedFailed = true;
    logcImpl(2, "Control/DataTrackingCFS.c:943", "DataTrackingCFS mark pending %s %s feed failed on fault",
             pendingAction, pendingSlot);
}

static bool RefreshSlot(unsigned char box, int slot)
{
    BoxMaterial material = {0};
    if (!multicolor_get_slot_info(box, slot, (struct BoxSlotInfo *)&material))
        return false;
    if (!HasFilament(&material))
        return false;
    memcpy(&slots[box - 1][slot], &material, sizeof(material));
    PublishSlot(box, slot, &material);
    logcImpl(1, "Control/DataTrackingCFS.c:960", "DataTrackingCFS refresh cache box=%u slot=%d type=%s color=%s", box,
             slot, material.materialType, material.color);
    return true;
}

void DataTrackingCfsActionEnd(int progress)
{
    if (pendingAction[0] == '\0' || pendingSlot[0] == '\0')
        return;
    unsigned char box = 0;
    int slot = 0;
    if (ReadSlotName(pendingSlot, &box, &slot) != 0)
        return;
    BoxMaterial *material = SlotAt(box, slot);
    if (material == NULL || !HasFilament(material))
        RefreshSlot(box, slot);
    material = SlotAt(box, slot);
    TrackingResult feedStatus = ResultOfProgress(progress);
    if (progress == 100 && feedFailed)
        feedStatus = TRACKING_RESULT_FAILED;
    TrackingResult result = feedStatus;
    int64_t now = DataTrackingNowMs();
    ReportFeed(box, slot, pendingAction, result, material, feedStatus, now);
    pendingAction[0] = '\0';
    pendingSlot[0] = '\0';
    feedFailed = false;
}

void DataTrackingCfsPrintEnd(void)
{
    if (!MaterialDetectGetBoxEnable()) {
        logcImpl(2, "Control/DataTrackingCFS.c:995", "DataTrackingCFS OnPrintEnd skip: box not enabled");
        return;
    }
    const char *printId = DataTrackingPrintId();
    uint64_t now = DataTrackingNowMs();
    if (printId != NULL && *printId != '\0' && strcmp(lastPrintId, printId) == 0 && now >= lastPrintEnd &&
        now - lastPrintEnd < 5000) {
        logcImpl(2, "Control/DataTrackingCFS.c:1008", "DataTrackingCFS OnPrintEnd skip duplicate printId=%s", printId);
        return;
    }
    if (printId != NULL)
        snprintf(lastPrintId, sizeof(lastPrintId), "%s", printId);
    lastPrintEnd = now;
    int reported = 0;
    for (unsigned char i = 1; i <= BOXES; i++) {
        CfsBox *box = BoxAt(i);
        if (box == NULL || strcmp(box->state, "connect") != 0)
            continue;
        RefreshBox(i);
        box = BoxAt(i);
        if (BoxId(box) == NULL) {
            logcImpl(2, "Control/DataTrackingCFS.c:1025",
                     "DataTrackingCFS OnPrintEnd box=%u has no sn/uuid after refresh", i);
            continue;
        }
        for (int slot = 0; slot < SLOTS; slot++) {
            BoxMaterial *material = SlotAt(i, slot);
            if (material == NULL)
                continue;
            int percent = ReadPercent(material->remainLen);
            if (percent < 0) {
                logcImpl(1, "Control/DataTrackingCFS.c:1036",
                         "DataTrackingCFS OnPrintEnd skip slot box=%u slot=%d remainLen='%s'", i, slot,
                         material->remainLen);
                continue;
            }
            if (!HasFilament(material)) {
                logcImpl(1, "Control/DataTrackingCFS.c:1040",
                         "DataTrackingCFS OnPrintEnd skip empty slot box=%u slot=%d", i, slot);
                continue;
            }
            ReportUsed(i, slot, "print_end", printId, material, percent);
            reported++;
        }
    }
    logcImpl(1, "Control/DataTrackingCFS.c:1050", "DataTrackingCFS OnPrintEnd done printId=%s reported=%d",
             printId != NULL ? printId : "", reported);
}

static uint64_t DryInterval(void)
{
    return 3600000;
}

static int DryIntervalMin(void)
{
    int minutes = (int)(DryInterval() / 60000);
    if (minutes > 0)
        return minutes;
    return 60;
}

/* A box has two drying cabins: 1 the left one, 2 the right one, 3 both. */
static int CabinIndex(int cabin)
{
    if (cabin == 1)
        return 0;
    if (cabin == 2)
        return 1;
    return -1;
}

static TrackingCompartment CompartmentOf(int cabin)
{
    if (cabin == 1)
        return TRACKING_COMPARTMENT_LEFT;
    if (cabin == 2)
        return TRACKING_COMPARTMENT_RIGHT;
    return TRACKING_COMPARTMENT_BOTH;
}

static bool DryingBox(unsigned char index, const char **id, const char **type)
{
    RefreshBox(index);
    CfsBox *box = BoxAt(index);
    const char *sn = BoxId(box);
    if (sn == NULL) {
        logcImpl(2, "Control/DataTrackingCFS.c:1122", "DataTrackingCFS drying skip: no sn/uuid box=%u", index);
        return false;
    }
    if (id != NULL)
        *id = sn;
    if (type != NULL)
        *type = BoxType(index);
    return true;
}

static TrackingDryMode DryModeOf(int mode, int autoDry, int autoDehumidify)
{
    switch (mode) {
    case 0:
        return TRACKING_DRY_MODE_OFF;
    case 1:
        return TRACKING_DRY_MODE_DEEP_DRY;
    case 2:
        return TRACKING_DRY_MODE_WHILE_PRINTING;
    case 5:
        if (autoDry == 0)
            return TRACKING_DRY_MODE_OFF;
        return TRACKING_DRY_MODE_WHILE_PRINTING;
    case 6:
        if (autoDehumidify == 0)
            return TRACKING_DRY_MODE_OFF;
        return TRACKING_DRY_MODE_AUTO_DEHUMIDIFICATION;
    default:
        return TRACKING_DRY_MODE_DEEP_DRY;
    }
}

static int TargetHumidityOf(TrackingDryMode mode, int humidity)
{
    if (mode != TRACKING_DRY_MODE_WHILE_PRINTING || humidity <= 0)
        return -1;
    return humidity;
}

static void KeepDryMode(unsigned char box, int cabin, TrackingDryMode mode)
{
    if (box == 0 || box > BOXES)
        return;
    bool left = cabin == 1 || cabin == 3;
    bool right = cabin == 2 || cabin == 3;
    if (!left && !right)
        left = right = true;
    if (left) {
        dryModes[box - 1][0] = mode;
        dryModeKnown[box - 1][0] = true;
    }
    if (right) {
        dryModes[box - 1][1] = mode;
        dryModeKnown[box - 1][1] = true;
    }
}

static TrackingDryMode KeptDryMode(unsigned char box, int cabin, TrackingDryMode fallback)
{
    if (box == 0 || box > BOXES || cabin < 0 || cabin > 1)
        return fallback;
    DrySession *session = &drySessions[box - 1][cabin];
    if (session->active)
        return session->mode;
    if (dryModeKnown[box - 1][cabin])
        return dryModes[box - 1][cabin];
    return fallback;
}

static bool IsDrying(const CfsDryReport *report)
{
    if (report == NULL)
        return false;
    if (report->progress >= 100)
        return false;
    if (report->mode != 0)
        return true;
    if (report->leftMin > 0 && report->progress > 0)
        return true;
    if (report->progress > 0 && report->progress < 100)
        return true;
    if (report->fanOn != 0)
        return true;
    return false;
}

static TrackingDryPhase DryPhaseOf(const CfsDryReport *report)
{
    if (!IsDrying(report))
        return TRACKING_DRY_PHASE_IDLE;
    if (report->progress >= 100)
        return TRACKING_DRY_PHASE_IDLE;
    if (report->targetTemp > 0 && report->temp + 3 < report->targetTemp)
        return TRACKING_DRY_PHASE_HEATING;
    if (report->targetTemp > 0 && report->temp > report->targetTemp && report->leftMin <= 0 && report->progress > 0 &&
        report->progress < 100)
        return TRACKING_DRY_PHASE_COOLING;
    if (report->leftMin > 0 || (report->progress > 0 && report->progress < 100))
        return TRACKING_DRY_PHASE_HOLDING;
    return TRACKING_DRY_PHASE_HOLDING;
}

static TrackingResult DryResultOf(int reason, bool stopped)
{
    if (stopped)
        return TRACKING_RESULT_INTERRUPTED;
    if (reason == 0)
        return TRACKING_RESULT_SUCCESS;
    if (reason == 1)
        return TRACKING_RESULT_PARTIAL;
    return TRACKING_RESULT_FAILED;
}

static void ReportDrySet(unsigned char index, TrackingCompartment compartment, TrackingDryMode mode, int targetTemp,
                         int minutes, int targetHumidity, int temp, int humidity)
{
    const char *id = NULL;
    const char *type = NULL;
    if (!DryingBox(index, &id, &type))
        return;
    char idText[96];
    snprintf(idText, sizeof(idText), "%s", id);
    char typeText[32];
    snprintf(typeText, sizeof(typeText), "%s", type != NULL ? type : "cfs");
    const char *ids[] = {idText};
    const char *types[] = {typeText};
    logcImpl(1, "Control/DataTrackingCFS.c:1253", "DataTrackingCFS key561 enter box=%u compartment=%d mode=%d", index,
             (int)compartment, (int)mode);
    DataTrackingKey561(ids, 1, types, 1, compartment, mode, targetTemp > 0 ? targetTemp : 0,
                       TargetHumidityOf(mode, targetHumidity), minutes > 0 ? minutes : 0, "unknown",
                       temp > 0 ? temp : 0, humidity > 0 ? humidity : 0, DataTrackingNowMs());
    logcImpl(1, "Control/DataTrackingCFS.c:1264",
             "DataTrackingCFS key561 box=%u compartment=%d mode=%d temp=%d time=%d hum=%d", index, (int)compartment,
             (int)mode, targetTemp, minutes, targetHumidity);
}

static void ReportDryProgress(unsigned char index, int cabin, const CfsDryReport *report, TrackingDryMode mode,
                              TrackingDryPhase phase)
{
    const char *id = NULL;
    const char *type = NULL;
    if (!DryingBox(index, &id, &type))
        return;
    DrySession *session = &drySessions[index - 1][cabin];
    int elapsed = 0;
    if (session->start != 0) {
        elapsed = (int)((DataTrackingNowMs() - session->start) / 60000);
        if (elapsed < 0)
            elapsed = 0;
    }
    if (report->totalMin > 0 && report->leftMin >= 0) {
        int done = report->totalMin - report->leftMin;
        if (done > elapsed)
            elapsed = done;
    }
    int left = report->leftMin > 0 ? report->leftMin : -1;
    bool heating = report->fanOn != 0 || (report->targetTemp > 0 && report->temp + 2 < report->targetTemp);
    TrackingCompartment compartment = cabin == 0 ? TRACKING_COMPARTMENT_LEFT : TRACKING_COMPARTMENT_RIGHT;
    char idText[96];
    snprintf(idText, sizeof(idText), "%s", id);
    char typeText[32];
    snprintf(typeText, sizeof(typeText), "%s", type != NULL ? type : "cfs");
    const char *ids[] = {idText};
    const char *types[] = {typeText};
    logcImpl(1, "Control/DataTrackingCFS.c:1301", "DataTrackingCFS key562 enter box=%u cabin=%d phase=%d", index, cabin,
             phase);
    DataTrackingKey562(ids, 1, types, 1, compartment, mode, phase, report->temp,
                       report->targetTemp > 0 ? report->targetTemp : report->temp,
                       TargetHumidityOf(mode, session->targetHumidity), report->humidity > 0 ? report->humidity : -1,
                       elapsed, left, heating, DryIntervalMin());
    session->lastReport = DataTrackingNowMs();
    session->phase = phase;
    logcImpl(1, "Control/DataTrackingCFS.c:1313",
             "DataTrackingCFS key562 box=%u cabin=%d phase=%d temp=%d/%d hum=%d elapsed=%d left=%d", index, cabin,
             (int)phase, report->temp, report->targetTemp, report->humidity, elapsed, report->leftMin);
}

static void ReportDryEnd(unsigned char index, int cabin, const CfsDryReport *report, TrackingResult result,
                         __attribute__((unused)) bool stopped)
{
    const char *id = NULL;
    const char *type = NULL;
    if (!DryingBox(index, &id, &type))
        return;
    DrySession *session = &drySessions[index - 1][cabin];
    int total = 0;
    if (session->start != 0) {
        total = (int)((DataTrackingNowMs() - session->start) / 60000);
        if (total < 0)
            total = 0;
    }
    if (report != NULL && report->totalMin > 0 && report->leftMin >= 0) {
        int done = report->totalMin - report->leftMin;
        if (done > total)
            total = done;
    }
    if (total < 0)
        total = 0;
    int last = report != NULL ? report->humidity : session->humidity;
    int first = session->firstHumidity >= 0 ? session->firstHumidity : last;
    int drop = -1;
    if (first >= 0 && last >= 0)
        drop = first - last;
    float mean = -1.0f;
    if (session->tempCount > 0)
        mean = (float)(session->tempSum / (double)session->tempCount);
    float maxTemp = session->maxTemp > 0.0f ? session->maxTemp : -1.0f;
    int pausedMin = -1;
    if (session->pausedMs != 0)
        pausedMin = (int)(session->pausedMs / 60000);
    TrackingCompartment compartment = cabin == 0 ? TRACKING_COMPARTMENT_LEFT : TRACKING_COMPARTMENT_RIGHT;
    char idText[96];
    snprintf(idText, sizeof(idText), "%s", id);
    char typeText[32];
    snprintf(typeText, sizeof(typeText), "%s", type != NULL ? type : "cfs");
    const char *ids[] = {idText};
    const char *types[] = {typeText};
    logcImpl(1, "Control/DataTrackingCFS.c:1365", "DataTrackingCFS key563 enter box=%u cabin=%d result=%d", index,
             cabin, result);
    DataTrackingKey563(ids, 1, types, 1, compartment, session->mode, result, total, mean, maxTemp,
                       first > 0 ? first : 0, last > 0 ? last : 0, drop, session->pauses > 0 ? session->pauses : -1,
                       pausedMin, -1, DataTrackingNowMs());
    logcImpl(1, "Control/DataTrackingCFS.c:1377",
             "DataTrackingCFS key563 box=%u cabin=%d result=%d totalMin=%d hum=%d->%d", index, cabin, (int)result,
             total, first, last);
    memset(session, 0, sizeof(*session));
}

static void StartDrySession(unsigned char box, int cabin, const CfsDryReport *report, TrackingDryMode mode)
{
    DrySession *session = &drySessions[box - 1][cabin];
    memset(session, 0, sizeof(*session));
    session->active = true;
    session->mode = mode;
    session->start = DataTrackingNowMs();
    session->lastReport = session->start;
    session->firstHumidity = report->humidity;
    session->humidity = report->humidity;
    session->temp = report->temp;
    session->maxTemp = report->temp;
    session->tempSum = report->temp;
    session->tempCount = 1;
    session->progress = report->progress;
    session->boxMode = report->mode;
    session->targetTemp = report->targetTemp;
    session->targetHumidity = -1;
    session->totalMin = report->totalMin;
    session->phase = DryPhaseOf(report);
}

static void FollowDrySession(DrySession *session, const CfsDryReport *report)
{
    if (session == NULL || report == NULL || !session->active)
        return;
    session->humidity = report->humidity;
    session->temp = report->temp;
    session->progress = report->progress;
    session->boxMode = report->mode;
    if (report->targetTemp > 0)
        session->targetTemp = report->targetTemp;
    if (report->totalMin > 0)
        session->totalMin = report->totalMin;
    if (report->temp > 0) {
        session->tempSum += report->temp;
        session->tempCount++;
        if (report->temp > session->maxTemp)
            session->maxTemp = report->temp;
    }
}

static void EndDrySession(unsigned char box, int cabin, const CfsDryReport *report,
                          __attribute__((unused)) TrackingDryMode mode, bool stopped)
{
    if (box == 0 || box > BOXES || cabin < 0 || cabin > 1)
        return;
    DrySession *session = &drySessions[box - 1][cabin];
    if (!session->active)
        return;
    CfsDryReport last = {0};
    if (report == NULL) {
        last.cabin = cabin + 1;
        last.humidity = session->humidity;
        last.temp = session->temp;
        last.totalMin = 0;
        last.leftMin = -1;
        last.progress = 100;
        report = &last;
    }
    ReportDryEnd(box, cabin, report, DryResultOf(report->reason, stopped), stopped);
}

void DataTrackingCfsDryMode(unsigned char box, int store, int mode, int temp, int time, int humidity, int autoDry,
                            int autoDehumidify)
{
    if (box == 0 || box > BOXES)
        return;
    if (mode == 3 || mode == 4) { /* pause, go on */
        int cabin = CabinIndex(store);
        int first = cabin > 0 ? cabin : 0;
        int last = cabin >= 0 ? cabin : 1;
        for (int i = first; i <= last; i++) {
            DrySession *session = &drySessions[box - 1][i];
            if (!session->active)
                continue;
            if (mode == 3 && !session->paused) {
                session->paused = true;
                session->pauseStart = DataTrackingNowMs();
                session->pauses++;
            } else if (mode == 4 && session->paused) {
                if (session->pauseStart != 0)
                    session->pausedMs += DataTrackingNowMs() - session->pauseStart;
                session->pauseStart = 0;
                session->paused = false;
            }
        }
        return;
    }
    TrackingDryMode dryMode = DryModeOf(mode, autoDry, autoDehumidify);
    TrackingCompartment compartment = CompartmentOf(store);
    KeepDryMode(box, store, dryMode);
    int currentTemp = 0;
    int currentHumidity = 0;
    int cabin = CabinIndex(store);
    if (cabin >= 0) {
        DrySession *session = &drySessions[box - 1][cabin];
        if (session->temp > 0)
            currentTemp = session->temp;
        if (session->humidity > 0)
            currentHumidity = session->humidity;
        if (humidity > 0)
            session->targetHumidity = humidity;
        if (temp > 0)
            session->targetTemp = temp;
        if (time > 0)
            session->totalMin = time;
    }
    ReportDrySet(box, compartment, dryMode, temp, time, humidity, currentTemp, currentHumidity);
    if (dryMode == TRACKING_DRY_MODE_OFF) {
        if (cabin >= 0) {
            EndDrySession(box, cabin, NULL, TRACKING_DRY_MODE_OFF, true);
        } else {
            EndDrySession(box, 0, NULL, TRACKING_DRY_MODE_OFF, true);
            EndDrySession(box, 1, NULL, TRACKING_DRY_MODE_OFF, true);
        }
    }
}

static void FollowCabin(unsigned char box, const CfsDryReport *report)
{
    int cabin = CabinIndex(report->cabin);
    if (cabin < 0)
        return;
    DrySession *session = &drySessions[box - 1][cabin];
    bool drying = IsDrying(report);
    TrackingDryMode mode = KeptDryMode(
        box, cabin, report->autoDry != 0 ? TRACKING_DRY_MODE_WHILE_PRINTING : TRACKING_DRY_MODE_DEEP_DRY);
    TrackingDryPhase phase = DryPhaseOf(report);
    if (mode == TRACKING_DRY_MODE_OFF) {
        if (session->active) {
            logcImpl(1, "Control/DataTrackingCFS.c:1531", "DataTrackingCFS drying skip bin after off box=%u cabin=%d",
                     box, cabin);
            memset(session, 0, sizeof(*session));
        }
        return;
    }
    if (drying && !session->active) {
        StartDrySession(box, cabin, report, mode);
        session = &drySessions[box - 1][cabin];
        ReportDryProgress(box, cabin, report, mode, phase);
        return;
    }
    if (!session->active)
        return;
    FollowDrySession(session, report);
    bool ended = false;
    if (report->progress >= 100 && session->progress < 100)
        ended = true;
    if (!drying && session->active && (report->progress >= 100 || report->mode == 0)) {
        if (DataTrackingNowMs() - session->start > 3000 || session->progress > 0)
            ended = true;
    }
    if (ended) {
        ReportDryProgress(box, cabin, report, mode, TRACKING_DRY_PHASE_IDLE);
        ReportDryEnd(box, cabin, report, DryResultOf(report->reason, false), false);
        return;
    }
    bool changed = phase != session->phase;
    bool deepDry = mode == TRACKING_DRY_MODE_DEEP_DRY;
    uint64_t now = DataTrackingNowMs();
    bool due = now >= session->lastReport + DryInterval();
    if (due || (deepDry && changed)) {
        ReportDryProgress(box, cabin, report, mode, phase);
        return;
    }
    if (changed)
        session->phase = phase;
}

void cfs_drying_report(unsigned char box, const CfsDryReport *report)
{
    if (box == 0 || box > BOXES || report == NULL)
        return;
    if (report->cabin == 3) {
        CfsDryReport left = *report;
        CfsDryReport right = *report;
        left.cabin = 1;
        right.cabin = 2;
        FollowCabin(box, &left);
        FollowCabin(box, &right);
        return;
    }
    FollowCabin(box, report);
}
