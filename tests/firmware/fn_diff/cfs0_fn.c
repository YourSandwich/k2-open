/* cfs0's table for fn_diff: the CFS main board image (1.1.8.0, cfs0_050_G32-cfs0_000_153.bin), its __scatterload
 * only, run as fn_diff --dump for const_check.py's emulator reference of stock's RAM at start (cfs0_ram.sh). */
#include "fn_diff.h"

/* __rt_entry (0x08003254): __scatterload's jump on once its table is done. The region table at 0x0802da10: two
 * entries, named by words relative to stock's pool at 0x08003164. */
static const uint32_t ends[] = {0x08003254};

const struct board board = {
    "cfs0", 0x08003000, 175672, 0x20000000, 0x7000, 0x08100000, 1, NULL, 0, ends, 1, 0x0802da10, 2,
};

struct fn fns[] = {
    {"__scatterload", 0x08003138, SCATTER, 0},
};

const size_t nfns = sizeof fns / sizeof fns[0];

/* No FORMAT or PRINTF row reads a format here. */
const struct format formats[] = {{0, "", ""}};
const size_t nformats = 0;
