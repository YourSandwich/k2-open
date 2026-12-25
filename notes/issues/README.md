# What goes wrong with a K2 Plus

This is a list of what goes wrong in Creality's software for the K2 Plus, with what an owner can do about it. Some of it
happened on a printer, most was run on a PC with Creality's own programs, and about a third follows from the code: the
column `sure` of [the list](known.tsv) says which. The programs in this repository do the same on purpose: they behave as
Creality's do, mistakes included.

**Ten things worth knowing first.** Numbers 1, 5, 6 and 8 can be dangerous.

<!-- first: mcu-2 box_wrapper-17 printer-5 box_wrapper-92 printer-2 homing-1 heaters-1 master-server-2 master-server-21 web-server-1 -->
1. [A broken nozzle sensor: full heat for a minute, nobody stops
   it](mcu_firmware.md#a-broken-nozzle-sensor-full-heat-for-a-minute-nobody-stops-it). Stay beside the printer while it
   heats, and switch it off when a temperature shows nonsense. How to put the boards' own stop back:
   [firmware/main_and_nozzle](../../firmware/main_and_nozzle).
2. [A new spool can keep the settings of the old one](box_wrapper.md#a-new-spool-can-keep-the-settings-of-the-old-one). Set
   kind and colour on the screen each time a spool has no tag. During a print put in only the same filament.
3. [A height you correct on the screen is gone at the next
   print](klipper.md#a-height-you-correct-on-the-screen-is-gone-at-the-next-print). Enter the correction in your slicer, as
   the Z offset of the printer. It then holds for every file.
4. [A change of filament can get stuck after a long hot
   time](box_wrapper.md#a-change-of-filament-can-get-stuck-after-a-long-hot-time). Print PLA with the lid and the door open,
   and not together with ASA or ABS. Plan few changes. That should lower the risk, no more. If it happens: see
   [FO2845](../../docs/errors.md#2845).
5. [Heat that you switch on by hand never goes off by
   itself](klipper.md#heat-that-you-switch-on-by-hand-never-goes-off-by-itself). Switch the heaters off yourself, and look
   after a print that has paused.
6. [Home drives a finished part into the nozzle](prtouch_v3_wrapper.md#home-drives-a-finished-part-into-the-nozzle). Take the
   part off before you press Home or start anything.
7. [A print does not wait until a hot bed has cooled
   down](mcu_firmware.md#a-print-does-not-wait-until-a-hot-bed-has-cooled-down). Let the bed cool to the new temperature
   before you start the next print.
8. [The stop button can take minutes, or do nothing at
   all](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all). Use the emergency stop in Fluidd on port
   4408, or switch the printer off.
9. [A system update deletes your own files beside printer.cfg](master_server.md#master-server-21). Copy the folder with the
   configuration to your PC before an update.
10. [Security: everybody in your network can control the
    printer](web_server.md#security-everybody-in-your-network-can-control-the-printer). Keep the printer in a network of its
    own, together with the PC that has the slicer, and never open its ports to the internet.
<!-- end of the first -->

## The pages

Every page begins with what one meets most often. Then come all issues, the worst first. The part for programmers is folded.

| When you | Look at |
|---|---|
| print with the CFS or from the spool holder | [CFS](box_wrapper.md), [the CFS box](cfs_firmware.md), [the CFS Pro](cfs_pro.md), [spool holder](filament_rack_wrapper.md) |
| heat up, home, measure the bed | [heaters, main board and nozzle board](mcu_firmware.md), [homing and the bed](prtouch_v3_wrapper.md) |
| start, stop or watch a print | [print control](master_server.md), [Klipper and its settings](klipper.md), [the screen](display_server.md), [cameras](camera.md), [checks with the camera](ai.md) |
| use a slicer, the app or the network | [control over the network](web_server.md), [phone app, cloud and what the printer sends](app_server.md), [Wi-Fi, sounds and logs](services.md), [the Wi-Fi library](vendor_tools.md) |
| update the printer or switch it on | [updates of the printer and its boards](flashing.md), [start, clock and storage](system.md) |
| look after the machine | [motors](motor_control_wrapper.md), [belt tension](belt_mdl.md), [vibration calibration](input_shaper.md) |
| write a program of your own | [rules for a better firmware](better.md), [the cable to CFS and motors](serial_485_wrapper.md), [its port](serial_485_queue.md), [move planner](mymovie.md), [flush volume](filament_change.md) |

What a number on the screen means is in [docs/errors.md](../../docs/errors.md). Two faults that leave a heater on are told at
length in [docs/bugs.md](../../docs/bugs.md).

## For programmers

### The list

[`known.tsv`](known.tsv) has one line for each issue: the part, what goes wrong and when, what you can do, how sure, the
place in the source, how to mend it, and what a program of your own should do instead. The open part of the pages is made
from it:

```bash
python3 -I tests/known_issues.py    # checks the list: its words, and that every place exists
python3 -I tools/issue_pages.py     # writes the pages; with --check it only says whether they fit the list
```

Change the list, not the page. The texts between `<!-- text: ID -->` and `<!-- end of the text -->` are kept as
they are. An issue that says what a program of your own should do also needs a rule on [better.md](better.md): the tool names
those that have none. A place that begins with `image:` is in a file that only Creality's image has, below
`usr/share/klipper`.

It holds for firmware `1.1.7.0` to `1.1.8.2`, unless an entry says otherwise. A weak spot that somebody could use against a
printer is named by its kind only: no address, no size, not what sets it off.

### How sure

The column `sure` of the list says where an entry comes from: `seen` on a printer, `played` on a PC with Creality's own
programs, or `read` in the code. The folded texts use these words:

| Word | Means |
|---|---|
| **seen** | it happened on a printer, stands in its log, or showed in a run of stock's own program |
| **emulated** | it happened with stock's own files and firmware in the emulated printer (`tests/emulator/`) |
| **replayed**, **tested** | stock's own function or program was run with that input and did it |
| **read** | it follows from the code, or from its decompiled form |
| **inference** | a conclusion from the above that was not shown |

### How likely

Each entry says when it happens. The words name the condition, not a number:

| Word | Means |
|---|---|
| **always** | it happens in normal use, every time the thing it is about is used |
| **at times** | in normal use, but only when something particular comes together |
| **after a fault** | something else has to go wrong first: a load that fails, a message that is lost, a damaged file |
| **by hand** | it takes a command, a setting or an edited file that stock does not send or ship |
| **never in stock** | no part of stock gets there. It matters to whoever uses the code for something else |
| **not known** | it depends on something that only a printer can show |

### The marks

The pages of the single modules use two more marks. An entry without a mark was seen in a run of stock's module: the letter S
and a name in brackets point at the recorded call in `notes/`, the letter D at the note in the same folder. An entry marked
**CANDIDATE** was only read. The word in brackets
after a title is the weight: high, medium, low, or cosmetic.

"Improvements" and "Overhaul ideas" at the end of a page are for people who write something better. They say where an idea
belongs: in Klipper itself, or in a program of its own in Rust.

An address in a table is the one of the function in Creality's file.
