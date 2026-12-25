# Flush volume

Between two colours the old one has to be pushed out of the nozzle. How much, the printer takes from the slicer's table in
the G-code file, or from a formula of its own.

**Whole numbers only.** With one decimal number in the table of OrcaSlicer or Bambu Studio the file does not print: it stands
at 0 %, and every print after it is refused until the printer is switched off and on.

## Why your slicer's numbers seem to do nothing

OrcaSlicer writes its table already multiplied, with the multiplier beside it, and the printer multiplies once more. At 0.3 a
cell counts for 9 %, so nearly every change between two materials ends at the minimum of 370 mm. To get 450 mm from one
material to another, the number in the **file** has to be 450 x 2.4 / 2 / 0.3 = 1800 mm³.

Creality Print writes its table as you set it, so its files are multiplied once, as meant.

## Which length is used

```
 in a print, and the slot before is known?
     | yes                                     | no
     v                                         v
 table in the file? -- no -------------> both colours known? -- no --> 140 mm (Tn_extrude)
     | yes                                     | yes
     v                                         v
 length = table value / 2.4             length = (formula + nozzle_volume) / 2.4
          x multiplier in the file               x flush_multiplier in [box]
     |                                         |
     +--------------------+--------------------+
                          v
    different kind of material?   yes: double it, at least 370 mm
                                  no:  at least 160 mm
```

Two materials are of a different kind if neither name is part of the other (`PLA` and `PETG`), or if their temperatures lie
more than 10 °C apart. `PLA` and `PLA-CF` count as the same if their temperatures are close.

## Is 370 mm too much?

From PLA to PETG it can be too little. Three test prints with layers of 0.08 mm ran on a changed module that first pushes the
old filament out with 76 mm at 235 °C:

| After that | Result |
|---|---|
| 294 mm at 250 °C, 370 mm in all | the PETG crumbled |
| 370 mm at 250 °C | clean |
| 370 mm at 235 °C | fine hairs |

That is one print each.

## Change something

In `[box]` of `box.cfg`:

| Option | Creality's value | Meaning |
|---|---|---|
| `Tn_extrude` | 140 | length in mm if a colour is not known |
| `flush_multiplier` | 1 | scales the result of the formula, not the slicer's table |
| `nozzle_volume` | 183 | added to the result of the formula |
| `box_first_clean_length`, `box_need_clean_length` | 90, 70 | their sum is the smallest flush. **Never set `box_need_clean_length` to 0:** cutting the flush into portions then never ends |
| `diff_material_type_min_flush_len` | 370 | smallest flush between two kinds of material |

`BOX_GET_FLUSH_LEN SCV=FF0000 TCV=00FF00` prints volume and length for two colours. Leave out the `#`, it starts a comment.
`BOX_SHOW_FLUSH_LIST FLUSH_LENGTH=400` prints how a length is divided into portions.

The decision is in `get_flush_len` of [`box_wrapper.py`](../klipper/modules/box_wrapper.py). The [spool
holder](spool_holder.md) uses the same formula.

## The formula

The formula is in `c_helper.so`. For two colours it gives a number from 60 to 688, larger the more the old colour would show
in the new one. Black to white is 560, white to black 80.

It compares how far the two colours lie apart on a colour wheel and how much lighter the new one is. Going to a lighter
colour counts `560 x difference^0.7`, going to a darker one `80 x difference`. In C it is `int get_flushing_volume(rgb_t
source, rgb_t target)`, a colour being three bytes: red, green, blue. For equal results the mix of single and double
precision has to be copied too.

It comes from Bambu Studio's `FlushVolCalc.cpp`. That is why
[`filament_change.rs`](../klipper/chelper/src/filament_change.rs) is under AGPL-3.0, see [origins](origins.md).

## Bugs in Creality's version

[What goes wrong with the CFS and its flush](../notes/issues/box_wrapper.md), the worst first, with what you can do about it.
The source here does the same on purpose.

## Try it on a PC

This asks Creality's own `c_helper.so` for red to green. The output has `flush_volume: 443, nozzle_volume: 183` and
`flush_len: 260.833333`. For other colours, change `SCV` and `TCV` of the case `both` in the scenario file:

```bash
tests/harness/run.sh tests/harness/drive.py box_wrapper stock tests/klipper/box_wrapper_scenarios_g5.py \
  MultiColorMeterialBoxWrapper.cmd_get_flush_len/both
```

`tests/klipper/filament_change_diff.sh` compares the formula with Creality's for 1,235,848 pairs of colours. Run
[`./build.sh`](building.md) once before. Each step of the formula with its precision is in the
[notes](../notes/filament_change.decode.md).
