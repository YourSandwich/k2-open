# CFS protocol

What travels between the printer and a CFS box (image `cfs0_050_G32-cfs0_000_153.bin`). Read from both programs and checked
by running them against each other in the emulator.

## Line and frame

RS485 at 230400 baud, 8N1, half duplex, on `/dev/ttyS5`. The host asks, the box answers. It never speaks first.

```
F7  addr  len  state  cmd  data...  crc
```

- `len` counts the bytes after itself, checksum included. Multi-byte numbers are big-endian.
- `state` is `FF` from the host and `00` for addressing. In a reply it is the result, see [below](#result-codes).
- `crc` is CRC-8 with polynomial `07` and start value 0, from `len` to the last data byte.
- Example: `F7 01 03 FF 0A 5C` asks box 1 for its state.

The bus is shared with the motors, the belt boards and the spool holder's reader: [the RS485 bus](../rs485.md).

## Finding a box

A box starts at address `FE` and forgets its address when it loses power.

| Command | To | Data | Meaning |
|---|---|---|---|
| `A1` | `FE` | `FE FE` | Who is new? A box answers after a random delay of 0 to 1000 ms |
| `A0` | `FE` | new address, 12-byte chip id | You are number n. The box answers three times, from the new address |
| `A2` | `01` to `04` | - | Still there? |
| `A3` | `01` to `04` | - | Who has this address? |

All four are answered with type (`01` CFS, `0A` CFS Pro), mode (`00` firmware runs, `01` bootloader) and the 12-byte chip id.
Creality's Klipper sends `A1` for as long as fewer than four boxes are connected. Each unanswered one blocks the bus for a
second.

## Commands

A slot is one bit: `01` A, `02` B, `04` C, `08` D, `00` none.

| Cmd | Data | What the box does | Reply data | Host waits |
|---|---|---|---|---|
| `02` | slots | reads the stored tag of each slot | text, `A:...;B:...;` | 2 s |
| `03` | slots | remaining filament | 4 bytes, `FF` unknown | 2 s |
| `04` | slot, `01` | idle. Also ends an error state | - | 2 s |
| `04` | slot, `00` | print: keeps the buffer filled while the extruder pulls | - | 2 s |
| `05` | - | buffer | `00` middle, `01` full, `02` empty | 2 s |
| `07` | `00` stop, `01` out, `02` back | runs the hub motor until told to stop, only when idle | - | 2 s |
| `08` | `00` slot sensors, `01` hub sensors | | slots with filament | 2 s |
| `0A` | - | state | [6 bytes](#state) | 5 lost replies |
| `0C` | - | stored mode | 1 byte | 2 s |
| `0D` | slots, `00` off, `01` on, `02` run, `03` tighten | preloading: pushes the strand to the hub and back, three times | - | 2 s, 300 s per slot for `02`, `03` |
| `0E` | `00` zero, `01` read | measuring wheel | millimetres as a 4-byte float. Feeding counts down | 2 s |
| `0F` | `00` allow, `01` block | tightening when a strand is put in | - | 2 s |
| `10` | slot, stage, millimetres | [feeds](#feeding-command-10) | | 15 s |
| `11` | slot, `00` or `01` | [pulls back](#pulling-back-command-11) | | 150 s |
| `14` | - | version and serial number | 3 + 19 characters | 2 s |
| `15` | - | self-check: memory, humidity, wheel, buffer, left and right tag reader | 6 bytes | 2 s |

The CFS Pro adds `18` and `19` for its dryer. Klipper also has `1A` and `1B` to pause and continue drying, but never sends
them, and the box does not answer them.

Other command numbers exist for the factory. Creality's Klipper never sends them and some write to the box's memory, so do
not try them out.

### Feeding, command `10`

| Stage | What happens | Ends |
|---|---|---|
| 0 | Other slots are pulled back from the hub. Then the slot's feeder and the hub push until the hub sensor sees filament, the wheel is checked, and the hub pushes on for 3.2 s | 7 s for the hub, 20 mm of wheel within 2 s |
| 4 | Answers at once, then runs up the tube until stage 6 | 3 m, 25 s, or no movement for 500 ms |
| 5 | Result of stage 4 so far, and the wheel reading | at once |
| 6 | The head has the filament: fill the buffer | 3 s |
| 7 | Push the given millimetres along with the extruder | 300 ms, at least half the length |

During stage 4 the box listens to stages 5 and 6 only. **Leave the line silent for 40 ms before each of them.** A question
that comes less than about 20 ms after another board's message is lost.

### Pulling back, command `11`

- `00`: the hub pulls until the buffer is empty, at most 5 s.
- `01`: hub and feeder pull until the hub sensor is free, at most 40 s plus 7 s.

### State

`0A` answers with six bytes: temperature in °C (signed), humidity in %, blocked motors, box state, slots with filament at the
hub, slots whose tag is used up. The box writes the used length onto Creality's own tags. Past 110 % of the spool's length,
as with a refilled spool, it marks the tag as used up, never sets that back, and gives the slot out as unknown. Klipper's
word for it is "scrap" (`2890`).

Box state: 0 idle, 1 preloading, 2 print, 3 feeding or pulling, 4 error, 5 factory test. In state 4 the result byte carries
the error until `04` idle.

After a spool was put in or taken out, the next `0A` answers with result `30` instead, and one byte per slot: 1 put in, 2
taken out, 3 ready.

## Result codes

| Code | Meaning | Klipper shows |
|---|---|---|
| `00` | done | |
| `01` | wrong length or value | `FS2834` |
| `02` | checksum wrong | sends again, 7 times at most |
| `03` | busy, or still in an error | `FS2840` |
| `05` | hub not reached in 7 s | `FR2835` |
| `08` | slot is empty | `FR2839` |
| `09` | wheel does not turn | `FO2838` |
| `0A`, `0C` | 25 s over, or no movement on the way | tries again, then `FR2836` |
| `0B` | 3 m pushed | `FB2844` |
| `0D` | buffer not full after 3 s | `FB2864` |
| `0E` | extruder does not take it | tries again, then `FO2837` |
| `13` | buffer not empty after 5 s | `FR2851` if the head still has filament |
| `14`, `19`, `1A` | hub not free, motor blocked, 40 s over | `FR2865`, or `FR2849` if the head is empty |
| `16`, `17` | nothing to pull back | `FR2839` |
| `18` | all four slots are empty: the answer to a pull back that names no slot | nothing, and nothing is wrong |
| `30` | no error: a spool was put in or taken out, one byte per slot follows ([State](#state)) | the slot on the screen changes |
| `50` | print: the filament has ended | `FR2839`, or the refill starts |
| `51` | print: fed 40 mm in 10 s and the buffer is still not full | `FB2846` |
| `52` | print: fed less than 5 mm in 10 s | `FB2847` |

Klipper also knows `15` (`FR2850`) and `22` (`FM2857`). Nothing in the box's firmware sends them.

**A result that Klipper does not know brings no message and no pause.** When it is the answer to a load, the print goes on
without filament, and Retry says nothing either. `master-server` notices it after about 40 seconds, because the measuring
wheel stands still, and pauses with `FO0528`, but only once in a print. The CFS never sends one in a load. The CFS Pro does:
`07`.

### Result codes of the CFS Pro

Read in its firmware `cfs6_236`. The numbers are those of the CFS, the reasons differ.

| Code | Meaning | Klipper shows |
|---|---|---|
| `01`, `03` | as the CFS. `03` also when the last movement still runs | `FS2834`, `FS2840` |
| `05` | hub not reached in 8 s | `FR2835` |
| `07` | **filament of another slot still stands in the hub** | nothing, see above. Free the hub, then load again |
| `08` | slot is empty | `FR2839` |
| `09` | the wheel turned less than 50 mm in 8 s | `FO2838` |
| `0A` | stage 6 took too long. The load itself answers `00`, only the state (`0A`) carries it | the print order after it gets `03`, `FS2840` |
| `0C` | the way up to the head failed: too slow, blocked, or the motor stalled four times | tries again, then `FR2836` |
| `13` | buffer not empty after 5 s | `FR2851` if the head still has filament |
| `14`, `19` | hub not free after 40 s, or its motor stalled four times | `FR2865`, or `FR2849` if the head is empty |
| `23` | the drawing in that `0D` `02` asked for took longer than 180 s. The box goes on with it | nothing. Look whether the slots show their filament, or put the spool in again |
| `26` | the spool's tag could not be read. This number stays inside the box | the slot shows its filament as unknown. Name it on the screen yourself |
| `30` | no error: a spool was put in, taken out, or its tag was read | the slot on the screen changes |
| `50` | the filament has ended while the box fed | `FR2839`, or the refill starts |
| `52` | print: the buffer was not filled again within 5 s | `FB2847` |

## A load and an unload

Slot B of box 1, everything goes well. The box answers each frame with result `00`.

```
load     F7 01 05 FF 04 00 01 90      idle
         F7 01 04 FF 08 00 DB         slot sensors: is there filament in B?
         F7 01 06 FF 10 02 00 00 7E   stage 0: to the hub and into the tube
         F7 01 06 FF 10 02 04 00 2A   stage 4: run
         F7 01 06 FF 10 02 05 00 3F   stage 5: how far? every 2 s
         F7 01 06 FF 10 02 06 00 00   stage 6: the head's sensor sees it, fill the buffer
         F7 01 06 FF 10 02 07 03 1C   stage 7: 3 mm along with the extruder
         F7 01 03 FF 05 71            buffer? repeat stage 7 while it is full
         F7 01 05 FF 04 02 00 BD      print: follow the extruder

unload   F7 01 05 FF 04 00 01 90      idle
         F7 01 05 FF 11 02 00 DF      pull until the buffer is empty, four times,
                                      the extruder pulls 10 mm after each of the first three
         F7 01 05 FF 11 02 01 D8      pull until the hub is free
```

## Where to read on

- The printer's side of all this: [`box_wrapper`](box_wrapper.md)
- The box's side as source: [`firmware/cfs/`](../../firmware/cfs/), start at `src/app_l3up/rs485_cmds.c`
- Addresses and evidence: [`notes/boards/cfs0_153.md`](../../notes/boards/cfs0_153.md),
  [`notes/cfs_feed.decode.md`](../../notes/cfs_feed.decode.md)
