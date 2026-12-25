# Nozzle MCU firmware (`noz0_130`): the build recipe

You need this page when you want to know why the build of the main and nozzle board looks as it does. How to build and change
them is on [Main and nozzle board](../../firmware/main_and_nozzle/README.md).

The stock K2 Plus nozzle board image, the same in `1.1.7.0`, `1.1.8.0` and `1.1.8.2`, `fw/F008/noz0_130_G30-noz0_021_000.bin` (30872 B, sha256
`6915e65bcbc543857a915ea93e4f0000879c851865efe776d83a8c9354be3208`) is rebuilt byte for byte from Creality's public source by `firmware/main_and_nozzle/build.sh`,
so this board is a build recipe, not a decompile. This file says what the board does, where its source comes from, which parts are closed, what the recipe pins
and why it patches the vendor's Makefile. The images built here were written to the main and the nozzle board of one printer and read back equal.

## The board

A GD32F303CBT6 behind its bootloader, the application linked at `0x08003000`, running Klipper: klippy's
`[mcu nozzle_mcu]` on `/dev/ttyS3` at 230400 baud. It drives the extruder stepper, heater and thermistor, the
lis2dw accelerometer over software SPI, the pressure part of the prtouch_v3 strain-gauge probe, the fans, the
filament switch, and the transparent UART bridge to the extruder motor board. Pins, host modules and the bridge:
`notes/boards/noz0_130.md`, "Purpose and board" and "The bridge to the extruder motor board"; how it
differs from the main board's image: the same file, "What differs from mcu0_140"; how it is flashed:
`notes/protocol/flashing.md`, "The boards and how each is flashed".

## The source

- **Tree**: `github.com/CrealityOfficial/K2_Series_Klipper`, GPL-3.0, tag `V1.1.3.13` = commit
  `2a6fb6d0d4c7985203d96a34beda3361c81df6b8` (2025-09-28, "add *.so"). Its history is a squash: "Initial commit"
  `aca3ac5e` (2025-09-09), "update for open source" `add383b2` (2025-09-27), then a merge of upstream Klipper.
- **Upstream base**: Klipper `9b60daf62dd7c02164c53f2baa72e3e6c8af441f` (2022-12-21, "tmc: Configurable microstep
  lookup table (#5920)"), the head of the repository's `klipper3d` branch and the merge base of the tag with it.
  Of the 4835 upstream commits on that branch it has the fewest `src/` paths differing from the tag, 79 (tied with
  `aac613bf`, 2022-12-19): 53 added, 26 modified. `scripts/` is upstream's, unchanged.
- **The vendor's additions** in `src/`: the GD32 port (`src/gd32/`, with `usart_transparent.c`), an AT32 port
  (`src/at32/`), `fan_check.c`, `sensor_lis2dw.c`, the board configurations in `src/configs/` (this board's is
  `F008_noz0_130_G30_defconfig`), board version defines in the top `Makefile` (`BOARD_MCU_TYPE` "noz0",
  `BOARD_FW_VERSION`) and `tool/host_crc16.c`, which writes the CRC and length into the image header.
- **Stock's version string** in the image's dictionary, `1.1.0.48-293-g493f9a0f-dirty-20241220_143931-ubuntu1804`,
  names commit `493f9a0f`, which is in none of the repository's refs (`git rev-parse --verify` exits 1 over a clone
  of all of them): the image was built from the vendor's own history. The recipe recreates the string (below).
- **Coverage**: every entry of the image's dictionary (`0x08009888`, 2922 B, 75 commands, 32 responses, 2
  outputs, 10 config constants, 3 enumerations with 43 static strings) is declared in the tree: 159 as string
  literals in `src/*.c`/`*.h`, 3 only in the prebuilt `src/z_align.o`, `INITIAL_PINS` and `static_string_id` by
  `scripts/buildcommands.py` (`:169`, `:99`), and "noz0 ADC out of range" by `src/adccmds.c:51`
  (`BOARD_MCU_TYPE" ADC out of range"`).

## The closed parts

- `src/prtouch_v3.o` (332580 B) and `src/z_align.o` (167424 B) come without source. Their `.comment` reads "GNU
  Tools for Arm Embedded Processors 9-2019-q4-major 9.2.1". Both are fat GCC LTO objects: compiled Cortex-M4 code
  per function besides the LTO bytecode (`-flto -fwhole-program`), with full DWARF (`-ggdb3`, macros included), so
  only that compiler links them. Both objects' debug macros carry the main board's configuration
  (`CONFIG_MAIN_MCU_BOARD 1`, `CONFIG_MCU "gd32f303xe"`, `CONFIG_MCU_BOARD_HW_VER 140`): they were compiled for
  `mcu0_140`, and `noz0_130` links them unchanged. They hold the strain-gauge probe (pressure, step and apax parts)
  and the z_align and finetuning code. The next two sections say what they do; `firmware/main_and_nozzle/src/` holds a C source of
  each.
- `src/prtouch_v3_compile.c` and `src/z_align_compile.c` only declare those objects' commands, tasks, shutdown
  function and encoders again (`z_align_compile.c` is 23 lines). Each object's own `.compile_time_request` section
  holds its original unit's full declarations, z_align's with three shutdown strings its `_compile.c` lacks.
- `src/prtouch_v2.o` (GCC 7-2018-q3) is not built (commented out in the `Makefile`).

## What `z_align.o` does (`firmware/main_and_nozzle/src/z_align.c`)

`config_z_align` allocates the state and `config_z_align_add` adds up to four steppers (step, direction and endstop
pins, the direction level for up, the endstop's untriggered level). `query_z_align` with `enable` 1 starts the
alignment from the timer: with any endstop already triggered the steppers first rise `risingDist` steps, otherwise
they descend at the quick period. Descending, each stepper steps until its endstop reads triggered for `filterCnt`
passes; once all have, they rise again and descend at the slow period to verify, and after `ALIGN_CNT` (2)
verifications `deltaError[i]` holds stepper `i`'s step count against stepper 0's from the last descent, reported
as `deltaError1`. A spread of positions above `safeDist`, or an endstop still triggered after the rise, ends it with
`flag` 2 (the speeds are step periods in timer ticks). `query_finetuning` descends with the step period `speed` until a filtered endstop trigger (`flag` 1, its step count reported
as `steps`) or `maxDist` steps (`flag` 2). Both report `z_align_status` / `finetuning_status` every 500 ms and on
any flag.

How the C source is proven equal: compiled by the tree's own rule, every code, string, data and declaration section of
the object and every relocation equals `src/z_align.o`'s (`objcmp.py`; the debug and LTO bytecode sections are
excluded, since they record the vendor's own source text and paths). Built in place of the object
(`build.sh --ours`), the `noz0_130` image and, with the main board's values, the `mcu0_140` image are equal to stock.
One statement cannot be recovered: stock's shutdown loop holds a statement that leaves no code at all. It is written as an
empty statement.

## What `prtouch_v3.o` does (`firmware/main_and_nozzle/src/prtouch_v3.c`)

The pressure part reads up to four strain-gauge channels. `config_prtouch_pres` sets channel `idx` up as an ADC pin
when `clk_pin` equals `sdo_pin`, otherwise as a 24-bit serial converter bit-banged on a clock and a data pin; the
last call sets that mode for every channel and the channel count to its `idx + 1`. A serial reading clocks 27 bits;
a configuration access clocks 29, then the 7-bit command 0x65 (write) or 0x56 (read) and 8 register bits.
`prtouch_pres_task` samples each channel per pass (in ADC mode at most every `acq_tick` ticks) and first writes
`cfg_regs` to a serial converter until its read-back matches. With `min_hold` equal to `max_hold` it streams the
samples as `resault_prtouch_pres`, ticks and values delta-packed (`prtouch_write_zip`: 1 to 4 bytes per value, a
2-bit length tag each), sent once the two streams together reach 42 bytes. Otherwise `pres_tri_check` keeps a 64-sample window per channel, filters it (an optional 16-sample
high-frequency correction, a 5-sample spike filter, a first-order low-pass of weight `ned_lftr`/1000) and sets the
channel's bit when an ADC channel's last `min_hold` samples all reach `max_hold`, or a serial channel's newest
samples rise past `min_hold` in steps of `add_hold` and above the rest of the window; a set bit stops sampling and
drives `swp_pin` low. `read_prtouch_pres` returns a slice of a channel's raw (`is_src` 1) or filtered window. The
step part records a time stamp and the Z stepper's position (`step_prtouch_get_pos_v65`) every `acq_tick` ticks, and
at once when `swp_pin` reads low, which also ends the recording; `cont_prtouch_step` reports the three steppers'
counts. The apax part streams each channel's ticks, values and the extruder stepper's step interval
(`step_prtouch_get_ivt`) as `resault_prtouch_apax`.

How the C source is proven equal: in the same way. All 45 sections of code, strings, data and declarations and every
relocation equal `src/prtouch_v3.o`'s, and both images built with it equal stock.

## The recipe: `firmware/main_and_nozzle/`

| Input | Pin | Where it comes from |
|-------|-----|---------------------|
| tree | commit `2a6fb6d0`; sha256 of its `git archive --format=tar` `100414cda91e67c2a06fb4b92e9db0b5b3dc0524c00ba5d5fd3f05ce8d306255` (221900800 B, git 2.56.1) | shallow fetch of that commit from GitHub |
| toolchain | `gcc-arm-none-eabi-9-2019-q4-major-x86_64-linux.tar.bz2`, 116802378 B, sha256 `bcd840f839d5bf49279638e9f67890b2ef3a7c9c7a9b25271e83ec4ff41d177a`, MD5 `fe0029de4f4ec43cf7008944e34ff8cc` | Arm's media URL on `developer.arm.com`, which answers 302 to `armkeil.blob.core.windows.net`; the MD5 is Arm's, on its GNU-RM download page as archived by `web.archive.org` at `20200528195235` (`.../gnu-toolchain/gnu-rm/downloads`) and `20230603181102` (`/downloads/-/gnu-rm`) |
| image | `ubuntu:18.04` at `sha256:dca176c9663a7ba4c1f0e710986f5a25e672842963d95b960191e2d9f7185ebe`, `Containerfile`, `packages.txt` (133 packages: make 4.1-9.1ubuntu1, gcc-7 7.5.0-3ubuntu1~18.04, python3.6 3.6.9-1~18.04ubuntu1.12, srecord 1.58-1.1ubuntu2, zlib1g 1:1.2.11.dfsg-0ubuntu2.2) | apt, in the image build only |
| configuration | `DEFCONFIG` of `noz0_130.board`: `src/configs/F008_noz0_130_G30_defconfig` | the tree (`make "$K2_DEFCONFIG"`) |
| `version` | `shim/git` answers `git describe` with `1.1.0.48-293-g493f9a0f-dirty`; `shim/sitecustomize.py` pins `time.strftime` to the board's `VERSION_TIME` `20241220_143931`, passed as `K2_VERSION_TIME`; hostname `ubuntu1804` | `scripts/buildcommands.py`, `build_version` |
| `build_machine_uid` | `SOURCE_DATE_EPOCH` from the board's `CC_EPOCH` 1734705567 (2024-12-20 14:39:27 UTC), so `__DATE__ __TIME__` reads "Dec 20 202414:39:27" | `src/command.c` |
| source order | `stock-src-order.patch` | "Why the patch" below |

| Board | `STOCK` (sha256) | `DEFCONFIG` | `CC_EPOCH` | `VERSION_TIME` | `MUTANT_BYTE` |
|-------|------------------|-------------|------------|----------------|---------------|
| `noz0_130` | `fw/F008/noz0_130_G30-noz0_021_000.bin` (`6915e65b…`) | `F008_noz0_130_G30_defconfig` | 1734705567 (2024-12-20 14:39:27 UTC) | `20241220_143931` | 525 |
| `mcu0_140` | `fw/F008/mcu0_140_G32-mcu0_022_000.bin` (`846867c1…`, 30948 B) | `F008_mcu0_140_G32_defconfig` | 1734703403 (2024-12-20 14:03:23 UTC) | `20241220_140327` | 525 |

Both tree copies are the stock `1.1.7.0` images (`noz0_130` by sha256, `mcu0_140` by `cmp` with the rootfs file).
The main board's image is the
same kit's second board: the closed objects were compiled for it, and `mcu0_140` rebuilds byte-equal with them and
with `--ours`.

`build.sh BOARD WORK` reads the board's pins from `BOARD.board` (format version 1: the line `k2-board 1`, then each
of `STOCK`, `STOCK_SHA`, `CC_EPOCH`, `DEFCONFIG`, `VERSION_TIME` and `MUTANT_BYTE` once as `KEY=value`, each value
checked against its pattern by `board.sh`; anything else is refused). It caches the tree and toolchain under
`${K2_CACHE:-~/.cache/k2-open}/klipper`, checks each by its sha256 on every run, builds the image if it is
missing and checks its package list, then runs `make "$K2_DEFCONFIG" && make -j1` in a copy of the tree with the
patch applied, inside the image with `--network none`, the toolchain and shims read-only and `TZ=UTC`. Its check is
`cmp` with the tree's own `STOCK` file after checking its `STOCK_SHA`: for `noz0_130`,
`fw/F008/noz0_130_G30-noz0_021_000.bin`, whose sha256 is the stock `1.1.7.0` image's (the `fw/F012` copy is the same
file). Exit 0 identical, 1 different, 2 a setup failure. `build.sh --ours BOARD WORK` builds `src/*.c` here in place
of the closed objects (`ours.patch` removes the vendor `Makefile`'s copy rule for each); after it,
`python3 -I firmware/main_and_nozzle/objcmp.py WORK/tree/src/NAME.o WORK/tree/out/src/NAME.o` (NAME `z_align` or `prtouch_v3`)
is the per-object check, and `test_objcmp.sh OBJECT WORK` proves that tool by its mutants. `test_board.sh WORK`
proves the board reader by malformed copies and the version pin in the image's python.

`test_mutant.sh [--ours] BOARD WORK` proves the image check: `mutant.patch` turns the shutdown string "Invalid oid
type" (`src/basecmd.c`) into "Invalid oid typf", and the test passes only when `build.sh` exits 1 with `cmp`'s first
difference at the board's `MUTANT_BYTE`. For `noz0_130` that is byte 525 (`0x0800320c`, the header CRC); that image
differs in 1049 bytes: 2 in the header, 3 in `command_identify` (`0x080058a4`), 1044 in the dictionary and after it.
For `mcu0_140` it is byte 525 too (`0x0800320c`); that image is 30932 B against stock's 30948 B and differs in 19016
of the bytes both have.

## Why the patch

The ids of commands, responses and static strings follow the order in which the build reads the `src-y` units'
declarations. Stock's ids show z_align declared between `debugcmds.c` and `fan_check.c` (commands 13-17,
responses 88-89, static strings 17-19) and prtouch's encoders in the order of `prtouch_v3.o`'s own section. The
release declares z_align in `z_align_compile.c`, the last `src-y` entry, never reads `z_align.o`'s section, and
declares prtouch's encoders in another order. Built as released, the image is 30840 B and `cmp` fails: 37
command ids, 11 response ids and the static strings move, and the dictionary lacks z_align's three shutdown
strings.

`stock-src-order.patch` changes three lines: `z_align.c` enters `src-y` after `debugcmds.c` and `prtouch_v3.c`
replaces `prtouch_v3_compile.c`, so each prebuilt object links at that place and its own section is read (the
gd32 `Makefile` already has the rules that copy both objects into `out/src/`), and both `_compile.c` files and the
`CR_BUILD_OBJ` entries go. With only the z_align half the image is stock's size but three prtouch response ids stay
permuted; with both, `cmp` exits 0. See also `notes/issues/mcu_firmware.md`, "The public source gives
another image".
