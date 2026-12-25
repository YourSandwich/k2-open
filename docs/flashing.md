# Flash the boards

The printer writes its boards itself. At every start it asks each board for its version, and where the version differs from
the file on the printer, it writes the file. So you flash a board by giving the printer another file and switching it off
and on.

> **A board without a working program stops the whole printer, and there are cases where nothing brings it back.** The
> program of a motor board controls the current in the motor. Read the section of your board to the end before you start,
> and make sure that the power stays on during the first start after it.

| Board | What you can put on it | Way back |
|---|---|---|
| [Motors of X, Y and Z](#motors-of-x-y-and-z) | the firmware from here | with the power switch, a USB stick or your PC |
| [Main and nozzle board](#main-and-nozzle-board) | firmware you changed. Unchanged it is Creality's to the last byte | the same steps with Creality's file |
| Tag reader at the spool holder | nothing: a reader that fails has to be replaced, and this firmware does the same as Creality's | |
| Extruder motor | nothing: its firmware ran in the emulated printer only | |
| Belts, CFS Pro | nothing: what you build is Creality's to the last byte | |
| CFS | nothing: if a write breaks off, there may be [no way back without a soldering iron](../firmware/cfs/image/README.md) | |

## Before you flash

- **Firmware `1.1.8.0`.** On the screen: Settings, first page, "About this printer".
- **The [tools for the build](building.md#what-you-need)** on your PC.
- **[Root](../install/README.md#root-on-the-printer) on the printer,** and printer and PC in the same network.
- **The printer rests:** no print, nothing heated, filament out of the way of a homing.
- **Stay next to it** for the first start and the first homing, with a hand at the power switch.
- **Before a system update from Creality** take your firmware off again, for each board as its section says.

## Motors of X, Y and Z

You get the same behaviour as with Creality's firmware, from source that you can read. The four boards of X, Y, Z and Z1
have the same firmware and are written together. It was tested on a real K2 Plus: it homes the printer and moves all three
axes to the same steps as Creality's.

Creality's file stays where it is. `install/motors.sh` puts a folder with the new firmware beside it, and a small script
that shows this folder to Creality's updater at every start. Take the script away, and the next start writes Creality's
firmware.

> If the writing breaks off, that motor has no firmware. Switch the printer off and on, and the start writes it again. After a
> `put` that is Creality's firmware, for all four; after [`keep`](#keep-it-without-a-fallback) it is this one. A restart from
> the screen is not enough, because the boards keep their power. If a motor still does not answer after three starts, its
> board has to be replaced.

### Put it on

1. Get the compiler: on [MounRiver's download page](https://www.mounriver.com/download) choose Linux, then
   `MRS_Toolchain_Linux_X64_V240.tar.xz` (411 MB) in the table of toolchains. Put it into the folder of this repository. The
   build checks its sum and runs it in a container without a network.
2. Build the firmware. `OUT` is a new folder and takes 520 MB.

   ```bash
   tools/stock_image.sh
   F=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw/F008
   firmware/motor/build.sh MRS_Toolchain_Linux_X64_V240.tar.xz $F/motor/mot0_023_C30-mot2_002_081.bin OUT mot2_900_081
   ```

   When it went well, the last line starts with `tagged: 0f12a6bdb89a`.

3. Ask whether it fits your printer. This changes nothing.

   ```bash
   install/motors.sh PRINTER look
   ```

   Go on only when it ends with `look: yes`. A line with `NOT` says what does not fit, for example motor boards of another
   kind. Then leave them as they are.

4. Put it on the printer. This does not write the boards.

   ```bash
   install/motors.sh PRINTER put OUT/build/out/mot2_023_C30-mot2_900_081.bin
   ```

5. Switch the printer off, wait ten seconds, switch it on, and **leave it on for five minutes.** This start writes the four
   boards, about 15 seconds each. Later starts write nothing.
6. Ask what is on the motors now.

   ```bash
   install/motors.sh PRINTER state
   ```

   When all is well it begins with:

   ```
   the next start brings: the program from here
   on the motors now: the program from here, on all four
   ```

7. Home the printer with a hand at the power switch. **Switch it off at once** when a motor squeals, trembles, smells or
   pushes against the frame.
8. Stay with the first long print. Pause it after an hour and feel the motors: when one is hotter than in a print with
   Creality's firmware, take this one off.

**Leave the printer on for three minutes whenever you switch it on.** If Klipper has not heard all four motors before the
power goes, the next start takes the new firmware out by itself and writes Creality's.

### Keep it without a fallback

After a `put` the printer goes back to Creality's firmware when a start was cut short or a motor did not answer. If you want
only the firmware from here, whatever happens, give this once it runs:

```bash
install/motors.sh PRINTER keep
```

It puts the new file in the place of Creality's and takes the start script away. **From then on the power switch does not
bring Creality's firmware back.** Your PC, the USB stick and a factory reset do, so make the [stick](#take-it-off) first.
`state` then says:

```
the next start brings: the program from here, and nothing takes it back by itself
```

**Before every update from Creality take it off,** because after `keep` nothing notices the update. If the update brings a
motor file with a new name, two files lie in the same place and the printer writes neither of them. `state` says so, and
[`back`](#take-it-off) puts it right.

### Take it off

In the first start afterwards one long beep of three seconds says that Creality's firmware is on all four motors again. It
stays there at every later start.

**From your PC,** while the printer is on:

```bash
install/motors.sh PRINTER back
```

Switch it off, wait ten seconds, switch it on, and wait for the beep, at most five minutes.

**With the switch alone,** when there is no screen and no network, but not after `keep`:

1. Off, wait ten seconds.
2. On, count slowly to thirty, off. Nothing moves in that time.
3. Wait ten seconds, on, and wait for the beep, at most five minutes. If there is none, start again at step 1.

**With a USB stick:** one partition, FAT32, with an empty file named `k2-stock`. It also takes off [what `install.sh` put
in](../install/README.md#the-stick).

1. Put the stick in while the printer is on, and wait for a beep. It says that the stick was read.
2. Off, take the stick out, wait ten seconds, on. The next beep, after at most five minutes, says that Creality's firmware is
   on the motors.

An update from Creality takes the firmware out by itself, because the script stops when it finds another system. After
`keep` it does not.

## Main and nozzle board

The images in `build/` are Creality's to the last byte, so writing them changes nothing. This is for [firmware you
changed](building.md#change-something). If a write breaks off, the board waits in its bootloader and can be written again.

> **These two boards switch the heaters.** With Creality's firmware, and so with yours, a broken temperature sensor does not
> stop them. [Put the safeguard back](../firmware/main_and_nozzle/README.md#put-the-heater-safeguard-back) in the same build,
> and stay next to the printer when it heats for the first time.

**1. Is it this board?** `cat /tmp/.mcu_version` on the printer has to name `mcu0_140_G32` and `noz0_130_G30`. If it names
others, stop here.

**2. Find your image.** It lies in `build/usr/share/klipper/fw/F008/` after
`./build.sh --changed mcu0_140 --changed noz0_130`, and in `tree/out/` of your folder after
`firmware/main_and_nozzle/build.sh`.

**3. Send it, and compare the two sums** before you write anything:

```bash
scp -O IMAGE root@PRINTER:/mnt/UDISK/board.bin        # -O, because the printer has no sftp
sha256sum IMAGE; ssh root@PRINTER sha256sum /mnt/UDISK/board.bin
```

**4. Write it,** on the printer, idle and cold:

```sh
/etc/init.d/klipper stop
ps w | grep '[k]lippy.py'; pidof mcu_update mcu_util mcu_util_485     # both have to print nothing
cat > /tmp/write.sh <<'END'
trap '' HUP
mcu_reset.sh && sleep 1 && mcu_util -i $1 -c && mcu_util -i $1 -u -f $2
echo "end $?"
END
sh /tmp/write.sh /dev/ttyS2 /mnt/UDISK/board.bin > /tmp/write.log 2>&1 &     # main board; the nozzle board is /dev/ttyS3
tail -f /tmp/write.log
```

**5. `end 0` is good:** switch the printer off and on. After anything else leave Klipper off and start `write.sh` again: it
resets the board first. If Klipper runs while a board has no firmware, `master-server` begins to flash it by itself.

**The way back** is the same steps with Creality's file, `/rom/usr/share/klipper/fw/F008/mcu0_140_G32-mcu0_022_000.bin` or
`noz0_130_G30-noz0_021_000.bin`. It also happens by itself if your firmware reports another version than Creality's: the next
start then writes Creality's over it.

## If a board does not come back

[Updates](updates.md#after-a-failed-one) says what the printer's own log tells you about each board, and what can still be
written.
