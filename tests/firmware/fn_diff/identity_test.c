/* identity.h case by case on cfs0's two image places: rule A's offsets and image edges, and rule B's fault pairs,
 * each condition once broken. usage: identity_test   (exit 0 all pass, 1 not) */
#include <inttypes.h>
#include <stdio.h>

#include "identity.h"

static const struct images im = {0x08003000, 0x2ae38, 0x08100000, 0x2ae38};

static const struct {
    const char *what;
    uint32_t s, o;
    int want;
} offsets[] = {
    {"same offset", 0x080204d8, 0x0811d4d8, 1},
    {"offset one apart", 0x080204d8, 0x0811d4d9, 0},
    {"first byte", 0x08003000, 0x08100000, 1},
    {"last byte", 0x0802de37, 0x0812ae37, 1},
    {"one past the end", 0x0802de38, 0x0812ae38, 0},
    {"below the bases", 0x08002ffc, 0x080ffffc, 0},
    {"both in stock's image", 0x080204d8, 0x080204d8, 0},
    {"images swapped", 0x0811d4d8, 0x080204d8, 0},
};

static const struct {
    const char *what;
    struct fault s, o;
    int want;
} faults[] = {
    {"delta, same instruction, same kind", {11, 1, 0x2801e771, 0x08017790}, {11, 1, 0x2811b771, 0x08114790}, 1},
    {"delta, the faulting pc one instruction apart", {11, 1, 0x2801e771, 0x08017790}, {11, 1, 0x2811b771, 0x08114792},
     0},
    {"delta, another signal", {11, 1, 0x2801e771, 0x08017790}, {7, 1, 0x2811b771, 0x08114790}, 0},
    {"delta, another si_code", {11, 1, 0x2801e771, 0x08017790}, {11, 2, 0x2811b771, 0x08114790}, 0},
    {"delta + 1", {11, 1, 0x2801e771, 0x08017790}, {11, 1, 0x2811b772, 0x08114790}, 0},
    {"four times delta", {11, 1, 0x6087f39c, 0x08017790}, {11, 1, 0x60c7339c, 0x08114790}, 0},
    {"stock's address in its image", {11, 1, 0x0801e771, 0x08017790}, {11, 1, 0x0811b771, 0x08114790}, 0},
    {"ours' address in stock's image", {11, 1, 0xfff06010, 0x08017790}, {11, 1, 0x08003010, 0x08114790}, 0},
    {"pc outside the images", {11, 1, 0x2801e771, 0x20000100}, {11, 1, 0x2811b771, 0x20000100}, 0},
};

int main(void)
{
    unsigned n = 0, bad = 0;

    for (unsigned k = 0; k < sizeof offsets / sizeof offsets[0]; k++, n++)
        if (same_offset(&im, offsets[k].s, offsets[k].o) != offsets[k].want) {
            printf("FAIL %s: %#" PRIx32 " %#" PRIx32 "\n", offsets[k].what, offsets[k].s, offsets[k].o);
            bad++;
        }
    for (unsigned k = 0; k < sizeof faults / sizeof faults[0]; k++, n++)
        if (same_fault(&im, &faults[k].s, &faults[k].o) != faults[k].want) {
            printf("FAIL %s\n", faults[k].what);
            bad++;
        }
    printf("identity: %u cases, %u fail\n", n, bad);
    return bad != 0;
}
