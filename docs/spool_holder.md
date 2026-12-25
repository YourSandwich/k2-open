# Spool holder

The spool on the outside of the printer, used without the CFS. Klipper calls it `filament_rack`. The module reads the spool's
tag, remembers which material and colour is in the nozzle, and heats and flushes when that spool is loaded or changed. The
CFS uses the same memory.

**To read a spool with a tag, press the button at the holder.** The CFS reads the tags in its slots with readers of its own.
For any other spool, set material and colour on the screen.

## When something is wrong

The module has no error number of its own while it runs.

| What you see | Why | What to do |
|---|---|---|
| The tag is not read, no message | `klippy.log` says `[filament rack] do not get respond` or `rfid[..] is error` | Press again, or set the spool on the screen |
| The old spool is still shown after you took it off | the reader reports the last one until a later reading fails halfway | Read or set the new one |
| The next change is too cold or too hot | you changed filament by hand. Klipper still counts on the old one | Load and unload on the screen |

## How it works

```
 button --> beep --> ask the reader --> 40 characters, material known --> new spool stored
                          |                      |
                          |                      +-- unknown or wrong length --> warning in the log, nothing stored
                          +-- no answer after 5 tries --> warning in the log

 load:  heat --> flush in portions --> "what is in the nozzle" := the new spool --> written to the file
                       |
                       +-- a portion fails --> stop, nothing written
```

The flush is 140 mm, or 370 mm between two kinds of material. If both colours are known, the [flush volume](flush_volume.md)
may raise it. After each portion the fan blows for 3 s and the nozzle is wiped. Flushing uses the CFS module, so `[box]` has
to be in the configuration also without a CFS.

| Command | What it does |
|---|---|
| `FILAMENT_RACK` | reads the tag, like the button |
| `FILAMENT_RACK_MODIFY COLOR_VALUE=.. MATERIAL_TYPE=..` | stores the spool as chosen on the screen |
| `FILAMENT_RACK_SET_TEMP` | heats to the hotter of the old and the new material and waits |
| `FILAMENT_RACK_FLUSH` | pushes the old material out |
| `FILAMENT_RACK_SAVE_FAN`, `FILAMENT_RACK_RESTORE_FAN` | fan off and back on |
| `SET_COOL_TEMP` | nozzle to 140 °C while the print is paused, else off |

`LOAD_MATERIAL` and `QUIT_MATERIAL` in `gcode_macro.cfg` put them together.

| File in `/mnt/UDISK/creality/userdata/` | Content |
|---|---|
| `box/remain_material_data.json` | what is in the nozzle |
| `box/material_database.json` | temperatures and speeds of each material |
| `config/system_config.json` | sound on or off |

## For other programs

- `printer.filament_rack` has `vender`, `color_value`, `material_type` and three `remain_material_*`.
- The CFS and the motor module read the object `filament_rack.remain_material` directly: `.type`, `.color`, `.save(..)`. A
  replacement has to keep these names.
- A material is six characters, one in front of the five of its number in the database: `101001` is number `01001`. A colour
  is one character and `RRGGBB`.
- The reader is at address `11` on the [RS485 bus](rs485.md). `F7 11 03 FF 02 64` asks for the tag, up to five times, 0.5 s
  each. The answer has 40 characters: 12 to 17 are the material, 18 to 24 the colour. Its firmware has [its own
  page](../firmware/rfid/README.md).

The source is [`filament_rack_wrapper.py`](../klipper/modules/filament_rack_wrapper.py): `send_data`,
`cmd_filament_rack_flush` and the class `RemainMaterial`. Its options are in `[filament_rack]` of `box.cfg`.

## Bugs in Creality's version

[What goes wrong with the spool holder](../notes/issues/filament_rack_wrapper.md), the worst first, with what you can do about it.
The source here does the same on purpose.

## Try it on a PC

This puts a spool on and shows the request, the 40 characters and what Creality's module stores:

```bash
tests/harness/run.sh tests/harness/drive.py filament_rack_wrapper stock tests/klipper/filament_rack_wrapper_scenarios.py \
  FilamentRackWrapper.send_data/reply_valid
```

`tests/klipper/filament_rack_wrapper_gates.sh py` compares the whole module with Creality's, see
[testing](testing.md#compare-a-module-with-crealitys). The [protocol notes](../notes/protocol/filament_rack_wrapper.md) have
the rest.
