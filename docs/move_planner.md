# Move planner

Every line of G-code that moves something passes through the planner. It checks the move against the limits, decides how fast
the head may go around each corner, and cuts long moves into pieces that follow the measured bed. In open Klipper this is
Python in `toolhead.py`. Creality moved it into a compiled file, `klippy/mymodule/mymovie`, to save time on a slow processor.
Its source here is [`move.pyx`](../klipper/modules/mymodule/move.pyx).

"Move out of range" and "Extrude only move too long" on the screen come from its checks.

**If a Klipper add-on does not work on the K2 Plus, this is often why:** add-ons that build moves with Klipper's `Move` class
find another one here.

## How it works

```
 gcode_move --> bed_mesh --> toolhead.py --> mymovie: PyMove(), the queue, the lookahead --> trapq in c_helper.so --> steps
                   |                             ^
                   +-- PyMoveSplitter -----------+   pieces of one move, Z added
```

- **Lookahead.** The last move in the queue is planned to end at standstill. The next move lifts that, so the end of the
  queue stays open until enough moves follow.
- **Z** is slowed by a rule of Creality's: pure Z moves under 0.5 mm get at most 200 mm/s².
- **Bed mesh.** `PyMoveSplitter` looks at the height every `move_check_distance` and cuts the move where it changes by
  `split_delta_z`.
- `toolhead.py` keeps a list of the same moves beside the queue. The two have to stay in step, and nothing checks that.

## Interface

`toolhead.py`, `bed_mesh.py` and `c_helper.so` share memory with it by address. They write numbers into arrays and call a
function without arguments. It is written for the printer's 32-bit processor, some addresses are handled as 32-bit numbers.

| Name | Meaning |
|---|---|
| toolhead buffer, 14 numbers | limits, start, target, speed, and in the last place the answer |
| extruder buffer, 7 numbers | limits of the extruder, and the address of "is it hot enough?" |
| `PyMove()` | builds the move from the toolhead buffer and queues it if it is allowed |
| `Py_move_queue_flush_cal(count, lazy)` | plans the speeds and returns how many moves are final |
| `Py_move_queue_del(count)` | drops moves that have been handed on |
| `PyMoveSplitter` | cuts a move along the mesh |
| `Py_zmesh_calc_c(x, y, mesh)` | height of the bed at a point |
| `Py_get_monotonic()` | the clock of Klipper's reactor |

The answer in the toolhead buffer:

| Value | Meaning | What `toolhead.py` does |
|---|---|---|
| `0`, `1` | allowed: a move, or extrusion only | queues it |
| `-1` | no distance | nothing |
| `-2` | axis not homed | error "Must home axis first" |
| `-3` | outside the limits | reports "Move out of range" and continues |
| `-4` | nozzle too cold | warns, may pause |
| `-5`, `-6` | extrusion too long, too much plastic | error |

The [protocol notes](../notes/protocol/mymovie.md) have every place of the buffers and the layout of a move in memory, the
[decode notes](../notes/mymovie.decode.md) every formula with its order of operations.

## Change something

In [`move.pyx`](../klipper/modules/mymodule/move.pyx): `Move_Move` for the limits, `Move_calc_junction` for corners,
`move_queue_flush_cal` for the lookahead, `MoveSplitter` for the mesh. The layout of the buffers and of a move has to stay as
it is, or `toolhead.py` and `c_helper.so` read the wrong numbers.

**Watch out:** a mistake here can send the head anywhere. Compare first, then try it on the [emulated
printer](../tests/emulator/README.md).

## Bugs in Creality's version

[What goes wrong in the planner](../notes/issues/mymovie.md): nothing that costs a print. The source here does the same on purpose.

## Try it on a PC

This plans 27 sequences of moves with Creality's own file on its own Python, twice. For some minutes it prints nothing, then
it ends with `PASS: two stock runs identical, 27 scenarios`:

```bash
tests/klipper/mymovie_drive.sh
```

In the record it names, `== queue/lookahead` shows the start, cruise and end speed of each move, `== mesh/split` one move cut
along a bed. `mymovie_form.sh`, `mymovie_heap.sh` and `mymovie_trapq.sh` compare the rest, see
[testing](testing.md#compare-a-module-with-crealitys).
