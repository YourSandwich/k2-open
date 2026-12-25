/* A board's table for the data-driven per-function differential (call_diff.c): its image and memory windows. */
#include <stddef.h>
#include <stdint.h>

struct window {
    uint32_t base, size;
};

/* ram is random words each case and compared; scratch, inside ram, holds the 0x100-byte blocks that pointer
 * arguments and ptr fills point at; the periph windows start zeroed each case and are compared. */
struct cboard {
    const char *name;
    uint32_t stock_base, stock_size, ours_base;
    struct window ram;
    uint32_t scratch;
    const struct window *periph;
    size_t nperiph;
    unsigned cases;
};

extern const struct cboard cboard;
