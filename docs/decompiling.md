# Decompile the next file

How a compiled file of Creality's became readable source that does the same. The six Klipper modules were made this way. For
C and C++ programs see [the end](#c-and-c-programs).

You need the [firmware image](building.md#what-you-need), `podman`, and Ghidra for step 2.

## A Klipper module

**1. See what it offers.** This records classes, signatures, constants and imported names, then builds the module's object
with recording stand-ins and notes every option it reads and every command, event and web call it registers:

```bash
tests/harness/run.sh tests/harness/surface.py serial_485_wrapper
tests/harness/run.sh tests/harness/init_probe.py serial_485_wrapper 'serial_485 serial485' serial=/dev/ttyS5
```

Keep the results as `tests/recorded/<module>.surface.txt` and `<module>.init.txt`. If the second one stops halfway, the
recording has failed. It does not mean that the rest is not there.

**2. See what each method does.** Two sources side by side:

- `tools/decompile/CythonDecompile.java`, a Ghidra script that writes one file per method and marks each error path with its
  original line number
- Creality's module itself, driven with inputs you choose:

```bash
tests/harness/run.sh tests/harness/drive.py serial_485_wrapper stock tests/klipper/serial_485_wrapper_scenarios.py
```

Write scenarios for every branch and every edge. If the run and the decompiled code disagree, the run is right. Keep the
findings in `notes/<module>.decode.md`, each with where it comes from.

**3. Write it down.** `notes/protocol/<module>.md` for somebody who has not seen your notes, bugs in
`notes/issues/<module>.md`.

**4. Write the source** in `klipper/modules/<module>.py`, with Creality's names and structure.
[CONTRIBUTING.md](../CONTRIBUTING.md) has the rules.

**5. Compare.** `tests/klipper/<module>_gates.sh py`, and `compiled` for the compiled form:

| Check | Question |
|---|---|
| surface, init | Are names, signatures, defaults and registrations the same? |
| differential | Does every scenario give the same calls, results and errors? |
| motion safety | Is every call that can move, heat or cut something in the table of known ones, with Creality's values? |
| replay | Does a session recorded in the emulated printer give the same answers? |
| pty | Is the traffic on a simulated serial line the same, byte for byte? |
| drop-in | Does the whole Klipper start with this file in place of Creality's, with the same log? |

Not every module has every check. The first lines of each script say which.

**6. Compile it** with Creality's Cython version and options, `klipper/toolchain/cython_build.sh`, and run the checks again.
Run [`./build.sh`](building.md) once before: it fetches Cython and makes the container.

Work from the bottom up, or a mistake hides in the part below: bus queue and frame check first, then `serial_485_wrapper`,
`motor_control_wrapper` and the move planner, then `box_wrapper`, `filament_rack_wrapper` and `prtouch_v3_wrapper`. Every mix
of Creality's files and these has to work, because people replace them one at a time.

**Speed.** Klipper has one of two slow cores. Python takes the place of compiled code here, so count what runs all the time.
`tests/klipper/serial_485_wrapper_gates.sh py --perf` measures the ratio on your PC. How it is on the printer can only be
measured there.

## C and C++ programs

`tools/decompile/ms_lift/` turns the machine code of one source file into a first draft in C. Then you give the functions and
variables names, and compare word by word with `static_parity.py`.
[`programs/master_server/`](../programs/master_server/README.md#writing-a-file-for-another-version) has the steps,
[testing.md](testing.md#compare-a-program) the comparison.

## When a new firmware appears

1. Unpack it beside the old one and compare the files under `usr/share/klipper`. In `1.1.8.2` every module was the same as in
   `1.1.8.0`, in `1.1.8.0` only `box_wrapper` had changed.
2. For a changed file, run step 1 and the scenarios on both versions, with `K2_ROOTFS=<new root file system>` in front, and
   compare the two outputs. The difference is the change.
3. Decompile only the methods that differ, write scenarios for the new branches, then change the module.
