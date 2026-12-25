"""helper_calls.py on a made-up listing: three rows' functions and four static helpers, one of them reached by an
address, one by another helper and one by nobody. Exit 0 when each case holds."""
import sys
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from helper_calls import helpers

SIZES = """\
08100000 00000010 T load
08100010 00000008 T show
08100018 00000006 t by_branch
08100020 00000006 t by_address
08100028 00000004 t by_helper
0810002c 00000004 t alone
08100030 00000004 R table
08100034 0000000c T tail
"""
LISTING = """\
 80ffffc:\t0810002d \t.word\t0x0810002d
 8100000:\tb510      \tpush\t{r4, lr}
 8100002:\tf000 f809 \tbl\t8100018 <by_branch>
 8100006:\tf000 f811 \tbl\t8100030 <table>
 810000a:\te001      \tb.n\t8100010 <show>
 810000c:\t08100021 \t.word\t0x08100021
 8100010:\tf000 b802 \tb.w\t8100018 <by_branch>
 8100018:\tf000 f806 \tbl\t8100028 <by_helper>
 810001c:\te7fc      \tb.n\t8100018 <by_branch>
 8100024:\t08100018 \t.word\t0x08100018
 810002c:\tf7ff fff8 \tbl\t8100020 <by_address>
 8100034:\td4f0      \tbmi.n\t8100018 <by_branch>
 8100036:\tbf08      \tit\teq
 8100038:\tf7ff fff2 \tbleq\t8100020 <by_address>
 810003c:\t4718      \tbx\tr3
 8100040:\t0810002d \t.word\t0x0810002d
"""
BRANCH, ADDRESS, HELPER = (0x8100018, 6, "by_branch"), (0x8100020, 6, "by_address"), (0x8100028, 4, "by_helper")
CASES = (
    ("a tail branch, and the helper behind it", ["show"], [(*BRANCH, ["show"]), (*HELPER, ["show"])]),
    ("a call and an address, not a row's function", ["load"],
     [(*BRANCH, ["load"]), (*ADDRESS, ["load"]), (*HELPER, ["load"])]),
    ("conditional forms, not the words outside of functions", ["tail"],
     [(*BRANCH, ["tail"]), (*ADDRESS, ["tail"]), (*HELPER, ["tail"])]),
    ("both functions named at what both reach", ["load", "show"],
     [(*BRANCH, ["load", "show"]), (*ADDRESS, ["load"]), (*HELPER, ["load", "show"])]),
)


def lost_name():
    try:
        helpers(LISTING, SIZES, ["none"])
    except KeyError as e:
        return e.args[0]
    return None


bad = [f"FAIL {what}: {got}" for what, wanted, want in CASES if (got := helpers(LISTING, SIZES, wanted)) != want]
if lost_name() != "none":
    bad.append("FAIL a function the image lacks is not refused")
print("\n".join(bad + [f"helper_calls_cases: {len(CASES) + 1} cases, {len(bad)} failed"]))
sys.exit(1 if bad else 0)
