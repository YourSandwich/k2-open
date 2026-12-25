# Put the build on a K2 Plus

`install.sh` runs on your Linux PC. It sends the files you built to a K2 Plus with firmware `1.1.8.0` in the same network,
and takes them off again.

**It does not make the printer better.** The programs do the same as Creality's, bugs included. You put them in to run what
you can read, and as a base for your own changes.

## Before you put anything

- **Look at the printer's version first.** On its screen: Settings, first page, "About this printer", line "Firmware
  version". With `1.1.8.0` everything here fits. With `1.1.8.2` [only `put klipper`](#what-goes-in) does; stay on that
  version then. With an older one `look` names what differs and stops.
- **There is a way back.** Creality's files stay on the printer. `install.sh PRINTER back` removes the new ones, and after
  switching off and on Creality's run again: [Take it off again](#take-it-off-again).
- **Make the [USB stick](#the-stick) first,** and try it right after your first `put`. It brings Creality's files back when
  the screen stays dark and there is no network.
- **Stay next to the printer** for the first start and the first print. The Klipper files move motors, heat and cut.
- **Take it off before every system update by Creality.** An update does not remove these files: they would cover the new
  system. So leave "Nighttime automatic upgrade" off (first page of the settings), and start no update from the phone app.
- **`install.sh` writes no board.** [Flash the boards](../docs/flashing.md) has the steps for the motors and the others.
- **Run it on your PC once before you use it on the printer.** There it works on [a copy of the printer's own
  system](../tests/install/README.md), and you see what it does and says.

## Put it in

You need [root on the printer](#root-on-the-printer). `PRINTER` is its address, or a name from your ssh configuration. ssh
asks for the password once per command.

1. Build the files, once. For the Klipper files alone `./build.sh` is enough.

   ```bash
   ./build.sh --all
   ```

2. Look what would happen. This changes nothing.

   ```bash
   install/install.sh PRINTER look
   ```

3. Put the files in.

   ```bash
   install/install.sh PRINTER put
   ```

   **The first time, try the way back now,** before a new file has started: put [the stick](#the-stick) in and wait for one
   long beep. Then switch the printer off, take the stick out, wait ten seconds, switch it on, and give `put` again. If there
   is no beep within a minute, do not go on: `install/install.sh PRINTER back` takes the files out, then switch the printer
   off and on.

4. Switch the printer off, wait ten seconds, switch it on.
5. Ask whether everything runs. This changes nothing.

   ```bash
   install/install.sh PRINTER check
   ```

## Take it off again

```bash
install/install.sh PRINTER back
```

Then switch the printer off, wait ten seconds, switch it on. `back` takes out everything, also what you put in one after the
other. While a print is on it does nothing and says so.

- **Without your PC:** `k2-own stock` on the printer itself does the same. It does not ask whether a print is on, so give it
  only when nothing prints. `k2-own state` says whose files are there. The script is `/usr/bin/k2-own`.
- **Without a network or a screen:** [the stick](#the-stick).

## The stick

A USB stick with one partition, FAT32, and on it one empty file named `k2-stock`, without an ending. It works only after a
`put`, because `put` brings the script that looks for it.

1. Switch the printer on, wait three minutes, put the stick in.
2. One long beep: Creality's files are back.
3. Switch the printer off, take the stick out, wait ten seconds, switch it on.

If there is no beep within a minute, switch the printer off with the stick in, switch it on, wait three minutes, and go on
with step 3. **Take the stick out afterwards.** Whenever it is in, it removes this build.

## Root on the printer

Creality offers it on the printer's screen. Ask Creality first what it means for your warranty.

1. Settings, "Root account", switch "Root access" on.
2. The warning has to stay open for 30 seconds. Then tick "I have read and understood the risks of Root login" and press
   "OK".
3. The next page shows account and password.

Then `ssh root@PRINTER` works.

## What goes in

`put` alone takes everything in the table below. With names it takes only those:

```bash
install/install.sh PRINTER put klipper
install/install.sh PRINTER put programs
install/install.sh PRINTER put box_wrapper mdns
```

You can put one after the other.

| Name | Files |
|---|---|
| `klipper` | the modules `serial_485_wrapper`, `motor_control_wrapper`, `box_wrapper`, `filament_rack_wrapper` and `prtouch_v3_wrapper`, the move planner `mymovie`, the C library `c_helper` |
| `programs` | `master-server`, `display-server`, `web-server`, `app-server`, `audio-server`, `device_manager`, `mdns`, `ubus_call`, `calc_psd`, `webrtc`, `webrtc_local`, `cam_app`, `cam_sub_app`, `cam_util`, `capture`, `ai_capture`, `detection`, and the libraries `libcrealitycloud`, `libdelivery`, `libai_capture`, `libshm`, `libCrLog` |

- **Your own version:** a program you [changed yourself](../docs/building.md#change-something) goes in like the others.
  `look`, `put` and `check` name it as yours.
- **Only if you name them:** `ai_engine`, `yolo_attention`, `EMdetection` and `libncnn_yolov5`, the [AI
  checks](../docs/ai_checks.md). They are the same as Creality's.
- **Never:**
  - `wipe_data`, which deletes, and `boot-play`, which runs before ssh does
  - `burn-server` and `device_query`, which nothing starts
  - `Monitor`, `wifi-server`, `upgrade-server` and the logger, which are not the same as Creality's to the last byte

**If somebody changed one of these files before,** `look` and `put` name it and stop. With `--replace box_wrapper` this one
file is replaced, and saved on your PC first. `back` then brings Creality's file, not the saved one.

**With firmware `1.1.8.2`** `put klipper` fits, because these files are the same there. `put` alone stops, because 11 of the
programs are not.

## What it does on the printer

Creality's files lie in the read-only system below `/rom` and stay there. The new ones lie in the writable layer above it, so
the way back is to remove them.

**`put` changes no program if**

- a print is on, the printer heats, or Klipper is busy or does not answer,
- one of these files below `/rom` is not that of `1.1.8.0`, or somebody changed one of them,
- there is too little space, or a file arrived damaged,
- a new program needs a library that the printer does not have, or Klipper's Python does not load a new module.

Otherwise all files are exchanged, each one whole at once. **If the power fails in between,** some are new and some are
Creality's: run `put` again, or `back`.

**`look`** also names firmware for the boards that is not Creality's, if somebody put it there: the printer writes it to the
boards when it starts.

**`check`** waits until Klipper is ready. Then it says

- whose files are there,
- whether the programs that ran before run again,
- whether the pages on the ports 4408, 80 and 9999 answer,
- whether this start did something else with the boards than the last one,
- which errors are in Klipper's log.
