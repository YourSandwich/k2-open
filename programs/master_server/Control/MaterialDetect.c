/* Filament presence for the print: master-server 1.1.8.0's Control/MaterialDetect.c, 1:1 reference. GPLv3. */
#include "MaterialDetect.h"

#include <string.h>

#include "AiMode.h"
#include "ShareState.h"
#include "logc.h"
#include "multiColor.h"

struct {
    bool boxEnable;
    int boxMaterialStatus;
    char isPrint;
    int detector[2];
} md;

void MaterialDetectInit(void)
{
    memset(&md, 0, sizeof(md));
}

static void MaterialDetectPrintState(void)
{
    logcImpl(1, "Control/MaterialDetect.c:26",
         "MaterialDetect isprint: %d,boxenable %d,boxMaterialStatus:%d", md.isPrint,
         md.boxEnable, md.boxMaterialStatus);
    logcImpl(1, "Control/MaterialDetect.c:27", "MaterialDetect DETECTOR1: %d,DETECTOR2 %d",
         md.detector[0], md.detector[1]);
}

static void MaterialDetectSetSelected(int selected)
{
    multicolor_add_point_task("setSelected", &selected, sizeof(selected));
}

static void MaterialDetectUpdateSelected(void)
{
    if (md.detector[0] == 0 && md.detector[1] == 0)
        MaterialDetectSetSelected(1);
    else
        MaterialDetectSetSelected(0);
}

void MaterialDetectSetBoxEnable(bool enable)
{
    if (enable != md.boxEnable)
        md.boxEnable = enable;
    if (enable) {
        MaterialDetectSetBoxStatus(md.boxMaterialStatus);
        MaterialDetectSetSelected(0);
    } else {
        MaterialDetectUpdateSelected();
    }
    MaterialDetectPrintState();
}

void MaterialDetectSetBoxStatus(int status)
{
    md.boxMaterialStatus = status;
    logcImpl(1, "Control/MaterialDetect.c:67", "MaterialDetect Set box status: %d", status);
    MaterialDetectPrintState();
    if (md.boxEnable != 0) {
        if (md.boxMaterialStatus != 0)
            ShareStateSetMaterialDetect(0);
        else if (md.isPrint != 0)
            ShareStateSetMaterialDetect(1);
    }
}

/* Stock tests only detector < 2; its four callers pass 0 or 1 (GcodeCmdResAnl.c 0x688f0, 0x6fee8,
 * 0x6ff54, 0x7736c). The state line logs the values from before the store. */
void MaterialDetectSetStatus(int status, int detector)
{
    int detected;

    if (detector >= 2)
        return;
    logcImpl(1, "Control/MaterialDetect.c:82", "MaterialDetect Set status: %d,DETECTOR %d", status,
         detector);
    MaterialDetectPrintState();
    md.detector[detector] = status;
    ShareStateSetMaterialDetector(status, detector);
    if (!md.boxEnable) {
        detected = 1;
        if (md.detector[0] == 0 && md.detector[1] == 0)
            detected = 0;
        if (md.isPrint != 0) {
            ShareStateSetMaterialDetect(detected);
        } else {
            if (detected == 0)
                ShareStateSetMaterialDetect(detected);
        }
        MaterialDetectUpdateSelected();
    }
}

void MaterialDetectPrintStart(void)
{
    int detected;

    if (md.isPrint != 0)
        return;
    MaterialDetectPrintState();
    logcImpl(1, "Control/MaterialDetect.c:113", "MaterialDetect print start");
    if (md.boxEnable) {
        if (md.boxMaterialStatus == 0)
            ShareStateSetMaterialDetect(1);
        else
            ShareStateSetMaterialDetect(0);
    } else {
        detected = 1;
        if (md.detector[0] == 0 && md.detector[1] == 0)
            detected = 0;
        ShareStateSetMaterialDetect(detected);
    }
    md.isPrint = 1;
}

void MaterialDetectPrintEnd(void)
{
    if (md.isPrint != 0)
        md.isPrint = 0;
}

int isNeedTcmd(void)
{
    int need = 0;

    if (md.boxEnable)
        need = 1;
    logcImpl(1, "Control/MaterialDetect.c:149", "isNeedTcmd : %d", need);
    return need;
}

bool MaterialDetectGetBoxEnable(void)
{
    return md.boxEnable;
}
