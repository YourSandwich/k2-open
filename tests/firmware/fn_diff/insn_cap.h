/* The insn_cap plugin's markers (insn_cap.c): getpid's first argument from call_diff or insn_cap_test, answered by the
 * plugin with MARK_ACK, a count or -EINVAL instead of the kernel. A budget is at most BUDGET_MAX instructions. */
#define MARK_FAMILY 0x1c5a0000u
#define MARK_IMAGES (MARK_FAMILY | 1u)
#define MARK_ARM (MARK_FAMILY | 2u)
#define MARK_DISARM (MARK_FAMILY | 3u)
#define MARK_GUEST (MARK_FAMILY | 4u)
#define MARK_ACCESS (MARK_FAMILY | 5u)
#define MARK_ACK (MARK_FAMILY | 0xffu)
#define BUDGET_MAX (1u << 30)
/* At most NGUEST guest ranges; a run keeps its first NFIRST accesses outside them, and a SHA-256 of all of them. */
#define NGUEST 8u
#define NFIRST 4u
/* MARK_ACCESS's first argument; every answer fits 16 bits (counts 31), so none reads as an errno. */
enum access_what { ACC_TOTAL, ACC_LOADS, ACC_STORES, ACC_DIGEST, ACC_ADDR_LO, ACC_ADDR_HI, ACC_KIND };
