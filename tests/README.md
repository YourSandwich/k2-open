# Tests

[docs/testing.md](../docs/testing.md) explains how to run them and what they cover. The one for every day is `python3 tests/check.py`.

| Folder | What it does |
|---|---|
| [`klipper/`](klipper) | compares the Klipper modules, the move planner and the C library with Creality's |
| [`check_klipper/`](check_klipper) | the parts of Klipper that `check.py` needs |
| [`recorded/`](recorded) | what Creality's files answered |
| [`harness/`](harness) | runs a Python file in Creality's root file system |
| [`emulator/`](emulator/README.md) | the emulated printer: Creality's Klipper with real firmware on emulated boards |
| [`emulator_runs/`](emulator_runs/README.md) | homing, levelling, calibrations and prints on it |
| [`firmware/`](firmware) | runs one function of a board beside Creality's |
| [`install/`](install) | `install/install.sh` against a stand-in of the printer: each step, each reason to stop, a power cut after each write |
| [`flash/`](flash/README.md) | simulated boards for the flashing tools |
| [`master_server/`](master_server), [`display_server/`](display_server), [`services/`](services), [`camera/`](camera), [`fmtlog/`](fmtlog), [`keybox/`](keybox) | compare the programs with Creality's; `parity/` has the function tables |

Files named `*_selftest*` test the tools, not the printer's code.
