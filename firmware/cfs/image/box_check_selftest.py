"""box_check.py's verdicts on made-up exchanges: each kind of difference is seen, a run inside the bounds is none.

usage: python3 firmware/cfs/image/box_check_selftest.py; exit 0 all as expected."""
import contextlib
import copy
import io
import os
import pathlib
import struct
import subprocess
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import box_check

SYSTEM = {"kind": "system", "when": "at the end",
          "threads": [{"name": "main", "stack": 2048, "priority": 10, "slice": 20}],
          "systick_reload": 119999, "systick_priority": 15, "pendsv_priority": 15, "interrupts": {"38": 0}}


def exchange(name, delay, reply, sent=5.0):
    return {"kind": "exchange", "name": name, "request": "f70103ff0a5c", "sent": sent,
            "replies": [{"t": sent + delay, "bytes": reply}]}


def wheel_reply(mm):
    return "f70107000e" + struct.pack(">f", mm).hex() + "00"


STOCK = [exchange("state", 0.001, "f70109000a19270000"), exchange("load stage 0", 10.0, "f7010300100b"),
         exchange("discover", 0.3, "f7fe11"), exchange("wheel get", 0.001, wheel_reply(-100.0)), SYSTEM]


def differences(change):
    """How many differences compare() counts when change has edited a copy of stock's records."""
    ours = copy.deepcopy(STOCK)
    change(ours)
    with contextlib.redirect_stdout(io.StringIO()):
        return box_check.compare(STOCK, ours)


def setter(index, delay=None, reply=None):
    def change(run):
        first = run[index]["replies"][0]
        if delay is not None:
            first["t"] = run[index]["sent"] + delay
        if reply is not None:
            first["bytes"] = reply
    return change


CASES = [
    ("equal runs", lambda run: None, 0),
    ("a reply 9 ms later", setter(0, delay=0.010), 0),
    ("a reply 11 ms later", setter(0, delay=0.012), 1),
    ("a 10 s reply 1.5 % later", setter(1, delay=10.15), 0),
    ("a 10 s reply 3 % later", setter(1, delay=10.3), 1),
    ("another byte in a reply", setter(0, reply="f70109000a19260000"), 1),
    ("another random delay", setter(2, delay=0.9), 0),
    ("a random delay past its range", setter(2, delay=1.2), 1),
    ("the wheel 1 mm off", setter(3, reply=wheel_reply(-101.0)), 0),
    ("the wheel 3 mm off", setter(3, reply=wheel_reply(-103.0)), 1),
    ("the wheel reading not a number", setter(3, reply=wheel_reply(float("nan"))), 1),
    ("a reply missing", lambda run: run[0]["replies"].clear(), 1),
    ("a step missing", lambda run: run.pop(0), 4),
    ("another request", lambda run: run[0].update(request="f70103ff0b5b"), 1),
    ("an extra frame", lambda run: run.append({"kind": "stray", "t": 1.0, "bytes": "f7"}), 1),
    ("another tick", lambda run: run[4].update(systick_reload=239999), 1),
    ("a thread missing", lambda run: run[4].update(threads=[]), 1),
    ("no reading of the system", lambda run: run.pop(4), 1),
    ("another interrupt priority", lambda run: run[4].update(interrupts={"38": 4}), 1),
]


def peak_of_ended():
    """What peak_memory() says of a child that has ended and is not waited for yet."""
    with subprocess.Popen(["true"]) as child:
        os.waitid(os.P_PID, child.pid, os.WEXITED | os.WNOWAIT)
        return box_check.peak_memory(child.pid)


def main():
    failed = 0
    for name, got, expected in (("a running process", box_check.peak_memory(os.getpid())[:5], "peak "),
                                ("an ended one", peak_of_ended(), "no peak memory, the process has ended")):
        failed += got != expected
        print(f"{'ok  ' if got == expected else 'FAIL'} the memory of {name}: '{got}', expected '{expected}'")
    for name, change, expected in CASES:
        got = differences(change)
        failed += got != expected
        print(f"{'ok  ' if got == expected else 'FAIL'} {name}: {got} differences, expected {expected}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
