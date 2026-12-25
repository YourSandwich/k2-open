/* The USB cameras that Creality's camera programs know: cam_app 1.1.8.0 at 0x2d00c, cam_sub_app at 0x2700c. GPLv3. */
#include "cam_support.h"

cam_support_t cam_support_list[CAM_SUPPORT_COUNT] = {
    {0, "CAM_UNKNOWN"}, {1, "STJC-000I"},  {2, "STsmart_-"},  {3, "STD-9613V2"},  {4, "STD-9703V0"}, {5, "STD-8062V0"}, {6, "STD-8126V1"},
    {7, "STD-8171V1"},  {8, "STD-8126V2"}, {9, "STD-7063V1"}, {10, "JHTG-66K1"},  {11, "CCX2F3299"}, {12, "CCX2F3298"}, {13, "CCX1F4013"},
    {14, "CCX1F4307"},  {15, "CCX1F4297"}, {16, "CCX1F5104"}, {17, "CCX2F4013"},  {18, "CCX2F5736"}, {19, "C400100"},   {20, "A179-VGA-ZC"},
};
