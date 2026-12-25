# On a real printer: a test you run yourself

**These steps come from the emulator, and you would be the first to do them on a printer.** Do them only if you can live
with a printer that does not start.

- Each step says what it does, what you should see, what it may damage and how you get back.
- **Stop at the first thing that is not as written.**
- The printer stands idle and cold, and you stand beside it with a hand on the power switch.

There are two parts, and the first needs nothing of the second:

| Part | What runs | What is written on the printer | Way back |
|---|---|---|---|
| [A. A guest on Creality's system](#part-a-a-guest-on-crealitys-system) | Debian, Klipper, Moonraker and Fluidd of this folder, on Creality's kernel | one folder on the user partition | switch off and on |
| [B. A system of its own in the second slot](#part-b-a-system-of-its-own-in-the-second-slot) | the same, on an open kernel | one of the two slots, three settings of the boot loader | switch off and on, then step 14; in the worst case a cable |

**Before you begin with either part:**

- Switch on "Root access" ([where](../install/README.md#root-on-the-printer)).
- Finish or cancel what the printer prints.
- Leave "Nighttime automatic upgrade" off.
- Copy files to Creality's system with `scp -O`. It has no sftp, and a current `scp` without `-O` ends with "Connection
  closed".

## Part A: a guest on Creality's system

You need about 450 MB free on `/mnt/UDISK`, and two windows on your PC with `ssh root@PRINTER`: one for the commands, one to
look on.

### Step 1: bring Debian to the printer

On your PC, after `linux/build.sh WORK`:

```bash
podman export "$(podman create "$(cat WORK/image)" true)" | gzip > k2-system.tar.gz
scp -O k2-system.tar.gz root@PRINTER:/mnt/UDISK/
```

- **You should see:** the file is there.
- **May damage:** nothing. It takes space.
- **Way back:** delete the file.

### Step 2: unpack it

On the printer:

```sh
mkdir /mnt/UDISK/k2-system && tar -xzf /mnt/UDISK/k2-system.tar.gz -C /mnt/UDISK/k2-system
```

- **You should see:** no message, for some minutes. Creality's system waits for the memory at each file.
- **May damage:** nothing. Look at `df /mnt/UDISK` before and after.
- **Way back:** delete the folder, but **only after the restart of step 11.** Until then the printer's own devices are inside
  it.

### Step 3: stop Creality's programs

**Do not skip this step.** Two programs on one serial line disturb each other, and there is a worse reason: Creality's
`master-server` writes a board's firmware by itself when Klipper reports that a board does not answer in time (errors 2343,
2344 and 2345, and 2093 in the first minute after power-on). A Klipper of this system that starts slowly beside a running
`master-server` could set that off.

```sh
for s in app nginx moonraker klipper klipper_mcu; do /etc/init.d/$s stop; done
```

`app` comes first, because it can start Klipper again. Wait 30 s, then look what is left:

```sh
ps | grep -e klippy -e master-server -e Monitor
```

- **You should see:** the screen stands still, `ssh` stays. "no process killed" and "Command failed: Not found" mean nothing
  here. The list names nothing but the `grep` itself.
- **Something is back?** `Monitor` starts missing servers again. Give the first line once more. **Anything still there: stop
  here.**
- **May damage:** nothing while the printer is cold.
- **Way back:** `reboot`

### Step 4: go in, and load every part once

The guest gets a copy of your configuration, never the original:

```sh
G=/mnt/UDISK/k2-system
cp -a /mnt/UDISK/printer_data/config/*.cfg $G/mnt/UDISK/printer_data/config/
cp -a /mnt/UDISK/creality/userdata/config /mnt/UDISK/creality/userdata/box $G/mnt/UDISK/creality/userdata/
mount -t proc proc $G/proc && mount -t sysfs sys $G/sys && mount --rbind /dev $G/dev
chroot $G /bin/bash
```

Give these lines once. If you have to go in again, the last line alone does it, with `G=/mnt/UDISK/k2-system` before it.

What you added to `printer.cfg` yourself has to be in the guest too. These lines do not copy files in folders of their own,
and a module that you put into Creality's Klipper is not there.

Now you are inside. Load every part once:

```sh
python3 -B -c 'import sys; sys.path[:0] = ["/usr/share/klipper/klippy"]; import chelper, mymodule.mymovie; chelper.get_ffi(); print("ok")'
```

- **You should see:** Klipper's line "GCC compiler not found", which means nothing here, then `ok`.
- **May damage:** nothing. No board is asked.
- **Way back:** `exit`

### Step 5: first contact, reading only

```sh
python3 /usr/lib/k2/first_contact.py
```

- **You should see:** seven lines with `ok`: main and nozzle board with their version, four motor boards, the box. Without a
  box its line says `no answer`.
- **A main or nozzle board that is silent** takes a minute or more, then its line begins with `FAIL`: **do not go on.**
- **May damage:** nothing. It asks each board what it is.

### Step 6: start Klipper

```sh
setsid /usr/lib/k2/host-mcu -r &
setsid /usr/lib/k2/klippy &
```

With `setsid` they stay when your `ssh` breaks off. In the other window, outside the guest:

```sh
tail -f /mnt/UDISK/k2-system/mnt/UDISK/printer_data/logs/klippy.log
```

The same path without `k2-system` is Creality's own log.

- **You should see:** after about 15 s `All motors are normal`.
- **May damage:** the same as at every start of the printer: fans turn, the motors are asked and hold. **Switch off if
  something moves far, or anything gets warm.**
- **Way back:** step 11

### Step 7: start the web page

```sh
setsid /usr/lib/k2/moonraker &
setsid /usr/lib/k2/web &
```

Then open `http://PRINTER:4408`.

- **You should see:** Fluidd with the printer ready, and room temperature on nozzle and bed.
- **May damage:** the page has no password, as Creality's. Only in a network you trust.
- **Way back:** step 11

### Step 8: heat a little

In Fluidd set the bed to 40 °C, then the nozzle to 60 °C, two minutes each, then both to 0.

- **You should see:** each follows its target within a few degrees. Klipper stops by itself if one does not.
- **May damage: heat without control is the worst that can happen here.** Stay and look.
- **Way back:** the power switch

### Step 9: home the axes

`G28 X Y`, then `G28`, each alone. **Hand on the switch, and off at the first touch that does not end the move.**

- **You should see:** the same moves as always.
- **May damage:** the head runs into the frame, or the nozzle into the bed, if a sensor is misread. The nozzle's strain gauge
  is the only thing that stops the bed, as far as Creality's code was read: an emulated Z motor board of Creality's 1.1.7.0
  followed its steps 2 mm into a modelled bed and reported no fault.
- **Way back:** the power switch

### Step 10: the first print

The nozzle comes down to the bed from the first minute on. Keep your hand on the switch through the whole measuring, both
times, and until the first layer lies.

1. In Fluidd upload [`first.gcode`](first.gcode) and start it.
2. Klipper now measures the bed by itself, **as before every file that Fluidd starts:** bed 50 °C, nozzle 140 °C, all axes
   homed, the nozzle wiped at 180 °C, then it comes down to the bed at up to 81 places. After that comes the file: a square
   in the air, no filament.
3. Then print a small file for the K2 Plus that this printer has printed before.

- **You should see:** the same measuring as on Creality's system, a square, then the same print as before.
- **Way back:** the power switch

### Step 11: back to Creality's system

Switch the printer off, wait 10 s, switch it on. Creality's system is there as before.

**What a guest cannot show:** the open kernel, Wi-Fi without Creality's driver, and the start from cold. If part A prints,
everything above the kernel works on your machine.

## Part B: a system of its own in the second slot

**Only after part A has printed.**

### What happens

The printer has two slots for a system, A and B, each with a kernel partition of 16 MiB and a system partition of 300 MiB.
Creality's updater writes into the one that is not in use.

This part puts Debian there and starts it **once**. The boot loader puts its own setting back before it starts the kernel, so
the next power-on is Creality's system again, also when the new kernel hangs. That trick is OpenK2OS's; they report it from
real printers.

- **What it costs:** the older vendor system in the second slot. Creality's next update writes over this Debian.
- **Not from a USB stick:** the printer's boot loader has no command that reads one.
- **What will be missing:** updates and the checks by camera (AI), and without `--services` also the screen program, the
  cameras and Creality's servers.

### Before you begin part B

**Have three things in the house:**

1. A network cable from the printer to your router. Do not rely on Wi-Fi for the first start.
2. A computer with Linux. It builds the system and keeps the copies of step 4.
3. For the worst case a computer with Windows 10 and a Micro-USB cable that carries data, with Creality's tool and image
   already on it. A card reader is of no use: the system lies on the board itself.

**The last moment to stop without a trace is before step 6.** Up to there you have only read and copied. After step 6 the
printer still starts as always, and the copies of step 4 undo that step. From step 8 on you have to go through to step 14.

**No update of Creality's between step 8 and step 14,** also not the one at night, if you switched that on. Their updater
writes the free slot and changes the settings `boot_partition` and `root_partition`. It does not know that `boot_normal` now
names a slot, so the printer would start the old kernel with the new system behind it.

### The ways back

Read them before you begin.

| What happened | Way back |
|---|---|
| Debian does not start, or it hangs | Switch off, wait 10 s, switch on: Creality's system. The boot loader went back to it before it started Debian. Then step 14 |
| After step 13 Debian hangs on its way up, within two minutes | The same. Debian asks for each next start itself, and only after it has run for two minutes |
| After step 13 Debian hangs later, or it runs and you cannot get in | It has already asked. Switch off, wait 10 s, switch on, count to 20, switch off, wait 10 s, switch on: this time it could not ask. If Debian comes again, nothing is lost: count to 40. Then step 14 |
| The printer restarts by itself | That is meant so. Debian has the chip restart it when it has stood still for 16 s. Creality's system starts then. Debian starts again when it had run for more than two minutes after step 13. If that goes round in a circle, take the way of the row above |
| The printer starts neither of them | **Only the cable.** It takes a wrong text in step 8 or 14, step 15 given too early, or a settings partition written badly. The boot loader itself is not touched |

**The cable:** the chip can always load a system over USB. The board has a FEL and an RST button and a Micro-USB port under
its cover. Creality describes the way with its own tool and image (["firmware
flashing"](https://wiki.creality.com/en/k2-flagship-series/k2-plus/firmware-flashing)).

- The tool runs on Windows. It asks whether to delete the user's data and then writes the system again.
- The image there is the old version 1.1.2.6, so the updates come after it. Its name has the number CR0CN240110C10 in it, as
  every update of Creality's for the K2 Plus has.
- **Read that page first, and do not begin if you do not want to open the printer.**

**A milder way before the cable,** named by OpenK2OS: the boot loader's serial console (`ttyS0`, 115200 baud). It waits for
a key if you gave `fw_setenv bootdelay 2` before step 8 (in step 15 write the old number back). It does not help against a
text that is too long (step 8): that one stops the boot loader earlier.

### Step 1: build it on your PC

A key without a passphrase, then the kernel, the disk, and a test of both:

```bash
ssh-keygen -t ed25519 -N '' -f ~/.ssh/k2_debian
linux/kernel/build.sh KERNEL
linux/disk.sh WORK KERNEL ~/.ssh/k2_debian.pub
linux/test_disk.sh WORK KERNEL ~/.ssh/k2_debian
```

- **You should see:** only `ok` lines.
- **May damage:** nothing.

### Step 2: is it the right board?

On the printer, on Creality's system:

```sh
get_sn_mac.sh model; get_sn_mac.sh board; tr ' ' '\n' < /proc/cmdline | grep disp_reserve
```

- **You should see:** `F008` and `CR0CN240319C13`, the board the device tree was written for, and
  `disp_reserve=1536000,0x5c91f000`, the memory of the picture on the screen.
- **Another board: stop here.** Another number: the screen will show nothing sensible.
- **May damage:** nothing.

### Step 3: which slot is free?

It changes with each update of Creality's.

```sh
used= free=; case "$(uname -r) $(cat /proc/cmdline)" in 5.4.*root=/dev/mmcblk0p6*) used=A free=B ;; 5.4.*root=/dev/mmcblk0p7*) used=B free=A ;; esac; echo "in use: $used, free: $free"
```

- **You should see:** one letter for each. **Anything else: stop here.**
- **Give this line again in each new `ssh`.** The steps below take the letters from here. Without it they stop with
  "parameter not set".
- Steps 2 to 8 and 14 to 16 are for Creality's system. In Debian this line names no letter.
- **May damage:** nothing.

### Step 4: keep what is there

On the printer and on your PC, and **only the first time:** later the slot holds your first Debian, and it would be written
over these copies. With the two files of step 6 this takes 650 MB on `/mnt/UDISK`, besides the 450 of part A, so look first
with `df -h /mnt/UDISK`.

```sh
fw_printenv > /mnt/UDISK/boot-settings.txt
dd if=/dev/by-name/boot${free:?} of=/mnt/UDISK/boot.old bs=1M
dd if=/dev/by-name/rootfs${free:?} of=/mnt/UDISK/rootfs.old bs=1M
```

Fetch all three with `scp -O`. The first file holds numbers of your printer: do not show it around.

- **You should see:** three files.
- **May damage:** nothing.

### Step 5: read the boot settings

```sh
fw_printenv boot_normal boot_partition
```

- **You should see:** `boot_normal=sunxi_flash read 43000000 ${boot_partition};bootm 43000000`, and `boot_partition=` with
  `boot` and the letter in use. **Anything else: stop here.**
- **May damage:** nothing.

### Step 6: write Debian into the free slot

Copy `WORK/rootfs.img` and the kernel for the free slot, `KERNEL/bootB.img` or `KERNEL/bootA.img`, to `/mnt/UDISK` with `scp
-O`. Then look at the letters once more:

```sh
echo "in use: $used, free: $free"
```

**The wrong partition destroys the running system.** Go on only when both letters are those of step 3:

```sh
dd if=/mnt/UDISK/boot${free:?}.img of=/dev/by-name/boot${free:?} bs=1M conv=fsync
dd if=/mnt/UDISK/rootfs.img of=/dev/by-name/rootfs${free:?} bs=1M conv=fsync
```

- **You should see:** `6+1 records` and `300+0 records`, in and out.
- **Way back:** write the files of step 4 back.

### Step 7: compare what was written

```sh
cmp /mnt/UDISK/boot${free:?}.img /dev/by-name/boot${free:?}; cmp /mnt/UDISK/rootfs.img /dev/by-name/rootfs${free:?}
```

- **You should see:** one line, `EOF on /mnt/UDISK/boot...img`.
- **May damage:** nothing.
- **If not:** step 6 again.

### Step 8: arm one start

**A wrong text here is the one way to a printer that does not start by itself. Not one space more.**

```sh
fw_setenv boot_safe "sunxi_flash read 43000000 boot${used:?};bootm 43000000"
for name in boot_once boot_normal; do fw_setenv $name "setenv boot_normal run boot_safe;saveenv;sunxi_flash read 43000000 boot${free:?};bootm 43000000"; done
```

Then look at what stands there now:

```sh
fw_printenv boot_safe boot_once boot_normal
```

- **You should see:** the three exactly so, `boot_safe` with the letter in use, the two others with the free one, and no
  quotes.
- **Way back:** step 14, before you switch off.
- **Why no space more:** at every start the boot loader copies `boot_normal`, word by word, into 132 bytes without looking at
  the length. This text takes 121. With a space after each `;` it takes 169 and overwrites its own return address, and then
  it probably starts nothing at all.

### Step 9: start Debian once

Printer cold, network by cable. Wi-Fi wanted? Copy [its file](#wi-fi) first.

1. `reboot`, and wait two minutes. Meanwhile the start's text runs over the screen: first the kernel's, then a line for each
   service. Klipper does not start by itself.
2. **Your router probably gives Debian another address than Creality's system:** look there for the name `k2plus`.
3. `ssh -i ~/.ssh/k2_debian -o UserKnownHostsFile=~/.ssh/k2_debian.hosts root@ADDRESS`

- **You should see:** a prompt of Debian, `uname -r` with `6.18.64`, and `k2plus login:` on the screen. If it stands still
  before, wait five minutes, then switch off and on: [what the start said is kept](#what-a-failed-start-leaves).
- **May damage:** this kernel sets the processor's clock and voltage itself (up to 1.1 GHz, 0.95 to 1.05 V, never less than
  Creality's own table; the driver for it ran on OpenK2OS's printers). Nothing talks to the boards in this step.
- **Way back:** switch off, 10 s, on: Creality's system. Then step 14.
- **For one more start of Debian:** in Creality's system, the line of step 3 and the whole of step 8 again. If you ever gave
  step 13, its timer is still on in there and asks for further starts.

### Step 10: is the way back armed?

```sh
fw_printenv boot_normal
```

- **You should see:** `boot_normal=run boot_safe`. The way back is armed.
- **May damage:** nothing.

### Step 11: first contact, reading only

```sh
python3 /usr/lib/k2/first_contact.py
```

- **You should see:** `ok` for the main and the nozzle board. The boards on the bus answer if they kept the address
  Creality's Klipper gave them; `no answer` from them is no fault in this step.
- **May damage:** nothing. It only asks.

### Step 12: start Klipper, heat, home, print

```sh
systemctl start k2-klippy
```

Then look, heat, home and print as in steps 6 to 10 of part A, but start nothing by hand: Moonraker and the page run already.
The log is `/mnt/UDISK/printer_data/logs/klippy.log`.

- **You should see:** the same as there. The configuration is the one of part A. After `systemctl stop k2-klippy` step 11
  shows seven times `ok`.
- **May damage:** as there.
- **Way back:** switch off and on, then step 14.

### Step 13: to stay with it

```sh
systemctl enable k2-host-mcu k2-klippy
systemctl enable --now k2-next-start.timer
```

- **You should see:** `fw_printenv boot_normal` prints the long text of step 8 again, from now on two minutes after each
  start of Debian.
- **May damage:** nothing new. If the power fails or you restart in those two minutes, Creality's system starts next.
- **Way back without Debian:** [the ways back](#the-ways-back) above, then step 14.
- **Way back in Debian:** these three lines, then step 14. "Failed to connect to bus" means nothing here.

```sh
systemctl disable --now k2-next-start.timer
fw_setenv boot_normal 'run boot_safe'
reboot
```

### Step 14: give the boot loader its own setting back

**Whenever you are back in Creality's system to stay, and always before its next update:**

```sh
fw_setenv boot_normal 'sunxi_flash read 43000000 ${boot_partition};bootm 43000000'
fw_printenv boot_normal boot_partition
```

With single quotes, or the shell takes `${boot_partition}` out.

- **You should see:** what step 5 printed, letter by letter. **Anything else: give the line again, and do not go on to step
  15.**
- **May damage:** as step 8.

### Step 15: delete the two texts of step 8

**Only when step 14 showed the right text.** Deleted while `boot_normal` still says `run boot_safe`, nothing starts any more.
They do no harm if you leave them.

```sh
fw_setenv boot_once; fw_setenv boot_safe
fw_printenv | sort > /tmp/now; sort /mnt/UDISK/boot-settings.txt | diff - /tmp/now | grep '^[-+][a-z]'
```

- **You should see:** no line with `boot_normal`, `boot_safe`, `boot_once`, `boot_partition` or `root_partition`. Other lines
  may be new, such as `partitions` and `mmc_root`: the boot loader saved what it had in memory, and it makes them again at
  each start.
- **Way back:** step 8, before you switch off.

### Step 16: the older vendor system back, if you want it

Creality's next update writes over it anyway. Give the line of step 3 first, then look at the letters:

```sh
echo "in use: $used, free: $free"
```

**The wrong partition destroys the running system.** Go on only when both letters are those of step 3:

```sh
dd if=/mnt/UDISK/boot.old of=/dev/by-name/boot${free:?} bs=1M conv=fsync
dd if=/mnt/UDISK/rootfs.old of=/dev/by-name/rootfs${free:?} bs=1M conv=fsync
```

- **May damage:** as step 6.

## Good to know for part B

### What a failed start leaves

The screen, and a file.

- **Film the screen with a phone from the `reboot` on.** After a crash the printer restarts by itself within 10 to 16 s, and
  the text is gone.
- **The file:** back in Creality's system, `cat /mnt/UDISK/k2-system/log/start.1.txt` shows what the kernel and the services
  said, with the seconds since the start, until the power went or the file had 16 MB. `start.2.txt` to `start.5.txt` are the
  four starts before.
- The file begins only when the user partition is there, 35 to 51 s after the start in the emulated machine. Without a new
  file Debian stopped before that, and only the screen knows why.
- Do not show the files around: they name your network.

### Wi-Fi

Keep the cable in for the first start all the same. Before step 9, on
Creality's system:

```sh
cp /etc/wifi/wpa_supplicant/wpa_supplicant.conf /mnt/UDISK/k2-system/mnt/UDISK/wifi.conf
```

The file holds the password of your network. Add a line with the two letters of your country above the networks, `country=DE`
for example: without it Linux uses the channels only as every country allows it.

### Picture, buzzer, cameras, USB

They need no step of yours: the picture, the buzzer and the cameras start by themselves, a USB stick for sound or Bluetooth
when you plug it in.

### What this Debian writes, and how to undo it

Everything it has stands in its slot or in the folder of part A, never among Creality's own data:

| It writes | When | Way back |
|---|---|---|
| the three settings of the boot loader | in steps 8 and 13 by your hand; after step 13 it asks for its next start itself, two minutes after each one | steps 14 and 15 |
| settings, logs, prints, the password in `wifi.conf`, and the raw film of a time lapse, up to 300 MB: all in `/mnt/UDISK/k2-system` | while it runs | in Creality's system, after a restart: delete that folder. It is the guest of part A too |
| Creality's user partition as a whole: it is mounted for writing, because that folder lies on it, and its file system is checked | at each start | nothing to undo: Creality's files on it are not opened |
| the text of its last five starts, in `k2-system/log`, 16 MB each at most | from the moment the user partition is there | delete them at any time |
| the clock of the processor | when the network has told it the time | nothing to undo: it counts the days as Creality's system does |
| the memory for a power loss (EEPROM) | Klipper during a print, as Creality's does | nothing to undo: each print writes it again |
| the Wi-Fi chip's program | at each start, into memory that forgets it without power | switch off and on |
| the firmware of a board, of a camera or of the touch panel | **never.** The tools for the boards are in the system, but nothing calls them; the one for the cameras is not in it | - |

<details><summary>Where the facts come from</summary>

| Fact | Source |
|---|---|
| no start from a USB stick | the boot loader's table of commands, the same 78 in 1.1.7.0, 1.1.8.0 and 1.1.8.2: `usb` is not among them |
| partitions, slots, power pin of the boards | read from one printer, `notes/hardware.md` |
| the boot loader's settings, the start for one time, the quotes, the processor's voltage | OpenK2OS at `0a1832b9`, its page "HARDWARE-AND-OS" |
| the updater changes `boot_partition` and `root_partition`, and not `boot_normal` | `sw-description` of Creality's 1.1.8.0 |
| the system partition follows `root_partition` at every start, whatever `boot_normal` says; the 132 bytes | read in the boot loader of 1.1.8.0. Its own function that splits the text ran on a PC, with the texts of steps 8 and 14 |
| the commands of steps 8, 14 and 15 | run on a PC with Creality's own `fw_setenv` on made-up settings; the one of step 13 with Debian's |
| what happened when a first kernel hung without that trick, FEL and RST | K2-Mainline at `3b51f1a6`, `backups/RECOVERY.md` |
| heaters off when Klipper is silent | Klipper's own limit (`MAX_HEAT_TIME`, 5 s) in the boards' program, built from source here |
| everything about the system itself | the emulated runs of `README.md` |

</details>
