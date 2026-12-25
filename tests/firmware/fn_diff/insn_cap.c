/* TCG plugin for call_diff under a qemu-arm built with --enable-plugins: counts the guest instructions executed inside
 * stock's and ours' images, raises SIGVTALRM once a run's budget is spent, and folds every access a run makes outside
 * the guest's own memory. call_diff talks to it through getpid calls whose first argument is a marker; the plugin
 * answers those instead of the kernel and refuses one it cannot honour with -EINVAL. */
#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>

#include <glib.h>
#include <qemu-plugin.h>

#include "insn_cap.h"

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

#define ARM_NR_GETPID 20
/* A run's count starts at FIRE - budget and the callback fires at FIRE, so a zeroed scoreboard entry is disarmed. */
#define FIRE (UINT64_C(1) << 63)

struct range {
    uint64_t lo, hi;
};

/* One access outside the guest's memory: its address, its size in bytes, 1 for a store. */
struct access {
    uint32_t addr;
    uint8_t size, store;
};

static struct range images[2], guest[NGUEST], text;
static int have_images, have_text, text_known;
static unsigned nguest, nfirst;
static uint64_t budget, loads, stores;
static qemu_plugin_u64 count;
static GChecksum *sum;
static uint8_t digest[32];
static struct access first[NFIRST];

static int in_images(uint64_t pc)
{
    return (images[0].lo <= pc && pc < images[0].hi) || (images[1].lo <= pc && pc < images[1].hi);
}

static int in_guest(uint64_t addr)
{
    for (unsigned i = 0; i < nguest; i++)
        if (guest[i].lo <= addr && addr < guest[i].hi)
            return 1;
    return 0;
}

static void on_spent(unsigned int vcpu_index, void *userdata)
{
    (void)vcpu_index;
    (void)userdata;
    raise(SIGVTALRM);
}

/* While a run is armed, an access outside every guest range: counted, digested in order, the first NFIRST kept. */
static void on_access(unsigned int vcpu_index, qemu_plugin_meminfo_t info, uint64_t vaddr, void *userdata)
{
    (void)vcpu_index;
    (void)userdata;
    if (budget == 0 || in_guest(vaddr))
        return;
    struct access a = {(uint32_t)vaddr, (uint8_t)(1u << qemu_plugin_mem_size_shift(info)),
                       (uint8_t)qemu_plugin_mem_is_store(info)};
    const uint8_t bytes[6] = {(uint8_t)a.addr, (uint8_t)(a.addr >> 8), (uint8_t)(a.addr >> 16), (uint8_t)(a.addr >> 24),
                              a.size, a.store};
    if (a.store)
        stores++;
    else
        loads++;
    g_checksum_update(sum, bytes, sizeof bytes);
    if (nfirst < NFIRST)
        first[nfirst++] = a;
}

/* call_diff's own code (the binary's text, known once it is loaded) is the harness: its accesses are never folded. */
static void on_tb(struct qemu_plugin_tb *tb, void *userdata)
{
    (void)userdata;
    if (!text_known) {
        text = (struct range){qemu_plugin_start_code(), qemu_plugin_end_code()};
        have_text = text.lo < text.hi;
        text_known = 1;
    }
    for (size_t i = 0, n = qemu_plugin_tb_n_insns(tb); i < n; i++) {
        struct qemu_plugin_insn *insn = qemu_plugin_tb_get_insn(tb, i);
        uint64_t pc = qemu_plugin_insn_vaddr(insn);
        if (have_text && (pc < text.lo || pc >= text.hi))
            qemu_plugin_register_vcpu_mem_cb(insn, on_access, QEMU_PLUGIN_CB_NO_REGS, QEMU_PLUGIN_MEM_RW, NULL);
        if (!in_images(pc))
            continue;
        qemu_plugin_register_vcpu_insn_exec_inline_per_vcpu(insn, QEMU_PLUGIN_INLINE_ADD_U64, count, 1);
        qemu_plugin_register_vcpu_insn_exec_cond_cb(insn, on_spent, QEMU_PLUGIN_CB_NO_REGS, QEMU_PLUGIN_COND_EQ, count,
                                                    FIRE, NULL);
    }
}

/* One field of the last run's accesses; what and i come from the guest, so anything else is refused. */
static int64_t access_field(uint32_t what, uint32_t i)
{
    switch (what) {
    case ACC_TOTAL:
        return loads + stores > INT32_MAX ? -EOVERFLOW : (int64_t)(loads + stores);
    case ACC_LOADS:
        return loads > INT32_MAX ? -EOVERFLOW : (int64_t)loads;
    case ACC_STORES:
        return stores > INT32_MAX ? -EOVERFLOW : (int64_t)stores;
    case ACC_DIGEST:
        return i < sizeof digest / 2 ? (int64_t)(digest[2 * i] | digest[2 * i + 1] << 8) : -EINVAL;
    case ACC_ADDR_LO:
        return i < nfirst ? (int64_t)(first[i].addr & 0xffffu) : -EINVAL;
    case ACC_ADDR_HI:
        return i < nfirst ? (int64_t)(first[i].addr >> 16) : -EINVAL;
    case ACC_KIND:
        return i < nfirst ? (int64_t)(first[i].size | first[i].store << 8) : -EINVAL;
    default:
        return -EINVAL;
    }
}

/* IMAGES lo hi lo hi: once, both ranges non-empty. ARM n: images known, disarmed, 1 <= n <= BUDGET_MAX; clears the
 * accesses. DISARM: armed; answers the instructions counted since ARM. GUEST lo hi: disarmed, non-empty, at most
 * NGUEST. ACCESS what i: disarmed, call_diff's text known; one field of the last run's accesses (access_what). */
static int64_t marker(unsigned int vcpu, uint32_t mark, const uint32_t a[4])
{
    switch (mark) {
    case MARK_IMAGES:
        if (have_images || a[0] >= a[1] || a[2] >= a[3])
            return -EINVAL;
        images[0] = (struct range){a[0], a[1]};
        images[1] = (struct range){a[2], a[3]};
        have_images = 1;
        return MARK_ACK;
    case MARK_ARM:
        if (!have_images || budget != 0 || a[0] == 0 || a[0] > BUDGET_MAX)
            return -EINVAL;
        budget = a[0];
        loads = stores = 0;
        nfirst = 0;
        g_checksum_reset(sum);
        qemu_plugin_u64_set(count, vcpu, FIRE - budget);
        return MARK_ACK;
    case MARK_DISARM: {
        if (budget == 0)
            return -EINVAL;
        uint64_t done = qemu_plugin_u64_get(count, vcpu) - (FIRE - budget);
        gsize n = sizeof digest;
        g_checksum_get_digest(sum, digest, &n);
        budget = 0;
        qemu_plugin_u64_set(count, vcpu, 0);
        return done > INT32_MAX ? -EOVERFLOW : (int64_t)done;
    }
    case MARK_GUEST:
        if (budget != 0 || a[0] >= a[1] || nguest == NGUEST)
            return -EINVAL;
        guest[nguest++] = (struct range){a[0], a[1]};
        return MARK_ACK;
    case MARK_ACCESS:
        return budget != 0 || !have_text ? -EINVAL : access_field(a[0], a[1]);
    default:
        return -EINVAL;
    }
}

static bool on_syscall(unsigned int vcpu_index, int64_t num, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                       uint64_t a5, uint64_t a6, uint64_t a7, uint64_t a8, int64_t *sysret, void *userdata)
{
    (void)a6;
    (void)a7;
    (void)a8;
    (void)userdata;
    /* A 32-bit guest's registers arrive sign-extended: the low word is the register. */
    uint32_t mark = (uint32_t)a1;
    if (num != ARM_NR_GETPID || (mark & ~0xffu) != MARK_FAMILY)
        return false;
    const uint32_t a[4] = {(uint32_t)a2, (uint32_t)a3, (uint32_t)a4, (uint32_t)a5};
    *sysret = vcpu_index != 0 ? -EINVAL : marker(vcpu_index, mark, a);
    return true;
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id, const qemu_info_t *info, int argc, char **argv)
{
    (void)argv;
    if (info->system_emulation || strcmp(info->target_name, "arm") != 0 || argc != 0) {
        qemu_plugin_outs("insn_cap: runs under qemu-arm (user mode) and takes no arguments\n");
        return -1;
    }
    if (!(sum = g_checksum_new(G_CHECKSUM_SHA256))) {
        qemu_plugin_outs("insn_cap: glib gave no SHA-256 checksum\n");
        return -1;
    }
    count = qemu_plugin_scoreboard_u64(qemu_plugin_scoreboard_new(sizeof(uint64_t)));
    qemu_plugin_register_vcpu_tb_trans_cb(id, on_tb, NULL);
    qemu_plugin_register_vcpu_syscall_filter_cb(id, on_syscall, NULL);
    return 0;
}
