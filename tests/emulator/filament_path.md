# The filament path in the emulated printer

`K2_BOOT_CFS=filament_a` puts a strand into slot A of the emulated box, `filament_acd` into A, C and D. The box's own program
then drives its motors, and a model (`renode/filament_path.py`) moves the strand: from the spool through the hub and the
tube, past the sensor at the head, into the extruder, under the cutter and out of the nozzle. What the box and Klipper see
are sensors, as on a printer. What happens on the bus is in the [guide to one filament
change](../../docs/cfs/tool_change.md).

## Two halves

```
 the box's process                                              the Klipper boards' process
 feeders A-D, hub motor --> strand moves --> hub sensor,        extruder steps, cutter lever
                                  |          buffer, wheel               |
                                  +------- filament at the head? ------->|  sensor PA11
                                  <------- how far has the extruder turned, was there a cut? --+
```

The two talk over a local network port, up to a thousand times a second, always with the latest value, and never wait for
each other. A lost message costs 50 ms. Both sides write once a second how late the other's messages come. In a valid run
that is some hundredths of a second.

## Lengths

All in millimetres along the path, counted from the start of the feeder. They are in `GEOMETRY` at the top of the model.

| Point | At | Where it comes from |
|---|---|---|
| feeder | 20 | assumed |
| hub sensor, hub motor | 150, 170 | assumed |
| sensor at the head | 1050 | assumed. A real tube is longer |
| extruder's gears | 1210 | chosen so that the box has 3 s from the sensor to the full buffer |
| cutter | 1243 | 33 behind the gears: with Creality's lengths a cut and an unload only work in a narrow range around it |
| nozzle | 1283 | assumed |
| slack in the buffer | 12 empty, 26 at rest, 40 full, 66 at most | chosen so that Creality's six pushes empty a full buffer |

One turn of the hub moves 2 mm, at full power 50 turns a second. A slot starts with its strand 10 mm behind the hub sensor,
where an unload leaves it.

## Rules

- A strand moves when the feeder or the hub pulls it, or the extruder's gears do. Between hub and gears the difference
  collects in the buffer, which has a switch at each end.
- The wheel turns with the strand at the hub. The box measures every length with it.
- A cut splits the strand at the cutter at the moment the lever's blade crosses. What is below stays in the nozzle until new
  filament pushes it out.
- Pulled back past the sensor without a cut, the strand hangs in the gears and the box's motor stalls: `key865`, as on a
  printer.
- Two slots in the hub block each other.

Not there: friction, heat, a soft or thick tip, a strand that breaks, a tangled spool, dust on a sensor.

## Making something go wrong

The model can hold a strand (`jam`), end a spool (`length`), block the tube at a place (`block_at`), let the wheel slip
(`wheel_slip`) and block the nozzle (`nozzle_block`). These are attributes of the model and its strands. `python3
tests/emulator/filament_path_selftest.py` uses each of them and shows what the box's sensors then report, without starting an
emulator. That is the quickest way to try an idea here.

## Checking a run

`python3 tests/emulator/filament_live_check.py <run>` judges one run with filament, Creality's or yours: every answer of the
box, the order of the steps, whether the buffer was refilled in time, where the strand was cut, and whether the model counted
as many extruder steps as Klipper sent. It says for each point `ok` or what is wrong.

`filament_gate.sh` runs it for both runs of a pair and then compares them.

`filament_path.log` has every event with its time: a feeder starts, a sensor changes, the buffer is full, the cut.
`rs485.log` has the box's side of the conversation.
