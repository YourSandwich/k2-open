# CFS

A CFS box holds four spools. Up to four boxes can be connected to the printer. If a message of the CFS is on your screen, go
on here. How the box works and how to change it stands [further down](#how-it-works).

## Error on the screen

An error of the CFS pauses the print and parks the head. Those under **Only a message** below do not. When it pauses:

1. **Look at the nozzle.** As a rule it cools to 140 °C. After [FB2846](../errors.md#2846), [FB2847](../errors.md#2847),
   [FS2831](../errors.md#2831), [FS2840](../errors.md#2840) or [FR2839](../errors.md#2839) in an automatic refill it can stay
   as hot as in the flush: 270 °C with PLA and PETG, more with other kinds. Bed and chamber stay hot.
2. **Remove the cause.** Look for your number in the [tables below](#what-the-number-means). Each number has a longer entry
   with what to do and what not.
3. **Press the right button,** on the printer's screen, not in the app or in Creality Print: the box can keep its error
   there.

| What happened | Press |
|---|---|
| You are printing, and none of the rows below fits | **Retry.** The printer does the failed step again and goes on by itself |
| `FB2846` or `FB2847` came during a change of filament | [another way](../errors.md#2846), because Retry leaves out the rest of the flush there |
| `FS2831` | **neither, first [its own steps](../errors.md#2831).** It has no Retry, and Resume prints on without filament as long as a box is silent that the print needs |
| `FS2834`, `FS2840` or `TR2852` | **OK, then Resume,** after the steps of [2834](../errors.md#2834), [2840](../errors.md#2840) or [2852](../errors.md#2852). They have no Retry |
| The part is finished, only the filament could not be put away | **OK, then Stop.** Retry or Resume [leaves the nozzle at full heat](../../notes/issues/box_wrapper.md#retry-at-the-end-of-a-print-leaves-the-nozzle-at-full-heat) |
| You paused the print, and a load by hand failed | **OK.** Retry would go on with the print by itself |
| You stopped the print, or nothing prints | **only OK,** never Retry on an old message: it leaves the nozzle hot |

**Answer each message before you load filament again.** A touch beside the message only hides it. As long as it is open, a
load or an unload only heats the nozzle, which then [stays as hot as its filament
needs](../../notes/issues/box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot). That is 220 °C with PLA,
250 °C with PETG and more with other kinds. If the message is gone already, type `BOX_ERROR_CLEAR` into the console of
Fluidd.

**OK and then Resume can leave the change out.** It loads the new filament only when the head is empty.

- **Is there still filament in the head,** the printer leaves the change out and does not say so. It prints on in the old
  colour, or without filament.
- **An empty print** is noticed after about 40 seconds ([`FO0528`](../errors.md#528)), but only once in a print.
- **After `FO2845`** it leaves out the rest of the flush.

### What the number means

In `klippy.log` the number is 2000 lower: `FR2865` is `key865`. There the first value is the box, the second the slot.

**Loading**

| Screen | What happened | What to do |
|---|---|---|
| [`FR2839`](../errors.md#2839) | The slot is empty, or it ran out and no other slot has the same material and colour | Put in a new spool |
| [`FR2835`](../errors.md#2835) | Filament did not reach the hub in the box within 7 s | Look for a blocked spool or a kink before the hub. Cut the tip straight |
| [`FO2838`](../errors.md#2838) | It passed the hub but moved less than 20 mm in 2 s | Check that the spool turns and the tube behind the box is free |
| [`FR2836`](../errors.md#2836) | It left the box but never reached the head. Three automatic retries failed | Look for a kink or a broken piece in the tube |
| [`FB2844`](../errors.md#2844) | The box pushed 3 m and nothing arrived | Check the tube fittings at the box and the head |
| [`FO2837`](../errors.md#2837) | It reached the head but the extruder gear did not take it | Look for a broken piece above the gear, or a clog |
| [`FB2864`](../errors.md#2864) | The buffer did not fill within 3 s | Check the buffer for a stuck slider |

**Cutting**

| Screen | What happened | What to do |
|---|---|---|
| [`TC2856`](../errors.md#2856) | The cutter is not in its rest position, or not fitted | Free it until its lever springs back, then Retry |
| [`TC2841`](../errors.md#2841) | The cutter did not spring back after three strokes | The same. The filament may still hold the blade |

**Unloading**

| Screen | What happened | What to do |
|---|---|---|
| [`FR2865`](../errors.md#2865) | The box cannot pull the filament back, and it is still in the head | Heat the nozzle, check the cut, pull the strand out by hand. See [Retry does nothing](#retry-does-nothing) |
| [`FR2849`](../errors.md#2849) | The same, but the head is already empty | Look for a thick or bent tip in the tube and at the hub |
| [`FR2851`](../errors.md#2851) | The box pulled for 5 s and the extruder did not let go | Usually a failed cut. Heat the nozzle and pull the strand out |
| [`TR2863`](../errors.md#2863) | The box has its filament back, but there is still some in the head | A piece broke off. Heat the nozzle and take it out |
| [`FR2848`](../errors.md#2848) | Filament at the hub, but the slot behind it is empty | A piece broke off in the box. Pull it out at the hub |
| [`TR2852`](../errors.md#2852) | Filament in the head, but no slot is loaded | Take out the filament of the spool holder, or the broken piece. Then OK, then Resume |

**Printing**

| Screen | What happened | What to do |
|---|---|---|
| [`FO2845`](../errors.md#2845) | A flush ran, but the box measured less than 10 mm of filament | The nozzle is clogged. Heat it to the hotter of the two materials and push until it flows |
| [`FB2846`](../errors.md#2846) | The extruder uses more filament than the box delivers | Free the filament **before** you press Retry: otherwise the printer waits without end and Stop does nothing either |
| [`FB2847`](../errors.md#2847) | The box tried to feed for 10 s and moved less than 5 mm | The spool is tangled |

**Connection to the box**

| Screen | What happened | What to do |
|---|---|---|
| [`FS2831`](../errors.md#2831) | The box does not answer | Do not press Resume. Switch the printer off, check the cable, switch it on: [all steps](../errors.md#2831) |
| [`FS2840`](../errors.md#2840) | The box was busy or still in an error state | Wait until it stands still and look at the colour in the tube at the head. The right one: OK, then Resume. Another one: switch the printer off and on, then "Resume printing". The change is **not** repeated |
| [`FS2834`](../errors.md#2834) | The box rejected a command | Head empty: OK, then Resume. Filament in the head: switch the printer off and on, then "Resume printing". If it comes back every time, update printer and box |

**Only a message**

The print continues after these:

| Screen | What it is about |
|---|---|
| [`FS2843`](../errors.md#2843) | the tag of a spool cannot be read. Set the material by hand |
| [`FH2853`](../errors.md#2853) | humidity sensor |
| [`FS2858`](../errors.md#2858) | memory |
| [`FB2860`](../errors.md#2860) | buffer. **If it stays, the next change of filament stops,** with `FR2851` or `FB2864` |
| [`FS2861`](../errors.md#2861), [`FS2862`](../errors.md#2862) | tag readers |
| [`FO2859`](../errors.md#2859) | the measuring wheel. **It stops the print later:** at the next change of filament, with `FR2849` |

`FT2870` to `FV2875` belong to the dryer of the CFS Pro. **The side it names can still have 85 °C inside,** even when the
sign for hot is dark.

[`2890`](../errors.md#2890), the tag of a spool is used up, pauses a print. Choose material and colour by hand, then press
Resume. It has no Retry.

### Retry does nothing

If `CM2784` came right before `FR2865`, the first Retry stops without a message and the screen offers no second one. This is
a bug in Creality's module.

1. Free the strand.
2. Press Retry once.
3. Send `BOX_TNN_RETRY_PROCESS` from the Klipper console. The head moves.

Switching the printer off and on and then "Resume printing" works too.

After a failed change that you cancelled, switch the printer off and on before the next print. Otherwise its first flush is
cut short and the load button does nothing.

### Wrong temperature after a Retry

When a change between two materials fails and Retry completes it, the print can continue at the **old** material's
temperature until the next change. Check the nozzle temperature after every Retry and correct it on the screen.

### `FO2845` can be seen coming

`klippy.log` has the box's wheel reading before and after each portion of a flush, as `last_measuring_wheel`. Compare the
reading at the start of one change with the one at the end of the change before: that is how far the new strand moved while
it was loaded. In two prints that ended with `FO2845` this distance got shorter with every change, in a clean print it did
not. If it falls, clean the nozzle before the next long print.

## How it works

Two programs share the work, over the printer's RS485 bus:

- **The box** moves filament with its own motors and sensors, and reads the tags of the spools in its slots.
- **Klipper's `box_wrapper` module** tells it which slot to move, and does the cutting, heating and flushing.

| Page | About |
|---|---|
| [Tool change](tool_change.md) | one change, step by step |
| [Protocol](protocol.md) | every message between printer and box |
| [`box_wrapper`](box_wrapper.md) | options, commands, errors |
| Known issues | what goes wrong, and what to do: [on the printer's side](../../notes/issues/box_wrapper.md), [in the box](../../notes/issues/cfs_firmware.md) |

## Change something

Everything on the printer's side is in [`klipper/modules/box_wrapper.py`](../../klipper/modules/box_wrapper.py) and in
`[box]` of `box.cfg`. An update by Creality replaces `box.cfg`, but not your `box_wrapper.py`: [take it out
before](../updates.md#before-an-update).

| You want to change | Where |
|---|---|
| flush length | `Tn_extrude`, `flush_multiplier`, `diff_material_type_min_flush_len` in `[box]`; `get_flush_len` in the module. During a print the slicer's table decides, see [flush volume](../flush_volume.md) |
| flush temperature | `get_flush_temp`, `get_flush_max_temp`, `check_flush_temp_and_extrude` |
| where and how the nozzle is wiped | `clean_*` and `extrude_pos_*` in `[box]`; `nozzle_clean` |
| the cut | `cut_pos_x`, `cut_velocity` in `[box]`; `move_to_cut`. `cut_pos_x` is also the lower limit of the X axis |
| what happens during unload and load | `box_retrude_material`, `box_extrude_material` |
| the order of a whole change | `Tn_action` |
| what Retry repeats | `Tnn_retry_process` |
| which slot takes over when a spool runs out | `material_auto_refill` |
| how fast and how long the box pushes | only its firmware, [`firmware/cfs/`](../../firmware/cfs/) |

**Watch out:** these methods move the head, extrude and heat, some of them from a background callback while other G-code
runs. Try a change on the [emulated printer](../../tests/emulator/README.md) first. It runs the real CFS firmware.

## Write your own host or box

[protocol.md](protocol.md) has the frames, every command, the timing, and a complete load and unload. The short version:
230400 baud, 8N1, half duplex, and the box never speaks first. The host gives it an address, then asks for its state every
few seconds. A load is stages 0, 4, 5, 6 and 7 of command `10`, an unload is command `11` twice.

## The firmware of the box

[`firmware/cfs/`](../../firmware/cfs/README.md) has the source of the box's own program: feeding, buffer, tags, display, bus.
**Do not write the image to your box.** If a write breaks off, there is no known way to save it, and [the way
back](../../firmware/cfs/image/README.md#the-way-back) takes more than Creality's file.
