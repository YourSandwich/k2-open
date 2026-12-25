# Spool holder: known issues

This is how Creality's printer behaves with filament from the holder at its back, without a CFS, and with the reader for the
tags there.

**Worth knowing first:**

<!-- first: filament_rack_wrapper-3 filament_rack_wrapper-2 filament_rack_wrapper-1 -->
1. [Without a kind set, the spool holder's filament flushes too
   cold](#without-a-kind-set-the-spool-holders-filament-flushes-too-cold). Set the filament of the spool holder on the screen
   before you flush or print.
2. [Filament changed by hand is flushed as the old one](#filament-changed-by-hand-is-flushed-as-the-old-one). Load and unload
   on the screen, not by hand. Tell the screen when you did it by hand.
3. [A tag that the printer does not know leaves the old filament set](#filament_rack_wrapper-1). Set the filament of the
   spool holder on the screen.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
<!-- end of the words -->

<!-- issues: filament_rack_wrapper rfd0 -->

## These can cost you a print

They happen without any fault.

### Without a kind set, the spool holder's filament flushes too cold

- **What you see:** Filament of an unknown kind is flushed at 220 °C and with about 14 mm3/s. That is too cold for ABS or
  PETG and far too fast for TPU: the extruder grinds or the nozzle clogs. A change to or from it gets the short flush, so the
  old material stays in the nozzle.
- **When:** Always, when the kind at the spool holder is not set.
- **What to do:** Set the filament of the spool holder on the screen before you flush or print.

<details><summary>For programmers: filament_rack_wrapper-3, filament_rack_wrapper-4</summary>

- **Where:** [`filament_rack_wrapper.py:76`](../../klipper/modules/filament_rack_wrapper.py#L76),
  [`filament_rack_wrapper.py:281`](../../klipper/modules/filament_rack_wrapper.py#L281)
- **How to mend it:** Do not flush an unknown kind, ask for it (5 lines).
- **In a program of your own:** No heating and no flush without a known material; the slowest safe speed as fallback.

**A change to or from an unknown kind gets the short flush** (filament_rack_wrapper-4)

- **What you see:** A change to or from an unknown kind of filament gets the short flush, as if both were the same, so the
  old material stays in the nozzle.
- **When:** Always, when one of the two kinds is not set.
- **Where:** [`filament_rack_wrapper.py:345`](../../klipper/modules/filament_rack_wrapper.py#L345)
- **How to mend it:** Take the long flush when one kind is unknown (1 line).
- **In a program of your own:** Unknown counts as different.

</details>

### Filament changed by hand is flushed as the old one

- **What you see:** The printer believes that the filament of the last flush is still in the nozzle, also when you changed it
  by hand. The next change heats and flushes for the wrong material.
- **When:** At times: after filament was pulled or pushed by hand.
- **What to do:** Load and unload on the screen, not by hand. Tell the screen when you did it by hand.

<details><summary>For programmers: filament_rack_wrapper-2</summary>

- **Where:** [`filament_rack_wrapper.py:475`](../../klipper/modules/filament_rack_wrapper.py#L475)
- **How to mend it:** Forget the material when the filament sensor sees it leave (8 lines).
- **In a program of your own:** The nozzle's content follows the sensor; when it is not sure, ask on the screen before
  heating.

<!-- text: filament_rack_wrapper-2 -->

What is in the nozzle is written down only when a flush has ended, the rack's (line 475) or the CFS's
(`box_wrapper.py:3858`). The note is a file, so it survives switching off. Filament that was changed by hand leaves it
as it was. The next change heats for the cut, the pulls and the flush by the noted material, and also decides by it
whether two kinds of material meet. A load or an unload with a flush from the screen puts it right.

**Tried on a PC** with Creality's `box_wrapper`: with PETG noted the nozzle goes to 250 °C for the cut, with PLA noted to 220 °C,
whatever is in the head. The flush after it is read in the code.

<!-- end of the text -->

</details>

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="filament_rack_wrapper-1"></a>**A tag that the printer does not know leaves the old filament set.** Set the
  filament of the spool holder on the screen.
- <a name="filament_rack_wrapper-5"></a>**Between PLA and PLA-CF, or PET and PETG, the flush is too short.** Flush once more
  by hand after a change between two such kinds.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A tag that the printer does not know leaves the old filament set (filament_rack_wrapper-1)</summary>

- **What you see:** A spool with a tag that is not in the printer's filament list counts as no new spool. The holder keeps
  the filament that was there before, with its temperatures.
- **When:** Always, with filament the list does not know.
- **Where:** [`filament_rack_wrapper.py:183`](../../klipper/modules/filament_rack_wrapper.py#L183)
- **How to mend it:** Set the holder to "unknown" and tell the screen (6 lines).
- **In a program of your own:** An unknown tag is shown as unknown, with the question what it is.

</details>

<details><summary>Between PLA and PLA-CF, or PET and PETG, the flush is too short (filament_rack_wrapper-5)</summary>

- **What you see:** PLA and PLA-CF, PET and PETG, PP and PPS count as the same material.
- **When:** Always, with such a pair whose temperatures lie within 10 degrees.
- **Where:** [`filament_rack_wrapper.py:347`](../../klipper/modules/filament_rack_wrapper.py#L347)
- **How to mend it:** Compare the whole names (1 line).
- **In a program of your own:** Flush by a table of pairs that says how much each change needs.

<!-- text: filament_rack_wrapper-5 -->

**Material families count as the same type (low)**

**How likely:** always, with such a pair. **You notice:** a shorter flush than between two different materials.

`is_different_type_material` compares types by substring containment: `PLA`
and `PLA-CF`, `PET` and `PETG`, `PP` and `PPS` are "the same" unless their
nozzle temperatures differ by more than 10 (S
`FilamentRackWrapper.is_different_type_material/substring_diff_10`,
`/substring_diff_11`). The flush then uses the shorter `extrude` length.

<!-- end of the text -->

</details>

</details>

## Annoying, but the print goes on

- <a name="filament_rack_wrapper-6"></a>**A change at the spool holder does not notice that you cancelled.** Wait until the
  nozzle is hot. When nothing happens for minutes, switch the printer off and on.
- <a name="filament_rack_wrapper-7"></a>**A note about the filament that was edited by hand stops the start.** Do not edit
  the file. Delete it when the printer does not start because of it.
- <a name="filament_rack_wrapper-8"></a>**The number of flushes for the spool holder cannot be set.** Leave this setting out.
- <a name="rfd0-1"></a>**The spool holder still shows a spool that you took off.** Set the material by hand on the screen
  after you change to a spool without a tag.
- <a name="rfd0-2"></a>**A disturbed message can stop the tag reader.** Switch the printer off and on.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A change at the spool holder does not notice that you cancelled (filament_rack_wrapper-6)</summary>

- **What you see:** It waits for the nozzle without a limit and does not look whether you cancelled. With a target below the
  limit for extruding it waits for ever and gives no reason.
- **When:** At times: cancelled while the nozzle heats. For ever only with commands by hand.
- **Where:** [`filament_rack_wrapper.py:359`](../../klipper/modules/filament_rack_wrapper.py#L359)
- **How to mend it:** End the wait on a cancel, and after a time limit (4 lines).
- **In a program of your own:** Every wait can be cancelled and has a limit; there is one function for it.

<!-- text: filament_rack_wrapper-6 -->

**`quickly_wait_heating` has no timeout (medium)**

**How likely:** by hand: a target that is too low for the extruder. **You notice:** the printer waits, takes no
commands and gives no reason.

The wait for the nozzle to reach `target +- 10` with `can_extrude` polls every
0.5 s until shutdown. A target the heater never reaches (or one below
`min_extrude_temp`) holds the G-code command forever (S
`FilamentRackWrapper.quickly_wait_heating/shutdown_while_cold`).

<!-- end of the text -->

</details>

<details><summary>A note about the filament that was edited by hand stops the start (filament_rack_wrapper-7)</summary>

- **What you see:** The printer does not start when the file about the filament in the nozzle has another form than expected,
  until somebody deletes it. A file that breaks off is written anew.
- **When:** By hand: somebody edited the file.
- **Where:** [`filament_rack_wrapper.py:33`](../../klipper/modules/filament_rack_wrapper.py#L33)
- **How to mend it:** Check the file's form, and write a new one beside the old before replacing it (6 lines).
- **In a program of your own:** State files are replaced whole, and a bad one is set aside with a message.

<!-- text: filament_rack_wrapper-7 -->

**A malformed `remain_material_data.json` stops klippy (medium)**

**How likely:** after a fault or by hand: a damaged or edited file. **You notice:** Klipper does not start until the
file is removed.

`RemainMaterial.init` reads the file outside any `try` once it has parsed:
`{"remain_material": {}}`, a `remain_material` that is `null` or a string, or
a top-level list, string or number raise out of
`FilamentRackWrapper.__init__`, so klippy fails at config load (S
`RemainMaterial.init/material_*`, `/top_*`). A file that does not parse is
overwritten with defaults instead (S `/corrupt`).

<!-- end of the text -->

</details>

<details><summary>The number of flushes for the spool holder cannot be set (filament_rack_wrapper-8)</summary>

- **What you see:** The printer refuses to start with this setting, because it is read as two different numbers.
- **When:** By hand: the setting in its configuration.
- **Where:** [`filament_rack_wrapper.py:80`](../../klipper/modules/filament_rack_wrapper.py#L80)
- **How to mend it:** Read the flush length under its own name (1 line).

<!-- text: filament_rack_wrapper-8 -->

**`max_temp_flush_times` cannot be configured (medium)**

**How likely:** by hand. **You notice:** Klipper does not start, whatever value you give.

`FilamentRackWrapper.__init__` reads the key twice:

- `getfloat('max_temp_flush_times', default=370, minval=300, maxval=1000)`
  into `diff_material_type_min_flush_len`;
- then `getint('max_temp_flush_times', default=3, minval=0, maxval=10)` into
  `max_temp_flush_times`.

No value satisfies both. `3` fails the first read (`key252 ... must have
minimum of 300`), and `370` fails the second (`key253 ... must have maximumof
10`), so klippy refuses to start with any `max_temp_flush_times` in
`[filament_rack]` (`filament_rack_wrapper.surface.md`). *Inference*: the first
read was meant to be `diff_material_type_min_flush_len`, as in `box_wrapper`,
so that value cannot be configured for the rack either.

<!-- end of the text -->

</details>

<details><summary>The spool holder still shows a spool that you took off (rfd0-1)</summary>

- **What you see:** The reader keeps the last tag it saw and reports it on. It forgets it only when it reads the next one
  badly. Klipper keeps the old material and colour.
- **When:** Always, after a spool with a tag was taken off.
- **Where:** [`rfid.c:195`](../../firmware/rfid/src/rfid.c#L195)
- **How to mend it:** Forget the tag when several readings in a row find none (4 lines).
- **In a program of your own:** What the screen shows is what lies there now.

<!-- text: rfd0-1 -->

**The program of the tag reader**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| The board goes on reporting the last spool after it was taken off. It forgets a tag only when a later read fails halfway, so Klipper keeps the old material and colour | always. The rack shows the old spool after you took it off | `0x080064a8` | read; one step of it is an inference |
| The length byte of a frame is not checked against the buffer, so a disturbed frame can damage the receiver's state | after a fault: a disturbed message. The reader may stop answering | - | read |
| Every reply says it comes from address `11`, whatever address it was built for. The board has no other | always. Nothing | `0x08006020` | read |
| A reply is sent from inside a timer interrupt and holds the board for about 2 ms. Reading tags waits for it | always. Nothing | `0x08006020` | read |
| All 22 log messages are put together and then thrown away. They and what they need are 18 % of the program | always. Nothing | `0x0800741c` | read |
| For a very short time after the start an interrupt would run the bootloader's code | not known. Nothing | `0x08003f7c` | read |

<!-- end of the text -->

**The spool holder still shows a spool that you have taken off** (master-server-42)

- **What you see:** The spool holder keeps the data of the last spool with a tag, also after you have taken it off.
- **When:** Always.
- **Where:** [`rackMaterial.cpp:12`](../../programs/master_server/Control/MultiColor/rackMaterial.cpp#L12)
- **How to mend it:** Reset it when the sensor says empty (6 lines).
- **In a program of your own:** An empty holder is shown as empty.

</details>

<details><summary>A disturbed message can stop the tag reader (rfd0-2)</summary>

- **What you see:** The reader believes the length that a message claims. A damaged message can upset it so that it answers
  no more.
- **When:** After a fault: a disturbance on the cable.
- **Where:** [`proto.c:206`](../../firmware/rfid/src/proto.c#L206)
- **How to mend it:** Compare the length with the place there is (2 lines).
- **In a program of your own:** A damaged message is dropped, and the next one is read.

</details>

</details>

## Harmless

- <a name="filament_rack_wrapper-9"></a>**The filament list is read from the disk again and again.**
- <a name="rfd0-3"></a>**Half a record can go out while a new tag is being read.**
- <a name="rfd0-4"></a>**The tag reader puts together messages that nobody gets.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The filament list is read from the disk again and again (filament_rack_wrapper-9)</summary>

- **What you see:** The whole list is read for every single question, up to ten times for one flush.
- **When:** Always.
- **Where:** [`filament_rack_wrapper.py:255`](../../klipper/modules/filament_rack_wrapper.py#L255)
- **How to mend it:** Keep the list and read it again only when the file changed (8 lines).
- **In a program of your own:** One material service that spool holder, CFS and screen share.

</details>

<details><summary>Half a record can go out while a new tag is being read (rfd0-3)</summary>

- **What you see:** The reader clears its record before it reads the next tag, but still calls it good. A question in that
  moment gets zeros or half of the new record. Klipper finds no such filament in its list and asks again.
- **When:** Rare: a question in the few hundredths of a second in which a tag is read.
- **Where:** [`rfid.c:23`](../../firmware/rfid/src/rfid.c#L23)
- **How to mend it:** Mark the record as not valid before it is cleared (1 line).
- **In a program of your own:** A record is swapped in whole, or not at all.

</details>

<details><summary>The tag reader puts together messages that nobody gets (rfd0-4)</summary>

- **What you see:** All 22 messages for a log are made and then thrown away. They and what they need are a fifth of its
  program. Each answer also stops the reading of tags for about 2 ms.
- **When:** Always.
- **Where:** [`main.c:8`](../../firmware/rfid/src/main.c#L8), [`proto.c:164`](../../firmware/rfid/src/proto.c#L164)
- **How to mend it:** Leave the messages out of the program (1 switch).

</details>

</details>
<!-- end of the issues -->

## For programmers

`filament_rack_wrapper` is the part of Klipper for the holder. Creality ships it without source. The module in this
repository does the same as Creality's, on purpose. `rfd0` is the program of the tag reader (`rfd0_010_G21-rfd0_000_010`),
described in `notes/boards/rfd0_010.md`. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.
Paths begin in `notes/`.

<details><summary>More that was found, without a line in the list</summary>

**The `addr` option does nothing (medium)**

**How likely:** by hand. **You notice:** your value has no effect.

`__init__` reads `getint('addr', default=17)` into `self.addr`, and no method
reads it: `send_data` builds its request with the literal address `b'\x11'`
(17). Setting `addr` changes nothing on the bus
(`filament_rack_wrapper.decode.md`, `send_data`; D `n_addr` only in `__init__`
and the module init; S `FilamentRackWrapper.send_data/reply_valid`,
`FilamentRackWrapper.__init__/addr_18`).

**The `need_clean_length` option does nothing (low)**

**How likely:** by hand. **You notice:** your value has no effect; one above 200 is refused.

`__init__` reads `getint('need_clean_length', default=70, minval=0, maxval=200)`
and no method reads `self.need_clean_length` (D `n_need_clean_length` only in
`__init__` and the module init; `filament_rack_wrapper.decode.md`). The bounds
still reject an out-of-range value (S
`FilamentRackWrapper.__init__/need_clean_length_201`).

**A `NaN` or `Infinity` speed in the database raises (low)**

**How likely:** by hand: an edited database. **You notice:** the flush of the rack stops with an internal error.

`get_material_target_speed` formats the found speed with `'%d'` outside its
`try`, so a non-finite `filament_max_volumetric_speed` raises out of the
getter, after the console echo (S
`FilamentRackWrapper.get_material_target_speed/speed_nan`,
`/speed_infinity_str`).

**The last flush segment compares temperatures differently (low)**

**How likely:** always, when both temperatures are equal. **You notice:** nothing.

`cmd_filament_rack_flush` passes `max_temp` when `remain_temp >= current_temp`
for every segment but the last, and only when `remain_temp > current_temp` for
the last. With equal temperatures the segments get different temperature
arguments (S `FilamentRackWrapper.cmd_filament_rack_flush/equal_temps_two`).

**`max=True` falls back when a material has no `maxTemp` (low)**

**How likely:** by hand: an edited database. **You notice:** an ERROR line, and a flush at the standard temperature.

`get_material_target_temp` guards `nozzle_temperature` against `None` but
reads `maxTemp` for `max=True` unguarded: such an entry logs `ERROR` and
returns the configured `temp` (S
`FilamentRackWrapper.get_material_target_temp/max_without_maxTemp`). `max` is
also an identity test against `False`, so `0`, `None` and `''` select
`maxTemp` (S `/max_0`, `/max_None`).

**One bad database entry hides later matches (low)**

**How likely:** by hand: an edited database. **You notice:** an ERROR line; the material counts as unknown.

`check_rfid_valid` and the three getters scan the material list inside one
`try`: an entry that is not a dict, or has `"base": null`, aborts the scan
with `ERROR` even when a later entry matches (S
`FilamentRackWrapper.check_rfid_valid/shape_base_null`, `/shape_entry_int`).

**`[motor_control]` without `switch` stops the rack (low)**

**How likely:** by hand. **You notice:** Klipper does not start, and the message names the wrong module.

When a `[motor_control]` section exists, `__init__` calls
`getsection('motor_control').getint('switch')` with no default, so a section
without `switch` makes the rack report `key335`, not the motor module
(`surface.md`, "Gate tree"). `motor_control_wrapper` requires `switch` itself, so
it fails either way; the error just comes from an unexpected module.

**A missing state directory logs at `ERROR` (cosmetic)**

**How likely:** not known. **You notice:** one ERROR line in `klippy.log`.

`RemainMaterial.init` never reads a missing `remain_material_data.json`; it
writes the defaults. When `/mnt/UDISK/creality/userdata/box/` is missing, that
write fails and logs `[Errno 2] No such file or directory:
'/mnt/UDISK/creality/userdata/box/remain_material_data.json'` at `ERROR`; when
the directory exists, a missing file is created silently (S
`RemainMaterial.init/dir_missing`, `/file_missing`; `init.txt` is the
missing-directory case). Whether the directory exists on a real first boot is
not known: no stock init script or closed module creates it, and the userland
creator is not established (`filament_rack_wrapper.decode.md`, file contract).

**Log texts copied between methods (cosmetic)**

**How likely:** always, when one of the two fails. **You notice:** a log line that names the wrong value.

`get_material_type` and `check_rfid_valid` log their errors as `material
database get extrusion speed: %s`, the speed getter's text (`decode.md`).

**`vender` means two things (cosmetic)**

**How likely:** always, with every change in the app. **You notice:** a line `vender get failed` in the log.

`send_data` stores the whole 40-character RFID in
`filament_rack_data['vender']`, while `FILAMENT_RACK_MODIFY` stores its
`VENDER` parameter there, and `master-server` never sends one, so every
app-side change logs `vender get failed` and stores `'-1'` (S
`FilamentRackWrapper.cmd_filament_rack_modify/app_form`).

**Inconsistent `get_status` signature (cosmetic)**

**How likely:** never in stock. **You notice:** nothing.

`RemainMaterial.get_status(self)` takes no `eventtime`, unlike
`FilamentRackWrapper.get_status(self, eventtime)` and the klippy convention
(`surface.txt`). It is not a printer object, so nothing calls it that way; the
name is just misleading.

</details>

<details><summary>Small improvements</summary>

- **Read each key once.** Fix the double read above by reading
  `diff_material_type_min_flush_len` under its own name.
- **Let the motor module own its `switch`.** The rack only needs to know
  whether `auto_addr:start` will come. Reading another section's required key
  couples the two configs (`surface.md`, "Gate tree").
- **Log a missing state directory at `INFO`**, or create it, as for
  `box_wrapper`.
- **Use `addr`** for the request's address byte, or drop the option.
- **Parse the material database once** per change, not per lookup: the flush
  parses it up to ten times (`decode.md`, file contract).
- **Bound the heating wait** and report a timeout instead of holding the
  command.
- **Validate the state file's shape** and fall back to defaults instead of
  failing klippy.

</details>

<details><summary>Ideas for a part of your own</summary>

- **No file rewrites behind klippy's back.** `master-server` moves
  `remain_material_data.json` through `/tmp` (`mv %s
  /tmp/remain_material_data.temp`, `mv /tmp/remain_material_data.temp %s`;
  string hits), while `RemainMaterial` reads and saves the same file
  (`surface.md`, consumers). `save` truncates and rewrites the file in place,
  so a failed `json.dump` leaves a partial file (S
  `RemainMaterial.save/not_serialisable`). *Inference*: two writers and no
  shared lock. A firmware of its own should give the file one owner and expose
  changes through an API or a webhook.
- **One material service for rack and box.** The rack and `box_wrapper` share
  43 distinctive names: `get_material_target_temp`, `get_material_type`,
  `is_different_type_material`, `quickly_wait_heating`, `blow`, the
  `material_database.json` keys, the fan save and restore (`surface.md`,
  cross-blob names). Both redefine them. One material and flush service would
  remove the duplicate logic and keep the two paths from drifting.

</details>
