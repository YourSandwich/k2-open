/* call_diff's getter fixture: C for stock's word load at its argument + 0x24 (0x08023bc8), so a load at an unmapped
 * address faults in ours where it faults in stock's run, and the compare outside identity takes the fault address. */
#include <stdint.h>

struct selftest_getter_object {
    uint8_t head[0x24];
    uint32_t word;
};

uint32_t selftest_08023bc8(const struct selftest_getter_object *object)
{
    return object->word;
}
