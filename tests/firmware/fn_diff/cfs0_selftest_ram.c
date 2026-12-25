/* const_check's relocated RAM row on a real compile (cfs0_selftest_ram.sh): a list head at stock's g_list address,
 * pointing at itself twice as stock's start bytes there do, so both words are relocations against the row. */
struct selftest_list {
    struct selftest_list *next;
    struct selftest_list *prev;
};

struct selftest_list selftest_list = {&selftest_list, &selftest_list};
