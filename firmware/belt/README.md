# Belt tension boards

**Risk:** if the board reports a wrong force, the printer tightens the belt on and on. Some printers have another
kind of board, `bet2`. This firmware is not for them, and none of Creality's updates has a file for it.

**Way back:** none, once a board reports no valid version. Creality's updater skips it from then on, also when it is forced.

Two small boards measure how tight the belts of X and Y are, and pull them tighter with a motor each. Klipper runs the loop:
read the force, move a little, read again, until the belt pulls with about 140 N.

`BELT_TENSION` tightens both belts. It homes X and Y first if they are not homed. **It never loosens a belt that is too
tight.**

## Error on the screen

| Number | What happened |
|---|---|
| 2712, 2713 | the board of X, of Y does not answer |
| 2714, 2715 | its gauge is not calibrated |
| 2716, 2717 | an impossible force |
| 2718, 2719 | not tight enough after 200 rounds |
| 2720, 2721 | the calibration is zero |

[What to do](../../docs/errors.md#belt-tension).

## How it works

```
 read force --> below 98 % of the target? -- yes --> slider a little tighter --> read again
                        | no, or 200 rounds done
                        v
      after the 1st and 2nd pass:  motors X and Y run back and forth to settle the belts, then the next pass
      after the 3rd pass:          tight enough     --> the slider's position is written to the board
                                   200 rounds done  --> 2718, 2719
```

A step is 12 units at most. It gets smaller as the force comes near the target, and smaller again after 40, 50, 70 and 110
rounds, down to 1.

The loop is in `belt_mdl.py`, an open file of Creality's Klipper, with its tolerance of 2 %. The target of 140 N is in the
macro `BELT_TENSION` of `gcode_macro.cfg`. `ch_best_n` and `ch_best_error` in `[belt_mdl mdlx]` and `[belt_mdl mdly]` only
change the test.

| Command | What it does |
|---|---|
| `BELT_TENSION`, `BELT_TENSION AXES=X` | tightens |
| `BELT_MDL_INFO MDL_NAME=mdlx` | shows version, calibration and force |
| `BELT_MDL_TEST MDL_NAME=mdlx` | is the force within the tolerance? The web call `belt_mdl_test` does the same |
| `BELT_MDL_CALI` | calibrates the gauge, once, **without a belt**. It overwrites the board's calibration |

## The board

A WCH CH32V003 at 48 MHz with 2 KB of memory, a strain gauge with a CS1237 converter, and a slider with a small stepper. It
is on the [RS485 bus](../../docs/rs485.md) at address `21` for X (`mdlx`) and `22` for Y (`mdly`). A strap on the board
decides which. It does no regulation of its own and answers only its own address.

| Command | Meaning |
|---|---|
| `00` | version. Answers `01 02 03 04`: hardware 1.2, software 3.4 |
| `02`, `04` | read, write the calibration: three numbers, the slider's position and the gauge at two known forces |
| `06` | the last reading of the gauge, a raw number |
| `08` | move the slider, direction and distance. The answer comes before the move |

Creality's image is `fw/F008/belt/bet0_023_C03-bet0_000_001.bin`, 6,560 bytes. Some printers have boards of another kind,
`bet2`, for which no release has a file. The build gives the same bytes:

```bash
firmware/belt/build.sh MRS_Toolchain_Linux_X64_V240.tar.xz \
  ~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/F008/belt/bet0_023_C03-bet0_000_001.bin
```

[docs/building.md](../../docs/building.md#the-other-boards) says where to get the compiler.

## Bugs in Creality's version

[What goes wrong with the belts](../../notes/issues/belt_mdl.md), the worst first, with what you can do about it. The source
here does the same on purpose.

## Notes

[Commands, timing and wiring](../../notes/belt_mdl_firmware.md), [short map of the image](../../notes/boards/bet0_001.md)
