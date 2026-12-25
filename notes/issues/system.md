# Start, clock and storage: known issues

Scripts start the printer's programs, look after its storage and set its clock. This is what goes wrong with Creality's.

**Worth knowing first:**

<!-- first: klipper-1 klipper-3 klipper-4 device_manager-1 preinit-1 -->
1. [An update can replace your printer.cfg](#klipper-1). Compare `printer.cfg` with `printer.cfg.1`, which is your old file,
   and copy your lines over.
2. [An update can throw away your input shaper](#klipper-3). Run the calibration of the vibrations again after such an
   update.
3. [Nothing starts Klipper or Fluidd again after a crash](#klipper-4). Switch the printer off and on.
4. [Security: a USB stick can wipe the printer](#device_manager-1). Do not plug in a stick that you do not know.
5. [A storage that is not recognised is formatted without a question](#preinit-1). Copy `printer.cfg` and the files you need
   to a PC now and then.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).

### Words on this page

- **Off and on:** the printer remembers a print that was cut off. After the start it asks whether to continue it, if it was
  higher than 1 mm. Look first whether the part still sticks to the plate.
- **`klippy.log`** is in the browser, too: `http://ADDRESS-OF-THE-PRINTER:4408`, among the log files. On the printer it is
  `/mnt/UDISK/printer_data/logs/klippy.log`.
- **Stock,** in the parts for programmers, is Creality's own file or program.
<!-- end of the words -->

<!-- issues: klipper moonraker preinit block-mount fstab device_manager get_sn_mac.sh timezone.sh sysfixtime log opkg kernel U-Boot -->

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="device_manager-1"></a>**Security: a USB stick can wipe the printer.** Do not plug in a stick that you do not know.
- <a name="klipper-1"></a>**An update can replace your printer.cfg.** Compare `printer.cfg` with `printer.cfg.1`, which is
  your old file, and copy your lines over.
- <a name="klipper-2"></a>**A printer.cfg without its head is replaced at the next start.** Leave the first lines of
  Creality's file at the top, and write your own below them.
- <a name="klipper-3"></a>**An update can throw away your input shaper.** Run the calibration of the vibrations again after
  such an update.
- <a name="klipper-4"></a>**Nothing starts Klipper or Fluidd again after a crash.** Switch the printer off and on.
- <a name="preinit-1"></a>**A storage that is not recognised is formatted without a question.** Copy `printer.cfg` and the
  files you need to a PC now and then.
- <a name="preinit-2"></a>**After a mistake in a start file there is no rescue start.** Change start files only when you are
  ready to go the way by the cable.
- <a name="kernel-4"></a>**Security: the printer's Linux is from 2020.** Keep the printer in a network of its own or a guest
  network, and never open its ports to the internet.
- <a name="u-boot-1"></a>**A start command that is too long stops the printer from starting.** Use at most eight words and
  not one blank too many: linux/ON_THE_PRINTER.md, step 8.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>Security: a USB stick can wipe the printer (device_manager-1)</summary>

- **What you see:** A USB stick can wipe the printer or start it in a mode for the factory. Nobody is asked.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A stick never starts anything. The user picks a file on the screen.

<!-- text: device_manager-1 -->

**Files on a USB stick wipe the printer or switch it to factory modes (security, read)**

**How likely:** by hand: somebody plugs in such a stick. **You notice:** the settings are gone, or the printer starts in a
factory mode.

When a USB stick is plugged in, `device_manager` looks for certain file names on it. They start a factory wipe or a factory
mode, without a question on the screen and without a check of who asks. Some are not removed afterwards, so they act again at
every start while the stick stays in. Do not plug in a stick you do not know.

<!-- end of the text -->

</details>

<details><summary>An update can replace your printer.cfg (klipper-1)</summary>

- **What you see:** After some updates your own changes in `printer.cfg` are gone. Creality's file replaces yours when the
  number at its top is another one. Only the part that Klipper saves by itself is kept.
- **When:** At an update from a version before 1.1.5.2, or when Creality changes that number again.
- **Where:** `klipper:78` in Creality's image
- **How to mend it:** Leave what the user changed, and put Creality's new values in a file of their own (60 lines).
- **In a program of your own:** Creality's settings and yours are two files, and an update touches only its own.

<!-- text: klipper-1 -->
**Tried on a PC** with the functions of Creality's start script and Creality's `printer.cfg`, an old file with another number
at its top: a changed value and an added `[include]` line were gone afterwards. The part behind `SAVE_CONFIG` was there.
<!-- end of the text -->

**An update can cut a macro of yours in half, and Klipper does not start** (klipper-8)

- **What you see:** At an update that replaces `printer.cfg` the printer keeps everything from the first line with the word
  `SAVE_CONFIG` on. If that line stands in a macro of your own, half of the macro is left behind Creality's settings. Klipper
  does not start and says that it cannot read `shaper_freq_y`.
- **When:** At an update that replaces `printer.cfg`, when a macro of your own in that file has `SAVE_CONFIG` in it, as many
  for the calibration of a heater do.
- **Where:** `klipper:84` in Creality's image
- **How to mend it:** Look for the mark that Klipper sets, `#*# <---`, and not for the word (1 line).
- **In a program of your own:** What Klipper saved is found by Klipper's own mark, and a new file is read once as a test
  before it takes the place of the old one.

<!-- text: klipper-8 -->
**Tried on a PC** with the functions of Creality's start script, Creality's `printer.cfg` and Creality's `configfile.py`. The
old file had a macro `PID_CALIBRATE ... SAVE_CONFIG` in it. In the new one the line `SAVE_CONFIG` and all that came after it
stood behind Creality's last setting. The line begins with blanks, so it counts as more text of that setting, and Klipper
refused: "Unable to parse option 'shaper_freq_y' in section 'input_shaper'" (key282). Without the macro the new file was read
as it should.
<!-- end of the text -->

</details>

<details><summary>A printer.cfg without its head is replaced at the next start (klipper-2)</summary>

- **What you see:** If the line with the version is not among the first ten lines of `printer.cfg`, the next start replaces
  your file by Creality's. Yours is then `printer.cfg.1`.
- **When:** By hand: you deleted the head of the file, wrote your own, or put eight or more lines above it.
- **Where:** `klipper:30` in Creality's image, `klipper:78` in Creality's image
- **How to mend it:** Replace nothing when there is no version (2 lines).
- **In a program of your own:** The printer never replaces a settings file that you wrote.

</details>

<details><summary>An update can throw away your input shaper (klipper-3)</summary>

- **What you see:** An update from an old version throws away the input shaper you measured and takes Creality's values,
  without a word.
- **When:** At an update from a version whose `printer.cfg` has no part for the input shaper.
- **Where:** `klipper:84` in Creality's image
- **How to mend it:** Let measured values win over those of the new file (5 lines).
- **In a program of your own:** What was measured on your printer is never replaced by a value from the factory.

<!-- text: klipper-3 -->

**Upgrade silently drops a saved input shaper calibration (medium)**

**How likely:** always, with an update from a version whose `printer.cfg` has no `[input_shaper]`. **You notice:** your
calibration of the input shaper is replaced by stock's values, without a message.

On an existing unit, `update_config` replaces `printer.cfg` with stock's and appends the old `SAVE_CONFIG` block
(`/etc/init.d/klipper:67-88`). The 1.1.7.0 body defines `[input_shaper]` (`config/F008_CR0CN240319C13/printer.cfg:411-415`),
and `_strip_duplicates` comments out every saved field the body also defines (`configfile.py:200-212`). An upgrade from a
`printer.cfg` without that body section therefore replaces a saved shaper calibration with stock's values, without a message.
Seen in the emulated printer with a used printer's configuration.

<!-- end of the text -->

</details>

<details><summary>Nothing starts Klipper or Fluidd again after a crash (klipper-4)</summary>

- **What you see:** When Klipper or the program behind Fluidd ends by itself, nothing starts it again. The program that
  watches over Creality's own ones does not have them on its list.
- **When:** After a fault: a crash, or no memory left.
- **Where:** `klipper:268` in Creality's image, `moonraker:17` in Creality's image,
  [`monitor.c:18`](../../programs/services/Monitor/UserMain/monitor.c#L18)
- **How to mend it:** Let the system start them again (1 line in each script).
- **In a program of your own:** Every program is started again when it ends, and the screen says that it happened.

</details>

<details><summary>A storage that is not recognised is formatted without a question (preinit-1)</summary>

- **What you see:** When the very beginning of the storage with your data is damaged, the next start does not recognise it
  and formats it without a question. Settings, calibration and all print files are gone.
- **When:** Rare: the first block of the storage is damaged. Other damage, as after a power cut, the printer repairs by
  itself at the start.
- **Where:** `79_format_partition:10` in Creality's image
- **How to mend it:** Look for the spare copies of that block first, and format only after a question (10 lines).
- **In a program of your own:** The printer never deletes your data without a question. It starts without them and says what
  it found.

<!-- text: preinit-1 -->

**The user partition is formatted when it does not look like ext4 (read)**

**How likely:** rare: the first superblock is damaged. **You notice:** calibration, settings and G-code files are gone.

At every boot the script `79_format_partition` runs `mkfs.ext4` on the user partition when `block info` does not report it as
`ext4`. A damaged superblock therefore costs the calibration, the configuration and all files, with no repair tried and no
question. Other damage does not get there: `block info` still sees `ext4`, and later in the start `block mount` calls
`e2fsck` before it mounts (`check_fs` in `/etc/config/fstab`).

<!-- end of the text -->

</details>

<details><summary>After a mistake in a start file there is no rescue start (preinit-2)</summary>

- **What you see:** If a file that you changed keeps the system from starting, there is no rescue start. The Linux that
  Creality took has one; it is switched off.
- **When:** By hand: you changed a file that the start needs.
- **Where:** `30_failsafe_wait:87` in Creality's image
- **How to mend it:** Delete that line (1 line).
- **In a program of your own:** A start without the user's changes, by a button or a long press on the screen.

</details>

<details><summary>Security: the printer's Linux is from 2020 (kernel-4)</summary>

- **What you see:** The printer's Linux is version 5.4.61 of August 2020. That line got corrections until the end of 2025.
  Whether Creality took any of them over is not known.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A kernel that still gets corrections, and updates that bring them.

</details>

<details><summary>A start command that is too long stops the printer from starting (U-Boot-1)</summary>

- **What you see:** The program that starts the printer copies its start command, word by word, into too small a place and
  does not look at the length. With more than eight words the printer probably does not start any more.
- **When:** By hand: you change this setting, for a second system for example.
- **Where:** [system_update.md](../../notes/system_update.md#3-u-boot-environment-two-copies)
- **How to mend it:** Stop at the eighth word (1 line).
- **In a program of your own:** The start command is checked before it is stored.

</details>

</details>

## Annoying, but the print goes on

- <a name="block-mount-1"></a>**A stick with NTFS is repaired without a question.** Use FAT32 or exFAT, and eject the stick
  on the PC before you pull it out.
- <a name="fstab-1"></a>**Every small write goes to the storage at once.**
- <a name="get_sn_macsh-1"></a>**The printer shows up in the router as a new device each time.** Write a network address of
  your own, 12 digits, into `/mnt/UDISK/macaddr.txt`.
- <a name="klipper-5"></a>**Deleted sample prints come back at every start.** Every start copies them again.
- <a name="klipper-6"></a>**The printer's Klipper is from the end of 2022.** Leave it as it is. A newer Klipper put over it
  does not know Creality's parts.
- <a name="klipper-7"></a>**Creality's own parts of Klipper are closed.** Take the modules from this repository. They are
  readable, and run with newer versions of Python too.
- <a name="log-1"></a>**The system's log is lost when you switch off.** Copy `/var/log/messages` to a PC before you switch
  the printer off, if you still can.
- <a name="sysfixtime-1"></a>**The clock starts in 2020 every time.** Look for "Start printer at" in `klippy.log` to tell the
  starts apart.
- <a name="timezonesh-1"></a>**The clock is wrong in summer in some places.** Prints do not suffer from it.
- <a name="kernel-1"></a>**USB boards for Klipper are not found.** Choose a board that talks through a CH340 or CH341.
- <a name="kernel-2"></a>**No VPN and no containers on the printer.** Run them on your router or on another computer.
- <a name="kernel-3"></a>**The source of the printer's Linux is not public.** Ask Creality for it. Linux is under the
  GPL-2.0, which asks for the source from whoever passes Linux on.
- <a name="kernel-5"></a>**Security: the printer has no firewall.** Let your router do it: a network of its own or a guest
  network for the printer.
- <a name="kernel-6"></a>**Another Linux reads the printer's clock fifty years wrong.** Build your kernel with
  linux/kernel/rtc_days.patch.
- <a name="opkg-1"></a>**The printer cannot install more software.** Copy the programs you need to the printer by hand.
- <a name="u-boot-2"></a>**With a Linux of your own no board answers at first.** Let your kernel raise that clock to 100 MHz:
  [docs/hardware.md](../../docs/hardware.md).
- <a name="u-boot-3"></a>**With a Linux of your own the network address changes at each start.** Give the port a fixed
  address in your system.
- <a name="moonraker-1"></a>**An upload that breaks off in Fluidd leaves its part behind.** Look in Fluidd's list of files
  for names that begin with `moonraker.upload` and delete them.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A stick with NTFS is repaired without a question (block-mount-1)</summary>

- **What you see:** A stick with NTFS that Windows did not close properly is repaired when you plug it in, without a
  question. What Windows still wanted to finish on it can be lost.
- **When:** At times: a stick with NTFS that was pulled out of a PC without ejecting it.
- **Where:** `10-mount:60` in Creality's image
- **How to mend it:** Mount such a stick only for reading (3 lines).
- **In a program of your own:** A stick from outside is only read, unless you want to write to it.

</details>

<details><summary>Every small write goes to the storage at once (fstab-1)</summary>

- **What you see:** Everything the printer writes goes to its storage at once, each line of a log as well. That costs time
  and wears the storage.
- **When:** Always.
- **Where:** `fstab:24` in Creality's image, `fstab:30` in Creality's image
- **How to mend it:** Let the system collect what it writes, and write the few important files safely one by one.
- **In a program of your own:** Logs are written in large pieces. Files that must survive a power cut are written so that the
  old or the new one is there.

</details>

<details><summary>The printer shows up in the router as a new device each time (get_sn_mac.sh-1)</summary>

- **What you see:** If the printer has lost its network address, each program that asks gets another one made up on the spot.
  Your router then sees a new device again and again.
- **When:** After a fault: the storage with the printer's numbers is damaged.
- **Where:** `get_sn_mac.sh:81` in Creality's image
- **How to mend it:** Write the made up address into that file once (1 line).
- **In a program of your own:** An address that was made up once stays.

<!-- text: get_sn_mac.sh-1 -->

More under fstab-2.

<!-- end of the text -->

</details>

<details><summary>Deleted sample prints come back at every start (klipper-5)</summary>

- **What you see:** The three sample prints are back after every start when you delete them. They take 7 MB.
- **When:** Always.
- **Where:** `klipper:239` in Creality's image
- **How to mend it:** Copy them only when the printer is new or was reset (3 lines).
- **In a program of your own:** What you delete stays deleted.

</details>

<details><summary>The printer's Klipper is from the end of 2022 (klipper-6)</summary>

- **What you see:** Creality's changes sit in the middle of Klipper's own files, so newer versions do not get in. What came
  later is missing, like the correction for a twisted axis, or Spoolman in the network part (Moonraker).
- **When:** Always.
- **Where:** `Config_Changes.md:11` in Creality's image,
  [klippy_files.md](../../docs/klippy_files.md#what-the-modules-here-need)
- **How to mend it:** Take over single improvements, file by file; the whole is work for weeks.
- **In a program of your own:** Everything that is special about this printer lies in files of its own, so that Klipper,
  Moonraker and Fluidd can be kept up to date.

</details>

<details><summary>Creality's own parts of Klipper are closed (klipper-7)</summary>

- **What you see:** The main parts that Creality wrote for Klipper are delivered compiled, and for Python 3.9 alone. Nobody
  can read or mend them, and with a newer Python they do not load.
- **When:** Always.
- **Where:** [programs.md](../../docs/programs.md#open-source),
  [klippy_files.md](../../docs/klippy_files.md#what-the-modules-here-need)
- **How to mend it:** Publish the source.
- **In a program of your own:** Everything is source code that one can read.

</details>

<details><summary>The system's log is lost when you switch off (log-1)</summary>

- **What you see:** The system's own log lies in memory and is gone when the printer is switched off. After a hang that needs
  switching off nobody can see what happened.
- **When:** After a fault.
- **Where:** `system:5` in Creality's image
- **How to mend it:** Keep the last two starts in the storage (5 lines).
- **In a program of your own:** The log of the last starts survives, also after a hang.

</details>

<details><summary>The clock starts in 2020 every time (sysfixtime-1)</summary>

- **What you see:** After every start the clock says 1 January 2020 until the time comes over the network, and without a
  network it stays so. The logs of all days begin with that date and cannot be told apart by it.
- **When:** Always.
- **Where:** `sysfixtime:11` in Creality's image
- **How to mend it:** Take the date of the newest file when the clock chip is behind it. The part for it is there, but is
  never reached (2 lines).
- **In a program of your own:** The clock never goes back: it starts where it last was, until it gets the real time.

<!-- text: sysfixtime-1 -->

**Logs start in 2020 (seen)**

**How likely:** always. **You notice:** log lines with a wrong date.

`klippy.log` and `master-server.log` begin every boot at 2020-01-01 08:00, because the services start before the clock is
set. The boots of one day overlap in time. Tell them apart by the start line ("Start printer at" in `klippy.log`), not by the
clock.

<!-- end of the text -->

</details>

<details><summary>The clock is wrong in summer in some places (timezone.sh-1)</summary>

- **What you see:** On the east coast of the USA the clock is an hour behind all summer, and no entry of the list is right
  then. In places without summer time, such as Iceland, Arizona or Queensland, it is an hour ahead in summer.
- **When:** Always in summer, in these places.
- **Where:** `timezone.sh:19` in Creality's image, `timezone.sh:18` in Creality's image, `timezone.sh:25` in Creality's
  image, [`ui_Screen_TimezoneSettings.c:64`](../../programs/display_server/k1_horizontal_ui/ui_Screen_TimezoneSettings.c#L64)
- **How to mend it:** A list of places instead of hours. The files for them are in the system (40 lines).
- **In a program of your own:** You choose a place, not a number of hours.

</details>

<details><summary>USB boards for Klipper are not found (kernel-1)</summary>

- **What you see:** A USB board with Klipper on it, such as a probe or a vibration sensor, is not found when you plug it in.
  Creality's Linux has no driver for the usual kind, only for adapters with the chips CH340 and CH341.
- **When:** Always, with such a board.
- **Where:** [hardware.md](../../notes/hardware.md#what-the-kernels-options-leave-out)
- **How to mend it:** Build the driver as a module for this kernel, as programs/touch-drivers/ does for the touch panel (1
  option).
- **In a program of your own:** The drivers for the usual USB boards are in the kernel.

</details>

<details><summary>No VPN and no containers on the printer (kernel-2)</summary>

- **What you see:** A VPN does not run on the printer, and neither do containers such as Docker: the kernel has no tunnel
  device and none of the parts that containers need.
- **When:** Always.
- **Where:** [hardware.md](../../notes/hardware.md#what-the-kernels-options-leave-out)
- **How to mend it:** The tunnel as a module (1 option); containers need a kernel of its own, such as the one of
  linux/kernel/.
- **In a program of your own:** The kernel has a tunnel device, so the printer can be reached safely from outside.

</details>

<details><summary>The source of the printer's Linux is not public (kernel-3)</summary>

- **What you see:** Creality has not put the source of the printer's Linux among its public repositories. The chip maker's
  version is public, but without what Creality changed, so nobody outside can correct a fault in it and be sure of the rest.
- **When:** Always.
- **Where:** [hardware.md](../../notes/hardware.md#what-the-kernels-options-leave-out),
  [programs.md](../../docs/programs.md#what-a-print-needs)
- **How to mend it:** Publish it.
- **In a program of your own:** All sources are public, the kernel's too.

</details>

<details><summary>Security: the printer has no firewall (kernel-5)</summary>

- **What you see:** The printer cannot keep anybody out by itself. Its kernel is built without a firewall.
- **Where:** not said here, because somebody could use it against a printer.
- **In a program of your own:** A firewall that lets in only what you switched on.

</details>

<details><summary>Another Linux reads the printer's clock fifty years wrong (kernel-6)</summary>

- **What you see:** Creality's Linux counts the days in the printer's clock from 2020, every other Linux from 1970. A Linux
  of your own reads a date fifty years too early, and what it sets is fifty years too late for Creality's.
- **When:** By hand: a Linux of your own beside Creality's.
- **Where:** [hardware.md](../../notes/hardware.md#7-rtc-watchdog-thermal-leds-clocks),
  [`rtc_days.patch:2`](../../linux/kernel/rtc_days.patch#L2)
- **How to mend it:** Count from 1970 as everybody does (1 line).

</details>

<details><summary>The printer cannot install more software (opkg-1)</summary>

- **What you see:** There is no program that installs more software. Creality took `opkg` out and left its settings and lists
  behind. Neither of the two addresses in the settings exists.
- **When:** Always.
- **Where:** `distfeeds.conf:1` in Creality's image, `distfeeds.conf:2` in Creality's image, `status:1` in Creality's image
- **How to mend it:** Put the program back and name an address that exists.
- **In a program of your own:** Software comes from a public collection that is looked after.

</details>

<details><summary>With a Linux of your own no board answers at first (U-Boot-2)</summary>

- **What you see:** With a Linux of your own no board answers at first. The program that starts the printer leaves the serial
  ports on a slow clock, and the speed for the boards is then seven percent off.
- **When:** By hand: a current Linux on the printer.
- **Where:** [hardware.md](../../docs/hardware.md#what-a-print-needs)
- **How to mend it:** Set the clock before the kernel starts (1 line).

</details>

<details><summary>With a Linux of your own the network address changes at each start (U-Boot-3)</summary>

- **What you see:** With a Linux of your own the network port gets another hardware address at each start, and your router
  takes the printer for a new device every time. The right one is handed over in a form of Creality's own.
- **When:** By hand: a current Linux on the printer.
- **Where:** [hardware.md](../../notes/hardware.md#6-network)
- **How to mend it:** Put it where Linux looks for it (a few lines).
- **In a program of your own:** The address is the same in every system.

</details>

<details><summary>An upload that breaks off in Fluidd leaves its part behind (moonraker-1)</summary>

- **What you see:** When an upload from Fluidd or from a slicer such as OrcaSlicer breaks off, the part that had arrived
  stays on the storage, up to 1 GB each time. Nothing deletes it, a new start neither. The screen does not show it.
- **When:** After a fault: the network breaks off, or the slicer is closed during the upload.
- **Where:** `file_manager.py:596` in Creality's image, `app.py:888` in Creality's image
- **How to mend it:** Delete the part when the connection closes, and old ones at the start (8 lines).
- **In a program of your own:** What did not arrive whole is deleted at once, and the sender is told.

<!-- text: moonraker-1 -->

Creality's Moonraker was started on a PC. A whole upload arrived, then one that broke off after 400,000 bytes. In the folder
of the print files `moonraker.upload-143497.mru` was left with what had arrived, and it was still there after a new start of
Moonraker.

The list of print files (`/server/files/list`) does not name it, the list of the folder, which Fluidd shows, does. The public
Moonraker collects an upload in `/tmp`, which a new start empties. On this printer `/tmp` is memory and too small for large
files, so Creality collects it on the storage. Older firmware did not, and owners could not send large files.

<!-- end of the text -->

</details>

</details>

## Harmless

- <a name="fstab-2"></a>**The system looks for storage that does not exist.**
- <a name="get_sn_macsh-2"></a>**Asking for the serial number reads all eight stored numbers.**
- <a name="device_manager-3"></a>**The USB watcher crashes when the printer shuts down.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The system looks for storage that does not exist (fstab-2)</summary>

- **What you see:** Four of the places that the system wants to mount do not exist on a K2 Plus.
- **When:** Always.
- **Where:** `fstab:11` in Creality's image, `fstab:17` in Creality's image
- **How to mend it:** Take the lines out (20 lines).

<!-- text: fstab-2 -->

**Scripts in the root filesystem**

| What happens | How likely, and what you notice | Where | How sure |
|---|---|---|---|
| All board updates depend on a serial port the K2 Plus does not use: without `/dev/ttyS4` the updater ends before the first board | never in stock: the port is there. Nothing | `etc/init.d/mcu_update:287` | seen in the emulated printer |
| A printer without a stored network address gets a new random one at every call, so two programs see two addresses | after a fault: a damaged storage. Another network address each time somebody asks | `get_sn_mac.sh:79` | read |
| Nine programs ask `get_sn_mac.sh` for a `customer_id`, which it does not know | always. Nothing | `get_sn_mac.sh` | read |
| The mounts for `/boot`, `/boot-res` and an SD card name devices the K2 Plus does not have | always. Nothing | `etc/config/fstab` | seen |
| Stopping a stopped Klipper prints "Command failed: Not found" and ends with 0. It is not an error | always. A message that looks like an error | `/etc/init.d/klipper` | seen |
| Nine programs hold commands to update a board through a driver (`swd`) that the kernel does not have | never in stock. Nothing | several | seen |

<!-- end of the text -->

</details>

<details><summary>Asking for the serial number reads all eight stored numbers (get_sn_mac.sh-2)</summary>

- **What you see:** Whoever asks for one of the printer's numbers makes it read all eight from the storage. More than twenty
  scripts and programs ask, many of them at every start.
- **When:** Always.
- **Where:** `get_sn_mac.sh:18` in Creality's image
- **How to mend it:** Read only the number that was asked for (10 lines).
- **In a program of your own:** The numbers are read once at the start.

</details>

<details><summary>The USB watcher crashes when the printer shuts down (device_manager-3)</summary>

- **What you see:** When the printer shuts down, the program that watches the USB ports crashes, because it gives the same
  memory back twice.
- **When:** Always, when the printer shuts down by itself.
- **Where:** [`device_manager.c:224`](../../programs/services/device_manager/device_manager.c#L224)
- **How to mend it:** Free the name in the first place (1 line).

<!-- text: device_manager-3 -->

At `0x10c90`: the C library ends the program for it, before it has left the bus and closed its log.

<!-- end of the text -->

</details>

</details>

## Told on another page

- [A second USB stick is not seen](master_server.md#master-server-54)

<!-- end of the issues -->

## For programmers

`klipper` is here `/etc/init.d/klipper`, the script that starts Klipper; the others are scripts and settings of the same
system. [The marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**Time-lapse videos are missing on the screen (seen)**

**How likely:** seen on one printer. **You notice:** the videos are not listed on the screen.

On one printer the recordings show up in Creality Print but not on the touchscreen. Where `display-server` filters them was
not looked for.

**`keybox`, the reader of the printer's secure storage**

The first point is read in the program. For the others stock's program ran in a test, on a storage image in a file.

- A write matches names by their beginning: writing `model_x` replaces `model`.
- One damaged entry in the list of names makes the next write clear the whole list.
- The write protection of an item is not honoured: the check looks at the item's content instead of its header.
- `keybox -w` ends with exit code 0 when the storage is not supported and nothing was written. `keybox -l` ends with 0
  whatever happened.

</details>
