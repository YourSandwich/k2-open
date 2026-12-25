/* Shared types of the per-function differential (fn_diff.c) and a board's table (rfd0.c). */
#include <stddef.h>
#include <stdint.h>

/* Interface kinds: which registers and stack words carry the inputs and which the result (fn_diff.c, setup, MASK).
 * F64_CMP: stock's result is the Z and C flags, ours an int (0 equal, negative below), compared as such. The memory
 * kinds (MEMCPY to SCATTER) write RAM, which is compared after every case of every kind. */
enum kind {
    SHIFT64, DIVMOD64, DIVMOD32, F64_2, F64_1, F64_CMP, F32_2, F32_1, U32_1, U32_2, U64_2, NORMALISE, PACK,
    PAD, FPDIGITS, FORMAT, PRINTF, MEMCPY, MEMSET, MEMSET_C, REGION, SCATTER,
};

struct fn {
    const char *name;
    uint32_t stock;
    enum kind kind;
    uint32_t ours;
};

/* traps: stock entries rerouted to fn_diff's output recorder (the board's character output routine). ends: stock
 * entries where a run ends (the jump to main), rerouted to a landing back in fn_diff. table: the region table both
 * images' __scatterload read, of table_entries 16-byte entries, rewritten in the stock image per SCATTER case. */
struct board {
    const char *name;
    uint32_t stock_base, stock_size, ram_base, ram_size, ours_base;
    unsigned cases;
    const uint32_t *traps;
    size_t ntraps;
    const uint32_t *ends;
    size_t nends;
    uint32_t table;
    unsigned table_entries;
};

/* A FORMAT or PRINTF case's format: at its stock address in the image, or copied into RAM when stock is 0. args has
 * one letter per argument: i int, w width or precision, u unsigned, c char, s string, n int pointer, L long long,
 * D double. */
struct format {
    uint32_t stock;
    const char *text;
    const char *args;
};

extern const struct board board;
extern struct fn fns[];
extern const size_t nfns;
extern const struct format formats[];
extern const size_t nformats;
