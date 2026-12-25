/* cfs0 app: the shell command preloading: what the preload engine knows of the slots, and its switches. */
#include "app_l3up.h"

static void slot_print(uint8_t slot)
{
    rt_kprintf("slot%d =====================================\n", slot);
    rt_kprintf("    has filament=%d\n", engine_material(slot));
    rt_kprintf("    has rfid=%d\n", tag_month_known(slot));
    rt_kprintf("    filament percent=%d%%\n", engine_percent_get(slot));
    const struct tag_text *text = engine_tag_text(slot);
    if (text) {
        rt_kprintf("    rfid_base\n");
        rt_kprintf("        month=%c\n", text->month[0]);
        rt_kprintf("        day=%.*s\n", sizeof text->day, text->day);
        rt_kprintf("        year=%.*s\n", sizeof text->year, text->year);
        rt_kprintf("        supplier=%.*s\n", sizeof text->supplier, text->supplier);
        rt_kprintf("        batch=%.*s\n", sizeof text->batch, text->batch);
        rt_kprintf("        mat_id=%.*s\n", sizeof text->material, text->material);
        rt_kprintf("        col=%.*s\n", sizeof text->color, text->color);
        rt_kprintf("        len=%.*s\n", sizeof text->length, text->length);
        rt_kprintf("        number=%.*s\n", sizeof text->number, text->number);
        rt_kprintf("        reserve=%.*s\n", sizeof text->reserve, text->reserve);
    }
    const struct tag_high *high = engine_tag_high(slot);
    if (high) {
        rt_kprintf("    rfid_high\n");
        rt_kprintf("        len=%d.%02d\n", (int)high->length, hundredths_abs(high->length));
        rt_kprintf("        flag=%d\n", high->valid);
    }
}

static void slots_print(int argc, char **argv)
{
    uint8_t first = 0, end = CFS_SLOTS;

    if (argc > 2) {
        first = (uint8_t)atol(argv[2]);
        end = (uint8_t)(first + 1);
        if (first >= CFS_SLOTS) {
            first = 0;
            end = CFS_SLOTS;
        }
    }
    rt_kprintf("is busy=%d\n", engine_busy());
    for (uint8_t slot = first; slot < end; slot++)
        slot_print(slot);
}

int preloading_shell(int argc, char **argv)
{
    rt_kprintf("preloading\n");
    if (argc > 1) {
        if (strcmp(argv[1], "read") == 0) {
            slots_print(argc, argv);
            return 0;
        }
        if (strcmp(argv[1], "enable") == 0) {
            g_control.mode = 1;
            return 0;
        }
        if (strcmp(argv[1], "disable") == 0) {
            preload_close();
            return 0;
        }
        if (strcmp(argv[1], "aging") == 0) {
            g_engine.state = STATE_HALTED;
            return 0;
        }
    }
    rt_kprintf("Usage: \n");
    rt_kprintf("preloading enable            - enable preloading\n");
    rt_kprintf("preloading disable           - disable preloading\n");
    rt_kprintf("preloading aging             - aging preloading\n");
    rt_kprintf("preloading read [slot_id]    - read filament info\n");
    return 0;
}
