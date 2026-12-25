"""Run stock's CFS box image and ours in the emulated box through one load and one unload, and compare what they say.

usage: box_check.py STOCK_BIN OURS_DIR OUT [load_unload|boot [STOCK_RECORDS]]
OURS_DIR is build.sh's output. The images run in Renode on virtual time (tests/emulator/renode/box_host.py), so a run
repeats to the byte, and an earlier OUT's stock.jsonl given as STOCK_RECORDS saves stock's run.
K2_LOADER names a dump of the 12 KB below the application, which then starts both images: a bootloader of Creality's for the
same chip, as the nozzle board's. Exit 0 equal within the bounds below, 1 not, 2 a run failed. K2_RENODE names Renode.
GPLv3."""
import json
import os
import pathlib
import re
import shutil
import struct
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
BOOT = HERE.parents[2] / "tests/emulator"
RENODE = os.environ.get("K2_RENODE", os.path.expanduser("~/opt/renode-1.17.0/renode"))
LOADER, LOADER_SIZE = os.environ.get("K2_LOADER"), 0x3000
STOCK_OBJECTS = 0x20000AA8      # stock's kernel object table (cfs0_153.md)

# The bounds, set before the first comparison: a reply starts within 10 ms or 2 % of stock's delay after its request,
# whichever is more (the box's own loops tick at 1 to 20 ms); a wheel reading is within 2 mm (the feed runs up to
# 100 mm/s). Every other byte of every reply is equal, and so are the threads, the tick and the interrupt priorities.
DELAY_S, DELAY_SHARE, WHEEL_MM = 0.010, 0.02, 2.0
RANDOM_DELAY = {"discover": 1.05}  # stock draws this reply's delay, 0 to 1000 ms, from its uptime
WHEEL_REPLIES = {"wheel get", "load stage 5"}
FLOWS = {"load_unload": 240.0, "boot": 20.0}
WALL_S = 900


class Failed(Exception):
    """A run that gave no result, and why."""


def object_table(ours):
    """The address of our kernel's object table, from the ELF's symbols."""
    out = subprocess.run(["llvm-nm", ours / "cfs0.elf"], capture_output=True, text=True, check=True).stdout
    for line in out.splitlines():
        field = line.split()
        if field[-1] == "_object_container":
            return int(field[0], 16)
    raise Failed(f"{ours}/cfs0.elf has no _object_container")


def launch(out, name, image, objects, flow):
    """Starts Renode on image; its console, log and the host's records go to OUT/NAME.*."""
    p = out / name
    loader = f"sysbus LoadBinary @{LOADER} 0x08000000; cpu VectorTableOffset 0x08000000; " if LOADER else ""
    commands = (f'$name="cfs1"; $image=@{image}; $pty=@{p}.pty; $log=@{p}.renode.log; '
                f'$scenario=@{BOOT}/scenarios/cfs_filament_a.resc; include @{BOOT}/renode/cfs.resc; '
                f'{loader}include @{BOOT}/renode/box_host.resc; '
                f"python \"box_host.start(monitor.Machine, '{p}.jsonl', {objects:#x}, {FLOWS[flow]}, '{flow}')\"; "
                "emulation SetGlobalAdvanceImmediately true; start")
    with open(f"{p}.console", "w", encoding="utf-8") as console:
        return subprocess.Popen([RENODE, "--disable-gui", "--console", "--plain", "-e", commands],
                                stdin=subprocess.PIPE, stdout=console, stderr=subprocess.STDOUT)


def records(path):
    """The host's complete lines so far."""
    if not path.exists():
        return []
    return [json.loads(line) for line in path.read_text(encoding="utf-8").splitlines(keepends=True)
            if line.endswith("\n")]


def peak_memory(pid):
    """What a child used at most, as text; one that has ended but is not waited for has no such line."""
    found = re.search(r"VmHWM:\s+(\d+)", pathlib.Path(f"/proc/{pid}/status").read_text(encoding="ascii"))
    return f"peak {int(found[1]) // 1024} MB" if found else "no peak memory, the process has ended"


def run_all(out, images, flow):
    """Runs every image to its host's end record."""
    runs = {name: launch(out, name, image, objects, flow) for name, (image, objects) in images.items()}
    until, waiting = time.monotonic() + WALL_S, set(runs)
    try:
        while waiting:
            for name in sorted(waiting):
                done = records(out / f"{name}.jsonl")[-1:]
                if done and done[0]["kind"] == "end":
                    print(f"{name}: {done[0]['how']} at {done[0]['t']:.1f} s, {peak_memory(runs[name].pid)}")
                    waiting.discard(name)
                elif runs[name].poll() is not None or time.monotonic() > until:
                    raise Failed(f"{name}: Renode gave no end record; see {out / name}.console and .renode.log")
            time.sleep(0.5)
    finally:
        for process in runs.values():
            if process.poll() is None:
                process.terminate()
        for process in runs.values():
            process.wait(timeout=60)


def wheel(reply):
    """The reading a wheel reply carries, in mm, and the reply without it and without its CRC."""
    data = bytes.fromhex(reply)
    return struct.unpack(">f", data[5:9])[0], data[:5]


def compare_exchange(stock, ours):
    """What differs between two exchanges of the same step, as text; empty when nothing does."""
    if stock["request"] != ours["request"]:
        return [f"request {ours['request']}, stock {stock['request']}"]
    if len(stock["replies"]) != len(ours["replies"]):
        return [f"{len(ours['replies'])} replies, stock {len(stock['replies'])}"]
    out = []
    for a, b in zip(stock["replies"], ours["replies"]):
        delay_a, delay_b = a["t"] - stock["sent"], b["t"] - ours["sent"]
        limit = RANDOM_DELAY.get(stock["name"])
        if limit is not None:
            if not 0 <= delay_b <= limit:
                out.append(f"reply after {delay_b * 1000:.1f} ms, outside 0 to {limit * 1000:.0f}")
        elif abs(delay_a - delay_b) > max(DELAY_S, DELAY_SHARE * delay_a):
            out.append(f"reply after {delay_b * 1000:.1f} ms, stock {delay_a * 1000:.1f}")
        if stock["name"] in WHEEL_REPLIES and len(a["bytes"]) == len(b["bytes"]) == 20:
            (mm_a, head_a), (mm_b, head_b) = wheel(a["bytes"]), wheel(b["bytes"])
            if head_a != head_b or not abs(mm_a - mm_b) <= WHEEL_MM:
                out.append(f"wheel {mm_b:.2f} mm, stock {mm_a:.2f}")
        elif a["bytes"] != b["bytes"]:
            out.append(f"reply {b['bytes']}, stock {a['bytes']}")
    return out


def compare(stock, ours):
    """Prints every step's verdict; the number of steps that differ."""
    steps = [[r for r in run if r["kind"] == "exchange"] for run in (stock, ours)]
    failed = 0
    for a, b in zip(*steps):
        wrong = [f"step {b['name']}"] if a["name"] != b["name"] else compare_exchange(a, b)
        delays = [f"{(r['t'] - x['sent']) * 1000:.1f}" for x in (a, b) for r in x["replies"][:1]]
        print(f"{'FAIL' if wrong else 'ok  '} {a['name']}: {len(a['replies'])} replies, first after "
              f"{' and '.join(delays) or 'no'} ms{'; ' + '; '.join(wrong) if wrong else ''}")
        failed += bool(wrong)
    if len(steps[0]) != len(steps[1]) or not steps[0]:
        print(f"FAIL {len(steps[1])} steps, stock {len(steps[0])}")
        failed += 1
    unanswered = [x["name"] for x in steps[0] if not x["replies"]]
    if unanswered:
        print(f"FAIL stock itself left unanswered: {', '.join(unanswered)}")
        failed += 1
    strays = [sum(r["kind"] == "stray" for r in run) for run in (stock, ours)]
    if strays[0] != strays[1]:
        print(f"FAIL {strays[1]} frames nobody asked for, stock {strays[0]}")
        failed += 1
    readings = [[r for r in run if r["kind"] == "system"] for run in (stock, ours)]
    if len(readings[0]) != len(readings[1]) or not readings[0]:
        print(f"FAIL {len(readings[1])} readings of the system, stock {len(readings[0])}")
        failed += 1
    return failed + sum(compare_system(a, b) for a, b in zip(*readings))


def compare_system(stock, ours):
    """Prints a verdict per part of one reading of the running system; the number of parts that differ."""
    failed = 0
    print(f"     the system {stock['when']}:")
    for key in sorted(stock.keys() - {"kind"}):
        same = stock[key] == ours[key]
        failed += not same
        print(f"{'ok  ' if same else 'FAIL'} {key}: {stock[key] if same else f'{ours[key]}, stock {stock[key]}'}")
    return failed


def main(argv):
    if len(argv) not in (4, 5, 6) or argv[4:] and argv[4] not in FLOWS:
        print(__doc__, file=sys.stderr)
        return 2
    stock, ours, out = (pathlib.Path(a).resolve() for a in argv[1:4])
    try:
        if LOADER and os.path.getsize(LOADER) != LOADER_SIZE:
            raise Failed(f"{LOADER} is not {LOADER_SIZE} bytes")
        out.mkdir(parents=True)
        images = {"ours": (ours / "cfs0.bin", object_table(ours))}
        if argv[5:]:
            shutil.copy(argv[5], out / "stock.jsonl")
        else:
            images["stock"] = (stock, STOCK_OBJECTS)
        run_all(out, images, argv[4] if argv[4:] else "load_unload")
        got = {name: records(out / f"{name}.jsonl") for name in ("stock", "ours")}
    except (OSError, subprocess.CalledProcessError, Failed) as error:
        print(f"box_check.py: {error}", file=sys.stderr)
        return 2
    failed = compare(got["stock"], got["ours"])
    print(f"{failed} differences")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
