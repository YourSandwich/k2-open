# Rules for a better firmware

For everybody who writes a firmware for the K2 Plus, or a part of one. Each rule comes from issues that Creality's version
has. They are folded below it: open them to see what happens today, where it stands in the source, and how much work it is to
mend it there. What saves a printer or a print comes first. The heading says how it should be, the text below it what the
printer does today.

What the printer could do and does not is [at the end](#what-owners-miss).

## Heat

### A heater can always be switched off, and its board does it alone when something is wrong

A nozzle sensor that breaks while the nozzle heats up leaves the heater at full power for 61 seconds: the order to switch off
waits behind the heating itself. The boards only send a note when a temperature is impossible. To switch off without waiting
is two lines in Klipper, and the boards' own stop is ready as a patch in
[firmware/main_and_nozzle](../../firmware/main_and_nozzle).

<!-- behind: mcu-2 mcu-1 printer-1 reactor-1 mcu-3 -->
<details><summary>5 issues behind it: 4 dangerous, 1 can cost a print</summary>

- [A broken nozzle sensor: full heat for a minute, nobody stops
  it](mcu_firmware.md#a-broken-nozzle-sensor-full-heat-for-a-minute-nobody-stops-it)
- [A broken temperature sensor no longer stops the
  board](mcu_firmware.md#a-broken-nozzle-sensor-full-heat-for-a-minute-nobody-stops-it)
- [The watch over the nozzle's heater is three times slower than
  usual](klipper.md#the-watch-over-the-nozzles-heater-is-three-times-slower-than-usual)
- [A watch that fails once stays off, and nobody is told](klipper.md#a-watch-that-fails-once-stays-off-and-nobody-is-told)
- [A sensor with a short circuit is not noticed, and the print goes
  cold](mcu_firmware.md#a-sensor-with-a-short-circuit-is-not-noticed-and-the-print-goes-cold)

</details>
<!-- end of the behind -->

### Heat ends with the job it was made for, and the motors rest with it

Nothing switches the heaters off by itself. Heat by hand stays on for days, and a levelling that fails leaves nozzle and bed
hot. A time limit is one line in `printer.cfg`, **but it ends a paused print too:** the bed gets cold, the motors let go, and
the print cannot go on. So a paused print needs a rule of its own: it keeps the bed warm for some hours and says so before it
lets go. The motors stay under power after a print, for days if you let them: three lines.

<!-- behind: printer-2 master-server-83 box_wrapper-82 box_wrapper-84 box_wrapper-90 box_wrapper-25 master-server-57 printer-18 virtual_sdcard-1 master-server-58 homing-5 printer-25 gcode_move-4 -->
<details><summary>13 issues behind it: 10 dangerous</summary>

- [Heat that you switch on by hand never goes off by
  itself](klipper.md#heat-that-you-switch-on-by-hand-never-goes-off-by-itself)
- [OK on a message while filament loads leaves the nozzle
  hot](master_server.md#ok-on-a-message-while-filament-loads-leaves-the-nozzle-hot)
- [Retry at the end of a print leaves the nozzle at full
  heat](box_wrapper.md#retry-at-the-end-of-a-print-leaves-the-nozzle-at-full-heat)
- [An unanswered message of the CFS can leave the nozzle
  hot](box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot)
- [A message at the start of a filament change leaves the nozzle
  hot](box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot)
- [Load and Unload heat the nozzle while an old message is
  open](box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot)
- [The heaters never switch off by themselves](klipper.md#heat-that-you-switch-on-by-hand-never-goes-off-by-itself)
- [A levelling that fails leaves nozzle and bed hot](klipper.md#a-levelling-that-fails-leaves-nozzle-and-bed-hot)
- [A print from Fluidd can hang while hot, and Stop does
  nothing](klipper.md#a-print-from-fluidd-can-hang-while-hot-and-stop-does-nothing)
- [A load or an unload that breaks off can leave the nozzle
  hot](master_server.md#ok-on-a-message-while-filament-loads-leaves-the-nozzle-hot)
- [A failed probing does not lower the bed](prtouch_v3_wrapper.md#homing-5)
- [The motors stay under power after a print](klipper.md#printer-25)
- [After a power cut, Resume without filament hangs while
  hot](klipper.md#after-a-power-cut-resume-without-filament-hangs-while-hot)

</details>
<!-- end of the behind -->

### The dryer is a heater like the others: what is hot is shown as hot

The dryer of the CFS Pro can heat while box and screen say "off", and its sign for hot goes out while it is still 85 °C
inside. A sign that follows the temperature, and no change of a dryer that is off: five lines.

<!-- behind: cfs6-1 cfs6-5 cfs6-3 box_wrapper-40 box_wrapper-41 box_wrapper-42 box_wrapper-44 box_wrapper-46 cfs6-4 -->
<details><summary>9 issues behind it: 2 dangerous</summary>

- [The dryer can heat while box and screen say off](cfs_pro.md#the-dryer-can-heat-while-box-and-screen-say-off)
- [The sign for hot goes out while it is still 85 °C
  inside](cfs_pro.md#the-sign-for-hot-goes-out-while-it-is-still-85-c-inside)
- [The dryer shows more degrees than it measures](cfs_pro.md#cfs6-3)
- [The dryer cannot be stopped while it reports a fault](box_wrapper.md#box_wrapper-40)
- [Pause and Continue of the dryer do nothing](box_wrapper.md#box_wrapper-41)
- [A running dryer counts as stopped after a restart](box_wrapper.md#box_wrapper-42)
- [Started from the app, the dryer stays off and does not say why](box_wrapper.md#box_wrapper-44)
- [PC, PP, PPS and PA6-CF are dried too cool](box_wrapper.md#box_wrapper-46)
- [Putting a spool in ends the drying](cfs_pro.md#cfs6-4)

</details>
<!-- end of the behind -->

### Nothing is printed before the temperature is right, from below or from above

A PLA print right after one in ABS begins on a bed of up to 100 °C, because the printer waits only for a bed that is too
cold. After a push against a clog the print goes on while the nozzle is still too hot. Both waits are two or three lines.

<!-- behind: heaters-1 motor_control_wrapper-8 printer-7 heaters-2 prtouch_v3_wrapper-10 heaters-3 -->
<details><summary>6 issues behind it: 3 can cost a print</summary>

- [A print does not wait until a hot bed has cooled
  down](mcu_firmware.md#a-print-does-not-wait-until-a-hot-bed-has-cooled-down)
- [The print goes on while the nozzle is still too
  hot](motor_control_wrapper.md#a-clogging-nozzle-leaves-gaps-and-the-screen-says-nothing)
- [A start code without temperatures stops the printer](klipper.md#a-start-code-without-temperatures-stops-the-printer)
- [After you stop a print, the next one can begin too cold](mcu_firmware.md#heaters-2)
- [A change of the nozzle's temperature moves the height at once](prtouch_v3_wrapper.md#prtouch_v3_wrapper-10)
- [A temperature that is too high is not refused](mcu_firmware.md#heaters-3)

</details>
<!-- end of the behind -->

### The chamber has a temperature like the nozzle and the bed

A broken chamber heater is reported after four days, a door left open can end the print, and a file that waits for the
chamber can wait for ever. Say after some minutes how warm the chamber will get, pause instead of stopping, and let parts of
ABS, ASA and PC cool down slowly.

<!-- behind: printer-15 printer-4 printer-3 printer-20 printer-10 temperature_fan-1 -->
<details><summary>6 issues behind it: 1 can cost a print</summary>

- [A chamber that cools down can end a long print](klipper.md#a-chamber-that-cools-down-can-end-a-long-print)
- [The wait for the chamber's temperature has no end](klipper.md#printer-4)
- [A chamber heater that does not heat is reported after four days](klipper.md#printer-4)
- [No slow cooling after ABS, ASA or PC](klipper.md#printer-20)
- [The chamber is heated only from 41 °C](klipper.md#printer-10)
- [The fan at the back knows only off and full](mcu_firmware.md#temperature_fan-1)

</details>
<!-- end of the behind -->

### A fan does what it is told, and the one at the hotend is always watched

After one resume nobody watches the hotend's fan any more. An order for a fan that the printer does not have switches the
part fan instead, and 10 % becomes 19 %.

<!-- behind: master-server-14 master-server-84 printer-6 printer-8 printer-9 web-server-24 printer-26 printer-28 -->
<details><summary>8 issues behind it: 3 can cost a print</summary>

- [A Resume from the app can end the watch over the hotend's
  fan](master_server.md#a-resume-from-the-app-can-end-the-watch-over-the-hotends-fan)
- [A fan of the hotend that gets slow is never
  reported](master_server.md#a-fan-of-the-hotend-that-gets-slow-is-never-reported)
- [A fan that the printer does not have switches the part fan
  instead](klipper.md#a-fan-that-the-printer-does-not-have-switches-the-part-fan-instead)
- [Fans turn faster than the slicer asks for](klipper.md#printer-8)
- ["Fan off" stops the side fan too](klipper.md#printer-9)
- [The fans can only be switched on and off from the network](web_server.md#web-server-24)
- [On some printers the part fan switches up to two seconds too early](klipper.md#printer-26)
- [An exhaust fan that the slicer switches on after a print never stops](klipper.md#printer-28)

</details>
<!-- end of the behind -->

## Stop, pause and resume

### Stop works at once, from everywhere, whatever the printer does

The screen has no emergency stop. Its Stop does nothing while a print starts, pauses or resumes, and at other times it waits
for Klipper's answer without a limit. Stop needs a way of its own that waits for nobody, with the heaters off after three
seconds at the latest: about 25 lines in the main program and 30 in the screen.

<!-- behind: display-server-1 master-server-2 master-server-15 master-server-18 web-server-12 libcrealitycloud.so-8 -->
<details><summary>6 issues behind it: 2 dangerous, 1 can cost a print</summary>

- [No emergency stop on the screen, and Stop does nothing at
  times](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all)
- [The stop button can take minutes, or do nothing at
  all](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all)
- [With many orders waiting, the next one is thrown away, also
  stop](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all)
- [The start of a print can block the screen, the app and
  stop](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all)
- [While the logs are packed, the slicer's stop button does nothing](web_server.md#web-server-12)
- [The app's stop button can take 20 seconds](app_server.md#libcrealitycloudso-8)

</details>
<!-- end of the behind -->

### Every wait has an end and can be broken off

A Retry can lock the printer, Stop too, because it waits for a temperature that somebody else has changed meanwhile. One
function for all waits has a limit, can be cancelled, and says what it waits for.

<!-- behind: box_wrapper-49 prtouch_v3_wrapper-7 filament_rack_wrapper-6 master-server-31 master-server-29 display-server-51 libwifimg-v2.0.so-2 libshm.so-1 -->
<details><summary>8 issues behind it: 1 can cost a print</summary>

- [A message while the nozzle heats can lock the printer, Stop
  too](box_wrapper.md#a-message-while-the-nozzle-heats-can-lock-the-printer-stop-too)
- [A test command for the levelling sensor can hang the printer](prtouch_v3_wrapper.md#prtouch_v3_wrapper-7)
- [A change at the spool holder does not notice that you cancelled](filament_rack_wrapper.md#filament_rack_wrapper-6)
- [The screen can stay at "preparing" for ever](master_server.md#master-server-31)
- [A crashed camera program leaves the test before a print hanging](master_server.md#master-server-29)
- [The self-check waits for ever when nozzle or bed stay cold](display_server.md#display-server-51)
- [A search for Wi-Fi networks can go on for ever](vendor_tools.md#libwifimg-v20so-2)
- [A program killed at the wrong moment stops the camera](camera.md#libshmso-1)

</details>
<!-- end of the behind -->

### A running print takes only orders that belong to it

Home, a move or a load from the app or the slicer is passed on in the middle of a print and ruins it. One place that refuses
them is about ten lines.

<!-- behind: master-server-4 master-server-5 motor_control_wrapper-17 motor_control_wrapper-19 -->
<details><summary>4 issues behind it: 3 can cost a print</summary>

- [Homing, moving or loading from app or slicer ruins a running
  print](master_server.md#homing-moving-or-loading-from-app-or-slicer-ruins-a-running-print)
- [After homing during a print, pause and resume do
  nothing](master_server.md#homing-moving-or-loading-from-app-or-slicer-ruins-a-running-print)
- [A call from the network can cut the axes' power in
  mid-print](motor_control_wrapper.md#a-call-from-the-network-can-cut-the-axes-power-in-mid-print)
- [The command for the extruder's self-help never looks what is going on](motor_control_wrapper.md#motor_control_wrapper-19)

</details>
<!-- end of the behind -->

### A pause goes on at the same point, and cancel is one way

A second Resume, pressed while the first one still heats, switches the nozzle's heat off: three lines. An error of the box
while Resume runs leaves the print at 140 °C, and no later Resume heats again: four lines. After Pause and Resume a file with
several colours prints some lines twice. A pause written as `M0` or `M601` is passed over. And a part that fails cannot be
left out while it is being printed, which is when you want it.

<!-- behind: printer-23 printer-31 box_wrapper-85 box_wrapper-80 box_wrapper-91 virtual_sdcard-4 exclude_object-1 gcode-6 pause_resume-2 pause_resume-3 printer-27 -->
<details><summary>11 issues behind it: 7 can cost a print</summary>

- [A second Resume switches the nozzle's heat off](klipper.md#a-second-resume-switches-the-nozzles-heat-off)
- [What you set in a pause is gone when the print goes on](klipper.md#printer-31)
- [Retry after a failed load by hand starts the print
  again](box_wrapper.md#retry-after-a-failed-load-by-hand-starts-the-print-again)
- [An error of the box during Resume leaves the nozzle at 140
  °C](box_wrapper.md#an-error-of-the-box-during-resume-leaves-the-nozzle-at-140-c)
- [Resume can print the new filament at the heat of the old
  one](box_wrapper.md#resume-can-print-the-new-filament-at-the-heat-of-the-old-one)
- [After Pause and Resume some lines are printed twice](klipper.md#after-pause-and-resume-some-lines-are-printed-twice)
- [The part that is being printed cannot be left out](klipper.md#the-part-that-is-being-printed-cannot-be-left-out)
- [A pause that a slicer writes as M0 or M601 is passed
  over](klipper.md#a-pause-that-a-slicer-writes-as-m0-or-m601-is-passed-over)
- [A cancel wipes and parks twice](klipper.md#pause_resume-2)
- [You cannot tell a running print to pause at a layer](klipper.md#pause_resume-3)
- [A pause leaves little room above a tall part](klipper.md#printer-27)

</details>
<!-- end of the behind -->

### A print can be taken up again at any height

After a power cut the interrupted layer is printed again from its beginning, in the first millimetre there is no resume at
all, and nobody looks whether the same spools are in place. Store the place and the temperature themselves, compare each
slot, and let each step of the resume succeed before the next one starts.

<!-- behind: virtual_sdcard-5 virtual_sdcard-6 virtual_sdcard-21 gcode-4 gcode_move-2 master-server-9 web-server-7 bl24c16f-1 virtual_sdcard-7 virtual_sdcard-16 -->
<details><summary>10 issues behind it: 7 can cost a print</summary>

- [After a power cut a part of one layer is printed twice](klipper.md#after-a-power-cut-a-part-of-one-layer-is-printed-twice)
- [A power cut in the first millimetre ends the print](klipper.md#a-power-cut-in-the-first-millimetre-ends-the-print)
- [After a power cut the printer can stand hot while it searches](klipper.md#virtual_sdcard-21)
- [After a power cut the nozzle can have the wrong
  temperature](klipper.md#after-a-power-cut-the-nozzle-can-have-the-wrong-temperature)
- [A resume after a power cut goes on although a step
  failed](klipper.md#a-resume-after-a-power-cut-goes-on-although-a-step-failed)
- [After a power cut nobody checks that the same spools are in
  place](master_server.md#after-a-power-cut-nobody-checks-that-the-same-spools-are-in-place)
- [A replaced print file can ruin the print after a power
  cut](web_server.md#a-replaced-print-file-can-ruin-the-print-after-a-power-cut)
- [A fault of the memory for power cuts ends the whole
  print](klipper.md#a-fault-of-the-memory-for-power-cuts-ends-the-whole-print)
- [Switching off "resume after a power cut" switches off more than that](klipper.md#virtual_sdcard-7)
- [A cancelled print cannot be taken up again](klipper.md#virtual_sdcard-16)

</details>
<!-- end of the behind -->

## Motors and moves

### A motor's fault always stops the move, and it costs a pause, not the print

Any fault of an X, Y or Z motor cancels the print. But when its one message gets lost, or after a cutter calibration that
broke off, nothing stops at all, and a belt whose sensor stands still is tightened on and on. To pause, home X and Y and go
on from the same layer is about 40 lines.

<!-- behind: motor_control_wrapper-1 motor_control_wrapper-4 motor_control_wrapper-5 motor_control_wrapper-25 motor_control_wrapper-7 mot_023-9 homing-2 motor_control_wrapper-14 mot_023-10 belt_mdl-4 belt_mdl-1 belt_mdl-2 -->
<details><summary>12 issues behind it: 2 dangerous, 3 can cost a print</summary>

- [After a failed cutter calibration a blocked axis is
  ignored](motor_control_wrapper.md#after-a-failed-cutter-calibration-a-blocked-axis-is-ignored)
- [A blocked axis can stay without a message](motor_control_wrapper.md#a-blocked-axis-can-stay-without-a-message)
- [A blocked axis always costs the print](motor_control_wrapper.md#a-blocked-axis-always-costs-the-print)
- [After a motor fault the printer needs a restart and does not say so](motor_control_wrapper.md#motor_control_wrapper-25)
- [After a broken-off self-help the extruder's faults are
  ignored](motor_control_wrapper.md#a-clogging-nozzle-leaves-gaps-and-the-screen-says-nothing)
- [A dead angle sensor is reported as a blocked axis](motor_control_wrapper.md#mot_023-9)
- [A fault of a bed motor during Home ends in "internal error"](prtouch_v3_wrapper.md#homing-2)
- [A message about a bed motor names the wrong one](motor_control_wrapper.md#motor_control_wrapper-14)
- [A motor board that gets too hot only sends a warning](motor_control_wrapper.md#mot_023-10)
- [A belt sensor that stands still lets the printer tighten on and
  on](belt_mdl.md#a-belt-sensor-that-stands-still-lets-the-printer-tighten-on-and-on)
- [A belt that is too tight is never loosened](belt_mdl.md#belt_mdl-1)
- [A slack belt can give the message "abnormal belt tension"](belt_mdl.md#belt_mdl-2)

</details>
<!-- end of the behind -->

### Nothing moves that nobody ordered

A new Z offset drives the bed up, also with a finished part on it, and a routine question to the CFS can park the head. A
setting or a question never moves anything. Where a move helps, it is a step of its own, with a question.

<!-- behind: master-server-1 box_wrapper-10 master-server-16 box_wrapper-27 box_wrapper-29 motor_control_wrapper-16 cfs0-6 extruder-2 -->
<details><summary>8 issues behind it: 1 dangerous, 2 can cost a print</summary>

- [A new Z offset drives the bed up, also with a part on
  it](master_server.md#a-new-z-offset-drives-the-bed-up-also-with-a-part-on-it)
- [The printer hangs when a spool ends at the wrong
  moment](box_wrapper.md#the-printer-hangs-when-a-spool-ends-at-the-wrong-moment)
- [The check for waste drives the head aside also when it cannot pause](master_server.md#master-server-16)
- [The print pauses because of a routine question to the box](box_wrapper.md#box_wrapper-27)
- [The extruder turns by itself when you push filament in](box_wrapper.md#box_wrapper-29)
- [After a fault a motor is switched on again and moves by a hair](motor_control_wrapper.md#motor_control_wrapper-16)
- [A spool pushed in during a colour change stops the print](cfs_firmware.md#cfs0-6)
- [With a 0.8 mm nozzle, prints with the CFS stop with
  BM2355](klipper.md#with-a-08-mm-nozzle-prints-with-the-cfs-stop-with-bm2355)

</details>
<!-- end of the behind -->

### The printer knows where its axes are, and says so when it does not

After a failed Home the printer believes a wrong place, a step that comes too late is only moved a little, and the cutter's
position is saved although the calibration calls it wrong. Better: after an error no axis counts as homed, and a late step is
told with the height at which it happened.

<!-- behind: motor_control_wrapper-2 homing-7 homing-4 box_wrapper-30 motor_control_wrapper-3 display-server-3 mcu0_140-1 mot_023-2 mot_023-4 homing-8 master-server-85 homing-9 -->
<details><summary>12 issues behind it: 2 dangerous, 4 can cost a print</summary>

- [A move right after switching on can turn an axis the wrong
  way](motor_control_wrapper.md#a-move-right-after-switching-on-can-turn-an-axis-the-wrong-way)
- [After a failed Home the printer believes a wrong place](prtouch_v3_wrapper.md#homing-7)
- [After an interrupted flush, Home first moves blindly](prtouch_v3_wrapper.md#homing-4)
- ["Must home axis first" stops a change](box_wrapper.md#box_wrapper-30)
- [A wrong cutter position is saved although the calibration
  failed](motor_control_wrapper.md#a-wrong-cutter-position-is-saved-although-the-calibration-failed)
- [Moving by hand during a pause can hit the part](display_server.md#display-server-3)
- [Late steps come out in one burst instead of stopping the print](mcu_firmware.md#mcu0_140-1)
- [An axis loses its place when a motor's setting changes during a
  move](motor_control_wrapper.md#an-axis-loses-its-place-when-a-motors-setting-changes-during-a-move)
- [While settings are saved the motor holds against nothing](motor_control_wrapper.md#mot_023-4)
- [A print starts although X never found its end](prtouch_v3_wrapper.md#a-print-starts-although-x-never-found-its-end)
- [After a failed first Home the printer moves again by
  itself](master_server.md#after-a-failed-first-home-the-printer-moves-again-by-itself)
- [A print starts beside its place although X reported an
  error](prtouch_v3_wrapper.md#a-print-starts-although-x-never-found-its-end)

</details>
<!-- end of the behind -->

### A helper leaves the printer as it found it

An error in the middle of a filament change can make all later moves end in the wrong place, and a levelling that fails
leaves the filament sensor off. Whoever changes a mode, a speed or a switch for a moment gives it back on every way out.

<!-- behind: box_wrapper-13 box_wrapper-23 box_wrapper-22 printer-21 prtouch_v3_wrapper-5 prtouch_v3_wrapper-6 prtouch_v3_wrapper-2 box_wrapper-54 box_wrapper-55 gcode_move-3 printer-17 printer-22 -->
<details><summary>12 issues behind it: 4 can cost a print</summary>

- [After an error the head moves to the wrong places](box_wrapper.md#after-an-error-the-head-moves-to-the-wrong-places)
- [The filament leaves the nozzle after a change with absolute
  extrusion](box_wrapper.md#files-of-other-slicers-can-spoil-a-print-with-the-cfs)
- [The head can hit a curled edge during a change](box_wrapper.md#the-head-can-hit-a-curled-edge-during-a-change)
- [After a failed levelling, Fluidd prints on when the spool is
  empty](klipper.md#after-a-failed-levelling-fluidd-prints-on-when-the-spool-is-empty)
- [After a failed measurement the nozzle presses twice as hard](prtouch_v3_wrapper.md#prtouch_v3_wrapper-5)
- [A levelling with wrong settings leaves the head too fast](prtouch_v3_wrapper.md#prtouch_v3_wrapper-6)
- [The check for the plate forgets the bed and switches the nozzle off](prtouch_v3_wrapper.md#prtouch_v3_wrapper-2)
- [The speed is back at 100 % after a failed change](box_wrapper.md#box_wrapper-54)
- [The printer stays slow after a failed cut](box_wrapper.md#box_wrapper-55)
- [After a cancel the head first drives to the front left corner](klipper.md#gcode_move-3)
- [A flow changed in Fluidd holds for the next print too](klipper.md#printer-17)
- [Quiet mode takes one pressure advance for every filament](klipper.md#printer-22)

</details>
<!-- end of the behind -->

### The printer feels wear and says so before a print is lost

Each motor's board knows how much force its motor needs and how warm it is, and no program asks. A dry rod or a worn bearing
shows up only when the axis blocks. One run over the whole length now and then, compared with the day the printer was new, is
about 60 lines.

<!-- behind: motor_control_wrapper-24 motor_control_wrapper-23 virtual_sdcard-17 -->
<details><summary>3 issues behind it</summary>

- [The motors feel dirt and wear, and nobody asks them](motor_control_wrapper.md#motor_control_wrapper-24)
- [The motors measure their heat, and nobody can see it](motor_control_wrapper.md#motor_control_wrapper-23)
- [The reminder for the CFS's desiccant counts hours, not humidity](klipper.md#virtual_sdcard-17)

</details>
<!-- end of the behind -->

## Home, bed and calibrations

### The printer knows what stands on the bed, and how high it is

Home raises the bed quickly, and a finished part on it hits the nozzle. When parts are printed one after another, a cancel
lifts the head by 2 mm and crosses the bed, also where a taller part stands. Remember the parts until somebody says that they
are gone, and stay above the highest one: about ten lines, and four for the cancel.

<!-- behind: homing-1 printer-24 master-server-72 -->
<details><summary>3 issues behind it: 1 dangerous</summary>

- [Home drives a finished part into the nozzle](prtouch_v3_wrapper.md#home-drives-a-finished-part-into-the-nozzle)
- [A cancel can drive the head into finished parts](klipper.md#printer-24)
- [A print cannot start at a set time](master_server.md#master-server-72)

</details>
<!-- end of the behind -->

### A bed that could not be levelled or measured is not printed on

When the bed cannot be straightened, Home goes on, and most steps before a print are sent without a look at the answer.
Better: a step that failed stays failed, and the screen names it.

<!-- behind: homing-3 z_tilt-1 master-server-13 prtouch_v3_wrapper-4 -->
<details><summary>4 issues behind it: 3 can cost a print</summary>

- [Home goes on when the bed could not be
  straightened](prtouch_v3_wrapper.md#home-goes-on-when-the-bed-could-not-be-straightened)
- [A bed that gets more crooked with each try is only a
  warning](prtouch_v3_wrapper.md#a-bed-that-gets-more-crooked-with-each-try-is-only-a-warning)
- [The print starts although a step before it failed](master_server.md#the-print-starts-although-a-step-before-it-failed)
- [Home can fail although its last try was good](prtouch_v3_wrapper.md#prtouch_v3_wrapper-4)

</details>
<!-- end of the behind -->

### A measurement of the bed belongs to a plate and a temperature

The bed goes on bending for half an hour after it is hot, and the printer measures it after some minutes. A print from Fluidd
takes the older measurement, also when the plate was changed. With a hot bed the first layer depends on how the bed was
measured. And a height that you correct on the screen is gone at the next print. Keep mesh and height with the plate, the
nozzle and the temperature, and show the mesh on the screen, how old it is and which corner is off.

<!-- behind: bed_mesh-1 prtouch_v3_wrapper-3 master-server-80 printer-5 virtual_sdcard-10 prtouch_v3_wrapper-13 display-server-30 display-server-60 -->
<details><summary>8 issues behind it: 4 can cost a print</summary>

- [Without a stored measurement a print starts on an unmeasured
  bed](prtouch_v3_wrapper.md#without-a-stored-measurement-a-print-starts-on-an-unmeasured-bed)
- [With a hot bed the first layer depends on how the bed was
  measured](prtouch_v3_wrapper.md#with-a-hot-bed-the-first-layer-depends-on-how-the-bed-was-measured)
- [The bed is measured before it has stopped moving](master_server.md#the-bed-is-measured-before-it-has-stopped-moving)
- [A height you correct on the screen is gone at the next
  print](klipper.md#a-height-you-correct-on-the-screen-is-gone-at-the-next-print)
- [Prints from Fluidd measure the bed only once after switching on](klipper.md#virtual_sdcard-10)
- [The measurement of a print's area is not kept](prtouch_v3_wrapper.md#prtouch_v3_wrapper-13)
- [Ten pages that nothing opens](display_server.md#display-server-30)
- [Nothing tells you how crooked the bed is](display_server.md#display-server-60)

</details>
<!-- end of the behind -->

### A calibration counts when its result was read back

A calibration of Y alone overwrites X, the console command that measures pressure advance never works, the test for the flow
hardly looks at its own pictures, and the vibration sensor loses three quarters of its readings. Show what will change before
it is saved, and read it back afterwards.

<!-- behind: belt_mdl-3 motor_control_wrapper-13 prtouch_v3_wrapper-8 prtouch_v3_wrapper-9 EMdetection-1 resonance_tester-1 resonance_tester-2 shaper_calibrate-1 resonance_tester-4 noz0_130-1 master-server-40 master-server-59 display-server-57 calc_psd-1 -->
<details><summary>14 issues behind it: 1 can cost a print</summary>

- [A calibration of the belts that was not saved is not noticed](belt_mdl.md#belt_mdl-3)
- [The cutter calibration can end without saying that it failed](motor_control_wrapper.md#motor_control_wrapper-13)
- [The built-in test for pressure advance never works](prtouch_v3_wrapper.md#prtouch_v3_wrapper-8)
- [The test for pressure advance has three more mistakes](prtouch_v3_wrapper.md#prtouch_v3_wrapper-8)
- [The test for the flow hardly looks at its own pictures](ai.md#emdetection-1)
- [Calibrating Y alone overwrites X](input_shaper.md#calibrating-y-alone-overwrites-x)
- [A vibration calibration is saved although it says it is not](input_shaper.md#resonance_tester-2)
- [The vibration calibration tries three of five methods](input_shaper.md#shaper_calibrate-1)
- [A rail that sticks a little spoils the vibration calibration](input_shaper.md#resonance_tester-4)
- [The vibration sensor loses three quarters of its readings](mcu_firmware.md#noz0_130-1)
- [The result of the bed's PID test gets lost](master_server.md#master-server-40)
- [The test for pressure advance can leave pressure advance off](master_server.md#master-server-59)
- [The question whether to calibrate comes only once](display_server.md#display-server-57)
- [The vibration measurement can fail for no reason](input_shaper.md#calc_psd-1)

</details>
<!-- end of the behind -->

## Filament

### An unknown spool stays unknown until somebody says what it is

A new spool without a tag takes over kind, colour and temperatures of the one before, and the next change heats for the wrong
material. To forget a slot when its spool is taken out is three lines. To read the tag of the new one and ask when it does
not fit is about twelve.

<!-- behind: box_wrapper-17 master-server-10 filament_rack_wrapper-2 filament_rack_wrapper-1 filament_rack_wrapper-4 box_wrapper-12 cfs0-18 master-server-42 rfd0-1 -->
<details><summary>9 issues behind it: 4 can cost a print</summary>

- [A new spool can keep the settings of the old one](box_wrapper.md#a-new-spool-can-keep-the-settings-of-the-old-one)
- [A new spool without a tag takes over the settings of the old
  one](box_wrapper.md#a-new-spool-can-keep-the-settings-of-the-old-one)
- [Filament changed by hand is flushed as the old
  one](filament_rack_wrapper.md#filament-changed-by-hand-is-flushed-as-the-old-one)
- [A tag that the printer does not know leaves the old filament set](filament_rack_wrapper.md#filament_rack_wrapper-1)
- [A change to or from an unknown kind gets the short
  flush](filament_rack_wrapper.md#without-a-kind-set-the-spool-holders-filament-flushes-too-cold)
- [A slot without a proper colour stops the print](box_wrapper.md#a-slot-without-a-proper-colour-stops-the-print)
- [A tag can be read wrong when the reader fails](cfs_firmware.md#cfs0-18)
- [The spool holder still shows a spool that you have taken off](filament_rack_wrapper.md#rfd0-1)
- [The spool holder still shows a spool that you took off](filament_rack_wrapper.md#rfd0-1)

</details>
<!-- end of the behind -->

### Each step of a change has the temperature of what is in the nozzle

In a change between PLA and PETG or ASA the PLA stands in the nozzle at 250 to 270 °C, filaments without a temperature in the
list print at 220 °C, and the list wins over the file that is printed. After a quarter of an hour with a hot nozzle such
changes got stuck more often. Push the old filament out at its own temperature first, stay below the new one's limit, let a
head that has been hot for long cool before a change with PLA, and ask when a temperature is not known.

<!-- behind: box_wrapper-19 box_wrapper-92 box_wrapper-20 box_wrapper-9 box_wrapper-8 box_wrapper-21 box_wrapper-4 box_wrapper-77 filament_rack_wrapper-3 box_wrapper-24 box_wrapper-32 display-server-4 -->
<details><summary>12 issues behind it: 9 can cost a print</summary>

- [PLA beside PETG or ASA gets far too hot in every
  change](box_wrapper.md#a-change-of-filament-can-get-stuck-after-a-long-hot-time)
- [A change of filament can get stuck after a long hot
  time](box_wrapper.md#a-change-of-filament-can-get-stuck-after-a-long-hot-time)
- [PLA gets too hot in a change from PETG](box_wrapper.md#a-change-of-filament-can-get-stuck-after-a-long-hot-time)
- [ASA+ and a few others print at 220 °C after a change](box_wrapper.md#asa-and-a-few-others-print-at-220-c-after-a-change)
- [The nozzle goes cold during a change, and the print
  hangs](box_wrapper.md#the-nozzle-goes-cold-during-a-change-and-the-print-hangs)
- [The first load after switching on can push into a cool
  nozzle](box_wrapper.md#the-first-load-after-switching-on-can-push-into-a-cool-nozzle)
- [The nozzle has the wrong temperature after a Retry](box_wrapper.md#the-nozzle-has-the-wrong-temperature-after-a-retry)
- [The CFS replaces the temperature that your file asks
  for](box_wrapper.md#the-cfs-replaces-the-temperature-that-your-file-asks-for)
- [Without a kind set, the spool holder's filament flushes too
  cold](filament_rack_wrapper.md#without-a-kind-set-the-spool-holders-filament-flushes-too-cold)
- [The start of a print overheats the filament left in the nozzle](box_wrapper.md#box_wrapper-24)
- [Unload after a restart is too cold for ABS, PC and PA](box_wrapper.md#box_wrapper-32)
- [Filament can be pushed with a nozzle that is too cold for it](display_server.md#display-server-4)

</details>
<!-- end of the behind -->

### The amounts for a flush stand in one table that everybody can read and change

Every change throws away at least 160 mm, whatever the slicer says, and a long one waits 25 seconds for the fan alone.
Between PLA and PLA-CF it is too little. Through a 0.2 mm nozzle the flush runs three times as fast as the slicer allows. And
after every print the filament goes back into the box, to be loaded and flushed again for the next one.

<!-- behind: extruder-1 box_wrapper-79 filament_rack_wrapper-5 filament_change-1 box_wrapper-51 box_wrapper-75 box_wrapper-52 box_wrapper-50 printer-11 printer-30 -->
<details><summary>10 issues behind it: 2 can cost a print</summary>

- [The CFS flushes too fast through a smaller nozzle](klipper.md#the-cfs-flushes-too-fast-through-a-smaller-nozzle)
- [The CFS flushes three times too fast through a 0.2 mm
  nozzle](box_wrapper.md#the-cfs-flushes-three-times-too-fast-through-a-02-mm-nozzle)
- [Between PLA and PLA-CF, or PET and PETG, the flush is too short](filament_rack_wrapper.md#filament_rack_wrapper-5)
- [The calculated flush has limits that never act](filament_change.md#filament_change-1)
- [Every change throws away at least 160 mm of filament](box_wrapper.md#box_wrapper-51)
- [After every print the filament goes back into the box](box_wrapper.md#box_wrapper-75)
- [OrcaSlicer's flush multiplier counts twice](box_wrapper.md#box_wrapper-52)
- [Every change waits up to 25 s for the fan](box_wrapper.md#box_wrapper-50)
- [Each Resume pushes 82 mm of filament into the waste](klipper.md#printer-11)
- [The rest of an empty spool falls onto the edge of the plate](klipper.md#printer-30)

</details>
<!-- end of the behind -->

### A change is done or open, and nothing prints over an open one

After a failed change, OK and Resume can go on in the old colour or without filament. Changes to a box that got lost are
skipped without a word, and what went wrong in a cancelled print reaches the next one. Better: Retry starts from what the
sensors say, and each step has to work before the next one.

<!-- behind: box_wrapper-5 box_wrapper-83 box_wrapper-6 box_wrapper-7 box_wrapper-87 box_wrapper-89 web-server-34 box_wrapper-2 box_wrapper-3 box_wrapper-33 box_wrapper-34 box_wrapper-81 box_wrapper-14 box_wrapper-31 cfs0-8 master-server-73 -->
<details><summary>16 issues behind it: 1 dangerous, 10 can cost a print</summary>

- [OK on a failed change goes on with the wrong
  filament](box_wrapper.md#ok-on-a-failed-change-goes-on-with-the-wrong-filament)
- [A stuck spool during a flush leaves the change
  unfinished](box_wrapper.md#a-stuck-spool-during-a-flush-leaves-the-change-unfinished)
- [Changes to a lost box are skipped without a
  message](box_wrapper.md#a-box-that-loses-its-connection-can-spoil-the-print-without-a-word)
- [After a cancelled print the next one starts in the old
  colour](box_wrapper.md#after-a-cancelled-print-the-next-one-starts-in-the-old-colour)
- [An old Retry breaks into the next print](box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot)
- [After an old Retry the printer can overlook a tangled
  spool](box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot)
- [A CFS message closed from afar is not always closed for the
  box](box_wrapper.md#an-unanswered-message-of-the-cfs-can-leave-the-nozzle-hot)
- [Retry does nothing after a clog](box_wrapper.md#retry-does-nothing-after-a-clog)
- [A Retry that fails says nothing](box_wrapper.md#retry-does-nothing-after-a-clog)
- [The box feeds new filament against the old one](box_wrapper.md#box_wrapper-33)
- [The box does not feed after a resume](box_wrapper.md#box_wrapper-34)
- [Resume in Fluidd leaves the box without an order to
  feed](box_wrapper.md#resume-in-fluidd-leaves-the-box-without-an-order-to-feed)
- [Resume during a refill stops the refill half way](box_wrapper.md#resume-during-a-refill-stops-the-refill-half-way)
- [Unload can pull back the wrong slot after a restart](box_wrapper.md#box_wrapper-31)
- [When a feed does not start, the box goes on as if it had, or gives up](cfs_firmware.md#cfs0-8)
- [Retry reports success also when it failed again](master_server.md#master-server-73)

</details>
<!-- end of the behind -->

### You choose the spool that takes over, and every slot is a slot

Automatic refill takes only the same entry of the list in exactly the same colour, so a print stops beside a full spool of
black PETG. To compare kind, temperatures and the distance of the colours is 15 lines. The print also stops wherever the
spool ends, in the middle of an outer wall too: to wait for the next inner line takes 30 lines. The spool holder as one more
slot is about 60.

<!-- behind: box_wrapper-15 box_wrapper-16 box_wrapper-76 master-server-12 master-server-11 box_wrapper-74 box_wrapper-73 box_wrapper-53 -->
<details><summary>8 issues behind it: 4 can cost a print</summary>

- [Refill accepts only exactly the same filament](box_wrapper.md#refill-accepts-only-exactly-the-same-filament)
- [Refill overlooks a full spool](box_wrapper.md#refill-overlooks-a-full-spool)
- [A refill leaves its mark wherever the spool ends](box_wrapper.md#box_wrapper-76)
- [Of two equal spools the printer sees only
  one](master_server.md#the-wrong-colour-can-be-chosen-when-the-right-one-is-not-loaded)
- [The wrong colour can be chosen when the right one is not
  loaded](master_server.md#the-wrong-colour-can-be-chosen-when-the-right-one-is-not-loaded)
- [A colour cannot move to another slot once the print runs](box_wrapper.md#box_wrapper-74)
- [One print cannot use the CFS and the spool holder together](box_wrapper.md#box_wrapper-73)
- [The rest of a spool goes into the waste](box_wrapper.md#box_wrapper-53)

</details>
<!-- end of the behind -->

### Every box is asked every second, by itself, and tells everything

A box that falls silent in the middle of a change is reported after twelve minutes, with the nozzle hot all that time. One
wrong answer freezes the picture of all boxes. Each box needs a watcher of its own that starts again after an error.

<!-- behind: box_wrapper-70 cfs0-3 cfs0-4 cfs0-10 cfs0-9 cfs0-13 cfs6-6 cfs6-7 cfs6-2 web-server-21 cfs0-11 box_wrapper-35 box_wrapper-36 box_wrapper-38 box_wrapper-37 box_wrapper-45 auto_addr_wrapper-4 cfs0-15 box_wrapper-48 display-server-35 app-server-18 -->
<details><summary>21 issues behind it: 2 can cost a print</summary>

- [A box that falls silent is reported 12 minutes
  late](box_wrapper.md#a-box-that-loses-its-connection-can-spoil-the-print-without-a-word)
- [A spool put in during a print is not drawn in](cfs_firmware.md#cfs0-3)
- [A slot's sensor that sticks hides an empty spool](cfs_firmware.md#cfs0-4)
- [The box answers nothing while it moves filament](cfs_firmware.md#cfs0-10)
- [A question right behind another one gets lost during a load](cfs_firmware.md#cfs0-9)
- [A slot can stay empty, or full, on the screen after a change of spools](cfs_firmware.md#cfs0-13)
- [A slot can stay empty, or full, on the screen after a change of spools](cfs_firmware.md#cfs0-13)
- [Four spools can take longer than the box allows](cfs_pro.md#cfs6-7)
- [Filament left in the hub makes the next load fail](cfs_pro.md#filament-left-in-the-hub-makes-the-next-load-fail)
- [The slicer shows the old filament after a change of spools](web_server.md#web-server-21)
- [Four red lamps, one after the other: the printer does not answer](cfs_firmware.md#cfs0-11)
- [All boxes freeze on the screen after one wrong answer](box_wrapper.md#box_wrapper-35)
- [A box is not watched after a load that broke off](box_wrapper.md#box_wrapper-36)
- [Automatic drying ignores two of three CFS Pro](box_wrapper.md#box_wrapper-38)
- [With two or four CFS Pro the drying time lags behind](box_wrapper.md#box_wrapper-37)
- [One box's fault blocks the dryer of another box](box_wrapper.md#box_wrapper-45)
- [A fifth box, or a replaced one, can get the number of another](serial_485_wrapper.md#auto_addr_wrapper-4)
- [A box can show up late after switching on](cfs_firmware.md#cfs0-15)
- [Two messages name the wrong box](box_wrapper.md#box_wrapper-48)
- [The other CFS Pro counts as busy although nothing dries](display_server.md#display-server-35)
- [Reading the spool holder's tag reads the first CFS slot instead](app_server.md#app-server-18)

</details>
<!-- end of the behind -->

### One list of filaments for everybody, and it is yours

The CFS takes the temperature and speed of another filament for one of your own. A factory reset takes your own ones out, a
failed question to the cloud doubles them, and the preset for ABS is far too cold. Better: own filaments are made and changed
on the screen, saved to a file and read back, and an open format for tags is read beside Creality's.

<!-- behind: app-server-21 app-server-32 app-server-33 libcrealitycloud.so-3 libcrealitycloud.so-4 display-server-59 filament_rack_wrapper-9 master-server-43 display-server-38 cfs0-21 box_wrapper-28 -->
<details><summary>11 issues behind it: 1 can cost a print</summary>

- [A factory reset deletes your own filaments](app_server.md#app-server-21)
- [The CFS ignores the temperature of your own filament](app_server.md#the-cfs-ignores-the-temperature-of-your-own-filament)
- [A filament that you made in Creality Print may never reach the printer](app_server.md#app-server-33)
- [Your own filaments stand twice or three times in the list](app_server.md#libcrealitycloudso-3)
- [A changed filament stands beside its old version](app_server.md#libcrealitycloudso-3)
- [The temperatures of a slot can be seen, but not changed](display_server.md#display-server-59)
- [The filament list is read from the disk again and again](filament_rack_wrapper.md#filament_rack_wrapper-9)
- [The preset for ABS is far too cold, but nothing uses it](master_server.md#master-server-43)
- [The used filament is weighed as if it were PLA](display_server.md#display-server-38)
- [You cannot write tags for your own spools](cfs_firmware.md#cfs0-21)
- [A refilled spool of Creality's can pause the print](box_wrapper.md#box_wrapper-28)

</details>
<!-- end of the behind -->

### Every spool has a weight that counts down

A spool without a tag is always drawn full, and no warning comes when it runs low. A field for the weight that counts down is
about 60 lines.

<!-- behind: display-server-42 master-server-41 box_wrapper-39 display-server-2 cfs0-14 -->
<details><summary>5 issues behind it</summary>

- [A spool without a tag always counts as full](display_server.md#display-server-42)
- [A spool entered by hand always shows 100 percent](master_server.md#master-server-41)
- [The remaining filament stays at an old value](box_wrapper.md#box_wrapper-39)
- [The warning about a nearly empty spool is often wrong for small spools](cfs_firmware.md#cfs0-14)
- [The percentage of a small spool is wrong](cfs_firmware.md#cfs0-14)

</details>
<!-- end of the behind -->

### The flow is watched all the time, whichever way the filament comes

A print starts even when the sensor in the head sees no filament. A nozzle counts as clogged only when less than 10 mm of a
flush came through, the box can stop feeding without a word, and nobody notices an empty print from the spool holder. With
the CFS the watch warns once in a print and never again: one line. To compare what was asked with what came through, piece by
piece, is six lines. A message about a clog then leads into the cleaning, step by step.

<!-- behind: box_wrapper-18 cfs0-2 master-server-78 master-server-81 box_wrapper-86 box_wrapper-93 motor_control_wrapper-6 master-server-51 prtouch_v3_wrapper-18 printer-19 -->
<details><summary>10 issues behind it: 8 can cost a print</summary>

- [A nozzle that is nearly shut passes as open](box_wrapper.md#a-nozzle-that-is-nearly-shut-passes-as-open)
- [The box can stop feeding in the middle of a print](cfs_firmware.md#the-box-can-stop-feeding-in-the-middle-of-a-print)
- [After one warning about an empty print nobody looks
  again](master_server.md#after-one-warning-about-an-empty-print-nobody-looks-again)
- [A print can start with an empty head](master_server.md#a-print-can-start-with-an-empty-head)
- [Resume with an empty head prints in the air](box_wrapper.md#resume-with-an-empty-head-prints-in-the-air)
- [After an FS2840 without OK every change of filament flushes too
  little](box_wrapper.md#after-an-fs2840-without-ok-every-change-of-filament-flushes-too-little)
- [A clogging nozzle leaves gaps, and the screen says
  nothing](motor_control_wrapper.md#a-clogging-nozzle-leaves-gaps-and-the-screen-says-nothing)
- [Nobody notices an empty print from the spool holder](master_server.md#nobody-notices-an-empty-print-from-the-spool-holder)
- [The force sensor in the head rests while it prints](prtouch_v3_wrapper.md#prtouch_v3_wrapper-18)
- [Nobody helps you to free a clogged nozzle](klipper.md#printer-19)

</details>
<!-- end of the behind -->

## The print file

### Nothing that stands in a file can stop the printer

A strange character hangs the printer, a lone `G1` stops the print, and a move such as `G1 X10 Y` shuts the whole printer
down in mid-print. The original Klipper stops the print at most. Most of these are one to five lines.

<!-- behind: gcode_move-1 gcode-1 gcode-2 gcode-3 virtual_sdcard-2 toolhead-3 printer-13 box_wrapper-11 virtual_sdcard-8 box_wrapper-62 motor_control_wrapper-18 bed_mesh-2 virtual_sdcard-19 virtual_sdcard-20 virtual_sdcard-18 -->
<details><summary>15 issues behind it: 10 can cost a print</summary>

- [A damaged move in a file stops the whole printer](klipper.md#a-damaged-move-in-a-file-stops-the-whole-printer)
- [A number that cannot be read can stop the printer in
  mid-print](klipper.md#a-number-that-cannot-be-read-can-stop-the-printer-in-mid-print)
- [Files without blanks between the words print nothing](klipper.md#files-without-blanks-between-the-words-print-nothing)
- [A lone G1 stops the printer](klipper.md#gcode-3)
- [A strange character in a file hangs the printer](klipper.md#a-strange-character-in-a-file-hangs-the-printer)
- [A file with speed limits from another Klipper stops the
  print](klipper.md#a-file-with-speed-limits-from-another-klipper-stops-the-print)
- [With old macros the part fan does not turn](klipper.md#with-old-macros-the-part-fan-does-not-turn)
- [Files of other slicers can spoil a print with the
  CFS](box_wrapper.md#files-of-other-slicers-can-spoil-a-print-with-the-cfs)
- [A print whose file is gone stops the whole printer](klipper.md#virtual_sdcard-8)
- [Some console commands shut Klipper down](box_wrapper.md#box_wrapper-62)
- [A typing mistake in a motor command stops the
  printer](motor_control_wrapper.md#a-typing-mistake-in-a-motor-command-stops-the-printer)
- [Changing the bed's values without a loaded measurement stops Klipper](prtouch_v3_wrapper.md#bed_mesh-2)
- [A flush volume with a decimal point: the file never
  prints](klipper.md#a-flush-volume-with-a-decimal-point-the-file-never-prints)
- [A file damaged by a power cut leaves the printer hot and
  still](klipper.md#a-file-damaged-by-a-power-cut-leaves-the-printer-hot-and-still)
- [The last line of a file is left out when no line end follows it](klipper.md#virtual_sdcard-18)

</details>
<!-- end of the behind -->

### The whole file is checked before the start, wherever the start comes from

A print started in Fluidd skips all checks: the bed, the plate, the camera, the filament. A move past the edge is left out,
and the next line with it. Judge a file by its size, its nozzle and its temperatures, not by the slicer that made it.

<!-- behind: master-server-8 toolhead-1 box_wrapper-78 master-server-68 master-server-45 master-server-69 master-server-46 master-server-67 toolhead-6 -->
<details><summary>9 issues behind it: 2 can cost a print</summary>

- [A print started in Fluidd skips all checks before the
  print](master_server.md#a-print-started-in-fluidd-skips-all-checks-before-the-print)
- [A move past the edge is left out, and the next line with
  it](klipper.md#a-move-past-the-edge-is-left-out-and-the-next-line-with-it)
- [A file made for the CFS cuts the filament of the spool holder](box_wrapper.md#box_wrapper-78)
- [No warning when a file is too hot for the nozzle](master_server.md#master-server-45)
- [The mark "does not fit this printer" is often wrong](master_server.md#master-server-45)
- [Every 3MF file counts as fitting the printer](master_server.md#master-server-45)
- [The file list shows wrong times, filament and temperatures](master_server.md#master-server-46)
- [Decimals in the nozzle's temperature confuse the file list](master_server.md#master-server-46)
- ["Too much filament in one move" does not say how much](klipper.md#toolhead-6)

</details>
<!-- end of the behind -->

### A print is its file, not a place in a list

The screen starts and deletes files by their place in the list, so it can hit another one when a new file arrives. An
apostrophe in the name stops a print after heating and levelling. A print is started by the file itself, whatever its name
is.

<!-- behind: display-server-31 virtual_sdcard-3 master-server-6 display-server-32 display-server-39 master-server-64 master-server-65 display-server-58 web-server-14 app-server-9 -->
<details><summary>10 issues behind it: 3 can cost a print</summary>

- [The wrong file can be printed when files arrive at that
  moment](display_server.md#the-wrong-file-can-be-printed-when-files-arrive-at-that-moment)
- [An apostrophe in the file's name stops a print from
  Fluidd](master_server.md#a-file-with-an-apostrophe-in-its-name-cannot-be-printed)
- [A file with an apostrophe in its name cannot be
  printed](master_server.md#a-file-with-an-apostrophe-in-its-name-cannot-be-printed)
- [Delete can remove other files than the ones you marked](display_server.md#display-server-32)
- [An object with a long name is still printed although left out](display_server.md#display-server-39)
- [A very long name can end the main program](master_server.md#master-server-64)
- [A file with a very long name on a stick cannot be printed](master_server.md#master-server-65)
- [A file with a colon in its name looks like an empty folder](display_server.md#display-server-58)
- [An upload can leave foreign lines in the print file](web_server.md#web-server-14)
- [The app's choice to level the bed comes one print too late](app_server.md#app-server-9)

</details>
<!-- end of the behind -->

## Camera

### A check has three results: good, bad and not done

When the camera fails, the check before a print says that the bed is empty, and a plate that is missing can pass as present.
Say when a check could not look.

<!-- behind: master-server-7 ai_capture-1 prtouch_v3_wrapper-1 master-server-28 libncnn_yolov5.so-1 master-server-82 -->
<details><summary>6 issues behind it: 3 can cost a print</summary>

- [The camera checks say all is clear when they could not
  look](master_server.md#the-camera-checks-say-all-is-clear-when-they-could-not-look)
- [The checks by camera crash when no picture
  comes](master_server.md#the-camera-checks-say-all-is-clear-when-they-could-not-look)
- [A missing plate can pass as present](prtouch_v3_wrapper.md#a-missing-plate-can-pass-as-present)
- [The check for spaghetti can stop working in the middle of a print](master_server.md#master-server-28)
- [The second check for a missing plate never finds anything](ai.md#libncnn_yolov5so-1)
- [A missing or broken chamber camera brings no message](master_server.md#master-server-82)

</details>
<!-- end of the behind -->

### The camera looks for all that goes wrong, and it does not hold up the print

The checks for warped, loose and dragged parts are in the program, and nothing starts them: 30 lines. After a warning about
spaghetti the camera is silent for 20 minutes, also when it gets worse.

<!-- behind: master-server-60 master-server-61 load_ai-1 auto_uvc.sh-1 -->
<details><summary>4 issues behind it: 2 can cost a print</summary>

- [After a warning about spaghetti the camera is silent for 20
  minutes](master_server.md#after-a-warning-about-spaghetti-the-camera-is-silent-for-20-minutes)
- [Nothing looks for warped, loose or dragged parts](master_server.md#nothing-looks-for-warped-loose-or-dragged-parts)
- [The check of the waste chute costs time and sees one change in three](ai.md#load_ai-1)
- [Nothing starts the camera's program again when it has ended](camera.md#auto_uvcsh-1)

</details>
<!-- end of the behind -->

### The picture is yours: any camera, any program, and a film from the first layer to the last

The head jumps about in a time-lapse film because nothing moves it aside: 20 lines. A short print gets no film. The live
picture has one size, most programs for home automation cannot show it, and a camera of your own stays dark without a word.
Offer what the camera can do, take every USB camera that sends the right kind of video, and give out single pictures and a
plain stream to whoever is logged in.

<!-- behind: master-server-77 master-server-50 cam_app-3 cam_app-1 webrtc_local-2 auto_uvc.sh-2 webrtc-3 cam_app-2 -->
<details><summary>8 issues behind it</summary>

- [The head jumps about in a time-lapse film](master_server.md#master-server-77)
- [A short print gets no time-lapse film](master_server.md#master-server-50)
- [A very long time-lapse film ends before the print does](camera.md#cam_app-3)
- [A camera of your own does not work](camera.md#cam_app-1)
- [Home automation and other programs cannot show the camera](camera.md#webrtc_local-2)
- [The size of the live picture cannot be changed](camera.md#auto_uvcsh-2)
- [The live picture breaks up when the network is bad](camera.md#webrtc-3)
- [A sixth viewer gets no live picture](camera.md#cam_app-2)

</details>
<!-- end of the behind -->

## Storage and settings

### A file is always whole, and a damaged one costs a message, not the printer

A power cut can empty the print history, your settings and the filaments of all slots, and a file that was edited wrongly can
keep the printer from starting. Write a new file beside the old one and swap them, five or six lines each time. What cannot
be read is set aside with a message.

<!-- behind: libcrealitycloud.so-2 master-server-23 box_wrapper-26 master-server-30 app-server-6 web-server-6 virtual_sdcard-12 fstab-1 rfd0-3 web-server-16 pause_resume-1 master-server-22 toolhead-5 mot_023-3 box_wrapper-63 filament_rack_wrapper-7 libwifimg-v2.0.so-5 moonraker-1 -->
<details><summary>18 issues behind it: 1 can cost a print</summary>

- [A damaged download takes the place of the good file](app_server.md#a-damaged-download-takes-the-place-of-the-good-file)
- [A power cut can empty the history and your settings](master_server.md#master-server-23)
- [A power cut can erase the slots' materials and colours](box_wrapper.md#box_wrapper-26)
- [A power cut during a factory reset clears the printer's counters](master_server.md#master-server-30)
- [A broken download can wipe your filament list](app_server.md#app-server-6)
- [Sending a file again deletes the old one first](web_server.md#web-server-6)
- [The counters for maintenance can start from zero](klipper.md#virtual_sdcard-12)
- [Every small write goes to the storage at once](system.md#fstab-1)
- [Half a record can go out while a new tag is being read](filament_rack_wrapper.md#rfd0-3)
- [The slicer gets no answer while the printer stores a file](web_server.md#web-server-16)
- [A damaged file with your print settings can stop Klipper](klipper.md#pause_resume-1)
- [A changed note about the last update can keep the screen dead](master_server.md#master-server-22)
- [The first move after a factory reset can stop the printer](klipper.md#toolhead-5)
- [Damaged motor settings are used without a check](motor_control_wrapper.md#mot_023-3)
- [A damaged file of the CFS stops Klipper](box_wrapper.md#box_wrapper-63)
- [A note about the filament that was edited by hand stops the start](filament_rack_wrapper.md#filament_rack_wrapper-7)
- [Without wifimg.config there is no Wi-Fi](vendor_tools.md#libwifimg-v20so-5)
- [An upload that breaks off in Fluidd leaves its part behind](system.md#moonraker-1)

</details>
<!-- end of the behind -->

### Nothing of yours is deleted or replaced without a question

A storage whose first block is damaged is formatted at the next start without a question. A file from a USB stick replaces
one of the same name.

<!-- behind: preinit-1 master-server-19 master-server-20 web-server-18 app-server-12 app-server-11 libCrLog.so-1 block-mount-1 wipe_data-1 master-server-35 -->
<details><summary>10 issues behind it</summary>

- [A storage that is not recognised is formatted without a question](system.md#preinit-1)
- [A print from the stick replaces a file of the same name](master_server.md#master-server-19)
- [Copying a file that is too large fills the storage and breaks off](master_server.md#master-server-20)
- [Renaming a file replaces another one without a question](web_server.md#web-server-18)
- [Renaming in the app can replace another file without a question](app_server.md#app-server-12)
- [One of the app's clean-up orders deletes the print history](app_server.md#app-server-11)
- [Files of your own in the log folder are deleted](services.md#libcrlogso-1)
- [A stick with NTFS is repaired without a question](system.md#block-mount-1)
- [The factory reset reports success before it begins](services.md#wipe_data-1)
- [A deleted 3MF file with a blank in its name still takes up space](master_server.md#master-server-35)

</details>
<!-- end of the behind -->

### Every setting has a name, a type and a range, and is checked before it counts

A temperature of 200.5 from the network switches the heater off, and a wrong setting can keep Klipper from starting. Better:
one table with name, type and range answers with what is allowed.

<!-- behind: web-server-8 web-server-17 printer-29 mcu0_140-6 mot_023-8 motor_control_wrapper-12 prtouch_v3_wrapper-12 box_wrapper-61 master-server-52 web-server-9 motor_control_wrapper-11 printer-16 U-Boot-1 -->
<details><summary>13 issues behind it: 1 can cost a print</summary>

- [A temperature with a decimal point switches the heater
  off](web_server.md#a-temperature-with-a-decimal-point-switches-the-heater-off)
- [A wrong setting from the network can keep Klipper from starting](web_server.md#web-server-17)
- [Own files that are included with a star stop all saving](klipper.md#printer-29)
- [The boards do not check the number of sensors and motors](mcu_firmware.md#mcu0_140-6)
- [Limits and values that make no sense are accepted](motor_control_wrapper.md#mot_023-8)
- [Some motor settings are written or shown wrong](motor_control_wrapper.md#motor_control_wrapper-12)
- [A wrong setting for the levelling sensor gives no clear message](prtouch_v3_wrapper.md#prtouch_v3_wrapper-12)
- [Some settings break the CFS](box_wrapper.md#box_wrapper-61)
- [Two settings in printer.cfg work only in one spelling](master_server.md#master-server-52)
- [Filament temperatures set from the network can be ignored](web_server.md#web-server-9)
- [Settings for the extruder's motor do nothing and cost 10 s per start](motor_control_wrapper.md#motor_control_wrapper-11)
- [Useful parts of Klipper are there but switched off](klipper.md#printer-16)
- [A start command that is too long stops the printer from starting](system.md#u-boot-1)

</details>
<!-- end of the behind -->

## Updates

### You decide when an update is made

While Creality's cloud offers a forced update, the printer refuses every order from the app, the slicer and your own
programs, also pause, stop and heaters off. Only Fluidd still gets through, and the window on the screen cannot be closed. To
let stop, pause and heaters off through is three lines, the button in the window one.

<!-- behind: web-server-5 display-server-40 app-server-5 app-server-4 display-server-43 upgrade-server-2 mcu_update-6 swupdate-5 -->
<details><summary>8 issues behind it: 1 can cost a print</summary>

- [A forced update offer blocks every order, also pause and
  stop](web_server.md#a-forced-update-offer-blocks-every-order-also-pause-and-stop)
- [A required update blocks the screen until you accept it](display_server.md#display-server-40)
- [Updates at night can delete your own changes](app_server.md#app-server-5)
- [The printer asks Creality for updates without your agreement](app_server.md#app-server-4)
- [No search for updates without the privacy agreement](display_server.md#display-server-43)
- [A second update order can crash the first](flashing.md#upgrade-server-2)
- [Your own board firmware is written over at the next start](flashing.md#mcu_update-6)
- [An update deletes a second system of your own](flashing.md#swupdate-5)

</details>
<!-- end of the behind -->

### Every board can always be written again

A motor or belt board whose update broke off badly is never written again, while a loose cable is enough to make the printer
rewrite its main board without a question. Write a board when its version is wrong and somebody says yes, send a damaged
block again, and ask when a board does not say what it is.

<!-- behind: mcu_util_485-1 master-server-3 mcu0_140-3 mcu0_140-8 bet0-1 bet0-3 mcu_util-1 mcu_util_485-2 mcu_util_485-3 mcu_update-3 mcu_update-4 mcu_update-5 mcu_update-7 mcu_util_485-7 -->
<details><summary>14 issues behind it: 1 dangerous, 1 can cost a print</summary>

- [A board that answers without a valid version is never written
  again](flashing.md#a-board-that-answers-without-a-valid-version-is-never-written-again)
- [A loose cable makes the printer rewrite the firmware of a
  board](master_server.md#a-loose-cable-makes-the-printer-rewrite-the-firmware-of-a-board)
- [A second update without switching off is refused](mcu_firmware.md#mcu0_140-3)
- [A board that cannot write its own memory stays without a program](mcu_firmware.md#mcu0_140-8)
- [Some printers' belt boards can never be updated](belt_mdl.md#bet0-1)
- [Belt boards can disturb the update of another board](belt_mdl.md#bet0-3)
- [The second try of a board update can never work](flashing.md#mcu_util-1)
- [Noise on the cable can stop the update of all boards](flashing.md#mcu_util_485-2)
- [Boards that answer together are missed by the update](flashing.md#mcu_util_485-3)
- [Some printers never get updates for motors, belts and CFS](flashing.md#mcu_update-3)
- [A board that does not give its version is not started](flashing.md#mcu_update-4)
- [The nozzle board can stay silent after the update](flashing.md#mcu_update-5)
- [The extruder motor can show a version it does not have](flashing.md#mcu_update-7)
- [Every start erases a page in each CFS](flashing.md#mcu_util_485-7)

</details>
<!-- end of the behind -->

### A new system has to prove itself, or the old one comes back

The old system stays on the printer, but when the new one does not start, nothing goes back to it. To count the starts and
take the old one after three that failed is about 40 lines. A start without the user's changes belongs to it.

<!-- behind: swupdate-1 swupdate-2 preinit-2 swupdate_cmd-1 master-server-39 master-server-75 libcrealitycloud.so-9 -->
<details><summary>7 issues behind it</summary>

- [If a new system does not start, the old one is not used](flashing.md#swupdate-1)
- [A power cut in one moment of an update hits the start program](flashing.md#swupdate-2)
- [After a mistake in a start file there is no rescue start](system.md#preinit-2)
- [A failed system update is tried again at every start](flashing.md#swupdate_cmd-1)
- [There is no way back to a firmware older than 1.1.5.0](master_server.md#master-server-39)
- [After a broken update the printer says for ever that one is running](master_server.md#master-server-75)
- [A large update never arrives over a slow line](app_server.md#libcrealitycloudso-9)

</details>
<!-- end of the behind -->

### An update touches only what it brought

A system update deletes your own files beside `printer.cfg`, and some updates replace `printer.cfg` itself, the input shaper
you measured, or the list with your own filaments. Creality's values and yours belong in two files: about 60 lines.

<!-- behind: master-server-21 klipper-1 klipper-8 klipper-2 klipper-3 master-server-76 swupdate-3 master-server-38 klipper-5 printer-14 master-server-48 -->
<details><summary>11 issues behind it</summary>

- [A system update deletes your own files beside printer.cfg](master_server.md#master-server-21)
- [An update can replace your printer.cfg](system.md#klipper-1)
- [An update can cut a macro of yours in half, and Klipper does not start](system.md#klipper-1)
- [A printer.cfg without its head is replaced at the next start](system.md#klipper-2)
- [An update can throw away your input shaper](system.md#klipper-3)
- [A system update takes your own filaments out of the list](master_server.md#master-server-76)
- [Changed system files stay on top of a new version](flashing.md#swupdate-3)
- [An update switches "pause when the camera sees a problem" back on](master_server.md#master-server-38)
- [Deleted sample prints come back at every start](system.md#klipper-5)
- [Copies of the settings pile up, and an older one can vanish](klipper.md#printer-14)
- [Every print with levelling leaves a copy of printer.cfg behind](klipper.md#printer-14)

</details>
<!-- end of the behind -->

### Every update shows how far it is and how it ended

While the boards get their new programs the screen shows the start picture, and a board that failed is reported to nobody.

<!-- behind: mcu_update-1 mcu_update-2 mcu_update-8 upgrade-server-1 z_align-2 auto_uvc.sh-3 -->
<details><summary>6 issues behind it</summary>

- [Nothing warns you while the boards get new programs](flashing.md#mcu_update-1)
- [A failed update of a board is reported to nobody](flashing.md#mcu_update-2)
- [The log of a failed board update is lost when you switch off](flashing.md#mcu_update-8)
- [An update does not show how far it is](flashing.md#upgrade-server-1)
- [With the first main board, lowering the bed can stop Klipper](prtouch_v3_wrapper.md#z_align-2)
- [The camera itself never gets an update](camera.md#auto_uvcsh-3)

</details>
<!-- end of the behind -->

## Network, security and privacy

### Every connection logs in, also at home

Everybody in your network can control the printer and watch its camera, and whoever has your account can control it from
anywhere. Let the first start set up a login, refuse requests that come from other pages in a browser, give each printer a
password of its own, and sign the updates.

<!-- behind: web-server-1 app-server-1 master-server-34 web-server-2 web-server-3 webrtc_local-4 webrtc-1 libcrealitycloud.so-1 display-server-47 device_manager-1 swupdate-4 kernel-5 web-server-26 -->
<details><summary>13 issues behind it: 3 dangerous</summary>

- [Security: everybody in your network can control the
  printer](web_server.md#security-everybody-in-your-network-can-control-the-printer)
- [Security: whoever has your account controls the
  printer](app_server.md#security-whoever-has-your-account-controls-the-printer)
- [Security: the printer can be opened without a
  password](master_server.md#security-the-printer-can-be-opened-without-a-password)
- [Security: a page in your browser may talk to the printer](web_server.md#web-server-2)
- [Security: files on the printer can be read and replaced](web_server.md#web-server-3)
- [Security: everybody in your network can watch the camera](camera.md#webrtc_local-4)
- [Security: the live picture for the app does not check who asks](camera.md#webrtc-1)
- [Security: the connection to the cloud is weakly protected](app_server.md#libcrealitycloudso-1)
- [Security: the same root password on every printer](display_server.md#display-server-47)
- [Security: a USB stick can wipe the printer](system.md#device_manager-1)
- [Security: nobody checks who made an update](flashing.md#swupdate-4)
- [Security: the printer has no firewall](system.md#kernel-5)
- [The key for the live picture is never renewed](web_server.md#web-server-26)

</details>
<!-- end of the behind -->

### What comes from outside is checked in one place, and data is never run

Texts from the network, the cloud, print files and settings are not checked enough before they are used. Better: one place
measures and checks them all, and nothing in them ever becomes a command.

<!-- behind: app-server-2 master-server-32 virtual_sdcard-15 web-server-4 display-server-45 klippy-1 motor_control_wrapper-22 cfs0-22 -->
<details><summary>8 issues behind it</summary>

- [Security: input from the cloud is not checked enough](app_server.md#app-server-2)
- [Security: input from outside is not checked enough](master_server.md#master-server-32)
- [Security: a print file is not checked enough](klipper.md#virtual_sdcard-15)
- [Security: an unusual request can end the program](web_server.md#web-server-4)
- [Security: unchecked texts in the program of the screen](display_server.md#display-server-45)
- [Security: settings that can run as a program](klipper.md#klippy-1)
- [Security: a setting that runs as a program](motor_control_wrapper.md#motor_control_wrapper-22)
- [Damaged messages to the box are not fully checked](cfs_firmware.md#cfs0-22)

</details>
<!-- end of the behind -->

### No secret is ever written down

The password of your Wi-Fi stands in several logs, and the export of the logs takes it along.

<!-- behind: master-server-33 display-server-46 wifi-server-2 libwifimg-v2.0.so-1 cfs0-23 webrtc-2 -->
<details><summary>6 issues behind it</summary>

- [Security: the log holds your Wi-Fi password](app_server.md#log_main-1)
- [Security: the log of the screen holds the Wi-Fi password](display_server.md#display-server-46)
- [Security: a log holds your Wi-Fi password](app_server.md#log_main-1)
- [Security: the Wi-Fi password is not guarded well](vendor_tools.md#libwifimg-v20so-1)
- [Security: a key for tags is badly guarded](cfs_firmware.md#cfs0-23)
- [Security: keys of the live picture stand in a log](camera.md#webrtc-2)

</details>
<!-- end of the behind -->

### Nothing leaves the printer, and nothing is recorded, before a yes

Every print is recorded and photographed, agreement or not. With the agreement Creality gets photos, file names and the name
of your Wi-Fi. Ask for each kind of data on its own, and let a factory reset take the yes back.

<!-- behind: app-server-3 log_main-2 log_main-3 master-server-66 display-server-53 wifi-server-3 libcrealitycloud.so-11 -->
<details><summary>7 issues behind it</summary>

- [A factory reset connects to Creality without your agreement](app_server.md#app-server-3)
- [With the agreement Creality gets photos and the name of your Wi-Fi](app_server.md#log_main-2)
- [The printer asks another company for your internet address](app_server.md#log_main-2)
- [Every print is recorded and photographed, agreement or not](master_server.md#master-server-66)
- [The screen takes a photo at each fault](master_server.md#master-server-66)
- [The printer calls Creality's server every five seconds](services.md#wifi-server-3)
- [The account's picture stays on the printer](app_server.md#libcrealitycloudso-11)

</details>
<!-- end of the behind -->

### The network belongs to the system, and the printer is found under its name

When the cable or the Wi-Fi drops out, the app's program stands still. A new address is never announced, and an open Wi-Fi
cannot be chosen at the first start. Better: the system looks after the network, and the printer's address opens its page.

<!-- behind: app-server-13 libwifimg-v2.0.so-7 libwifimg-v2.0.so-3 libwifimg-v2.0.so-4 libwifimg-v2.0.so-6 wifi-server-1 wifi-server-4 display-server-8 mdns-1 get_sn_mac.sh-1 U-Boot-3 libcrealitycloud.so-13 libcrealitycloud.so-5 web-server-25 kernel-2 -->
<details><summary>15 issues behind it</summary>

- [The app shows an old state after the network changed](app_server.md#app-server-13)
- [Under another Linux the Wi-Fi page finds nothing](vendor_tools.md#libwifimg-v20so-7)
- [Ten or more saved networks can overwrite each other](vendor_tools.md#libwifimg-v20so-3)
- [A protected Wi-Fi is reported as open](vendor_tools.md#libwifimg-v20so-4)
- [A failed connect is logged as a failed disconnect](vendor_tools.md#libwifimg-v20so-6)
- [Looking for Wi-Fi fails where every network hides its name](services.md#wifi-server-1)
- [A failed search can cut the Wi-Fi connection](services.md#wifi-server-4)
- [An open Wi-Fi cannot be chosen at the first start](display_server.md#display-server-8)
- [Under its name the printer is found at an old address](services.md#mdns-1)
- [The printer shows up in the router as a new device each time](system.md#get_sn_macsh-1)
- [With a Linux of your own the network address changes at each start](system.md#u-boot-3)
- [Two printers push each other off a cloud of your own](app_server.md#libcrealitycloudso-13)
- [The connection to the cloud can stay dead until a factory reset](app_server.md#libcrealitycloudso-5)
- [The printer's own address in a browser shows nothing](web_server.md#web-server-25)
- [No VPN and no containers on the printer](system.md#kernel-2)

</details>
<!-- end of the behind -->

## Screen, app and messages

### Every order gets one answer: done, or why not

Orders from screen, slicer and app get lost when the printer is busy, and whoever sent them never hears of it. The app says
"success" before the printer has agreed.

<!-- behind: display-server-5 master-server-25 master-server-86 mot_023-6 web-server-11 web-server-10 web-server-15 app-server-30 master-server-37 libcrealitycloud.so-12 libcrealitycloud.so-6 homing-6 virtual_sdcard-11 fan_feedback-1 libuapi.so-1 -->
<details><summary>15 issues behind it: 2 can cost a print</summary>

- [A button does nothing and the screen does not say why](display_server.md#display-server-5)
- [Orders get lost when Klipper is silent for ten seconds](master_server.md#master-server-25)
- [After a failed first Home a failed levelling no longer stops the
  print](master_server.md#after-a-failed-first-home-a-failed-levelling-no-longer-stops-the-print)
- [A motor board says "done" also when it did not do it](motor_control_wrapper.md#mot_023-6)
- [Orders from the slicer get lost when the printer is busy](web_server.md#web-server-11)
- [The slicer seldom learns whether an order was carried out](web_server.md#web-server-10)
- [A failed upload is reported as a success](web_server.md#web-server-15)
- [The app says "success" before the printer has agreed](app_server.md#app-server-30)
- [A refused start from the app or the slicer gets no answer](master_server.md#master-server-37)
- [A time lapse sent too early waits for the next one](app_server.md#libcrealitycloudso-12)
- [The app can show an old value](app_server.md#libcrealitycloudso-6)
- [Home does nothing in the first seconds after switching on](prtouch_v3_wrapper.md#homing-6)
- [A print started right after switching on is dropped](klipper.md#virtual_sdcard-11)
- [Asking for the speed of the fans stops the printer](mcu_firmware.md#asking-for-the-speed-of-the-fans-stops-the-printer)
- [One way to show a picture shows nothing](vendor_tools.md#libuapiso-1)

</details>
<!-- end of the behind -->

### Every fault stands on the screen until it is mended, with what to do

More than half of Klipper's faults show "Unknown exception", a second fault hides the first, and one that comes back is not
shown again. When a CFS Pro answers with an error that the printer does not know, the print runs empty for 40 seconds, until
another watch stops it: three lines.

<!-- behind: box_wrapper-1 box_wrapper-88 box_wrapper-72 display-server-6 display-server-33 master-server-17 master-server-27 virtual_sdcard-9 display-server-37 master-server-47 master-server-44 master-server-79 -->
<details><summary>12 issues behind it: 3 can cost a print</summary>

- [A box that loses its connection can spoil the print without a
  word](box_wrapper.md#a-box-that-loses-its-connection-can-spoil-the-print-without-a-word)
- [A CFS that the print does not use can pause it](box_wrapper.md#box_wrapper-88)
- [An unknown error of the box gives no message, and the print runs
  empty](box_wrapper.md#an-unknown-error-of-the-box-gives-no-message-and-the-print-runs-empty)
- [Many faults show only "Unknown exception"](display_server.md#display-server-6)
- [When two faults come together, only one is shown](display_server.md#display-server-33)
- [Some errors of Klipper never reach the screen](master_server.md#master-server-17)
- [A fault that comes back is not shown a second time](master_server.md#master-server-27)
- [An internal error in a print looks like a pause](klipper.md#virtual_sdcard-9)
- [The number of a fault is not always the one in the log](display_server.md#display-server-37)
- [No sound at the end of a print or at an error](master_server.md#master-server-47)
- [The print history does not say why a print ended](master_server.md#master-server-44)
- [After OK on some errors the next one is not shown](master_server.md#after-ok-on-some-errors-the-next-one-is-not-shown)

</details>
<!-- end of the behind -->

### A number on the screen is right, or it is not there

A sensor that has failed goes on showing its last number, or 128 °C. Better: every reading carries its age, and what is not
known is shown as not known.

<!-- behind: bet0-5 box_wrapper-47 cfs0-12 app-server-8 app-server-7 mot_023-14 display-server-10 display-server-11 metadata-1 app-server-15 app-server-31 master-server-55 libtinymp3.so-1 display-server-14 master-server-54 timezone.sh-1 sysfixtime-1 -->
<details><summary>17 issues behind it</summary>

- [A belt sensor that fails goes on showing its last
  tension](belt_mdl.md#a-belt-sensor-that-stands-still-lets-the-printer-tighten-on-and-on)
- [A missing sensor of the dryer shows as 128 °C](box_wrapper.md#box_wrapper-47)
- [A broken humidity sensor is not noticed](cfs_firmware.md#cfs0-12)
- [The app gives no warning about an empty spool before a print](app_server.md#app-server-8)
- [The app shows the filament left of a spool that is gone](app_server.md#app-server-7)
- [The current of a resting motor is an old value](motor_control_wrapper.md#mot_023-14)
- [The remaining time never goes up](display_server.md#display-server-10)
- [The screen shows the wrong print speed](display_server.md#display-server-11)
- [The print history shows too short a time for long prints](klipper.md#metadata-1)
- [App and network contradict each other about two versions](app_server.md#app-server-15)
- [The app counts 4 GB of an empty storage as used](app_server.md#app-server-31)
- [Version numbers above 255 are compared wrong](master_server.md#master-server-55)
- [The player's loudness steps are no decibels](vendor_tools.md#libtinymp3so-1)
- [The printer's own files show up under "USB"](display_server.md#display-server-14)
- [A second USB stick is not seen](master_server.md#master-server-54)
- [The clock is wrong in summer in some places](system.md#timezonesh-1)
- [The clock starts in 2020 every time](system.md#sysfixtime-1)

</details>
<!-- end of the behind -->

### A button works at once, or it is grey and says why

Pause does nothing while a print is prepared, and the app does not say so. Buttons can wait two seconds while an error is
shown, and a macro of your own for loading goes wrong behind the screen's button when it has a condition in it.

<!-- behind: master-server-70 master-server-36 master-server-63 display-server-52 audio-server-2 app-server-14 master-server-49 web-server-13 web-server-23 -->
<details><summary>9 issues behind it</summary>

- [Buttons wait up to two seconds while an error is shown](master_server.md#master-server-70)
- [Pause does nothing while the printer prepares a print](master_server.md#master-server-36)
- [Own macros for loading go wrong on the screen's buttons](master_server.md#master-server-63)
- ["Print again" makes the screen stand still with large files](display_server.md#display-server-52)
- [Key sounds lag behind when you tap fast](services.md#audio-server-2)
- [The app shows an old state at the start of a print](app_server.md#app-server-14)
- [Every print starts a few seconds late](master_server.md#master-server-49)
- [Downloads wait for each other](web_server.md#web-server-13)
- [Each change of a print file sends the whole list again](web_server.md#web-server-23)

</details>
<!-- end of the behind -->

### The log holds what went wrong, and it is still there afterwards

Normal messages to CFS and motors fill the log as warnings and errors, the levelling sensor fills Fluidd's console with its
own numbers, and the system's log is gone when you switch off. Write what went wrong, count the rest, and keep the last two
starts: about five lines each.

<!-- behind: log-1 klippy-2 serial_485_queue-4 serial_485_wrapper-5 app-server-20 web-server-22 box_wrapper-57 auto_addr_wrapper-5 prtouch_v3_wrapper-19 -->
<details><summary>9 issues behind it</summary>

- [The system's log is lost when you switch off](system.md#log-1)
- [Without internet the log of the day before is deleted at midnight](klipper.md#klippy-2)
- [Klipper's log is full of errors that are none](serial_485_queue.md#serial_485_queue-4)
- [The log is full of normal messages marked as warnings](serial_485_wrapper.md#serial_485_wrapper-5)
- [Without the agreement the log fills up with one line a second](app_server.md#app-server-20)
- [With a slicer connected the log fills up](web_server.md#web-server-22)
- [The console fills with raw messages of the motors](box_wrapper.md#box_wrapper-57)
- [Errors in the search for boxes are written nowhere](serial_485_wrapper.md#auto_addr_wrapper-5)
- [The levelling sensor writes each of its steps into the console](prtouch_v3_wrapper.md#prtouch_v3_wrapper-19)

</details>
<!-- end of the behind -->

## Boards and cables

### A board that hangs switches everything off, starts again and says so

Nothing restarts the board of a motor or a belt when its program crashes, and its motor probably stays on. The chip has a
watchdog, and three lines start it.

<!-- behind: mot_023-1 bet0-4 cfs0-5 mcu0_140-2 mot_023-13 noz0_130-3 cfs0-7 mot_023-5 -->
<details><summary>8 issues behind it: 1 dangerous</summary>

- [A crashed motor board stays silent and may keep the motor
  on](motor_control_wrapper.md#a-crashed-motor-board-stays-silent-and-may-keep-the-motor-on)
- [A crashed belt board stays silent until the printer is switched off](belt_mdl.md#bet0-4)
- [Nothing restarts the box when its program stops](cfs_firmware.md#cfs0-5)
- [A board whose clock does not start stays silent for good](mcu_firmware.md#mcu0_140-2)
- [A motor board without its crystal runs on and says nothing](motor_control_wrapper.md#mot_023-13)
- [The extruder's motor can keep the board in the head from starting](mcu_firmware.md#noz0_130-3)
- [The first load after switching on can fail](cfs_firmware.md#cfs0-7)
- [Each Home uses memory of a motor board twice, without harm](motor_control_wrapper.md#mot_023-5)

</details>
<!-- end of the behind -->

### An error on the cable ends one question, never the cable

CFS, motors and spool holder share one cable, and one error can silence them all until the printer is switched off. Better:
one owner of the cable gives every question a number and a deadline, and lets stop go first.

<!-- behind: serial_485_wrapper-1 serial_485_queue-2 serial_485_queue-1 serial_485_wrapper-2 serial_485_wrapper-3 serial_485_wrapper-4 serial_485_queue-3 motor_control_wrapper-10 bet0-2 box_wrapper-64 cfs0-17 rfd0-2 noz0_130-2 mcu_util_485-4 mcu_util_485-5 auto_addr_wrapper-1 -->
<details><summary>16 issues behind it: 1 can cost a print</summary>

- [One error can silence CFS, motors and spool holder
  together](serial_485_wrapper.md#one-error-can-silence-cfs-motors-and-spool-holder-together)
- [An error of the serial port ends the listening for good](serial_485_queue.md#serial_485_queue-2)
- [Two messages that come close together: one gets lost](serial_485_queue.md#serial_485_queue-1)
- [Whoever asks a board waits without a
  limit](serial_485_wrapper.md#one-error-can-silence-cfs-motors-and-spool-holder-together)
- [A late answer is taken for the answer to the next question](serial_485_wrapper.md#serial_485_wrapper-3)
- [One silent board makes all others wait](serial_485_wrapper.md#serial_485_wrapper-4)
- [After a disturbed message the next answer can hang](serial_485_queue.md#serial_485_queue-3)
- [A cut off answer of a motor stops the printer](motor_control_wrapper.md#motor_control_wrapper-10)
- [Other traffic on the cable can spoil the belt measurement](belt_mdl.md#bet0-2)
- [A short answer of a box is misread](box_wrapper.md#box_wrapper-64)
- [A load can fail when one message is disturbed](cfs_firmware.md#cfs0-17)
- [A disturbed message can stop the tag reader](filament_rack_wrapper.md#rfd0-2)
- [A second question to the extruder's motor stays without an answer](mcu_firmware.md#noz0_130-2)
- [The updater takes any message for the answer it waits for](flashing.md#mcu_util_485-4)
- [An answer in two pieces can crash the updater](flashing.md#mcu_util_485-5)
- [The search for more boxes slows every answer of the box](serial_485_wrapper.md#auto_addr_wrapper-1)

</details>
<!-- end of the behind -->

## Start and programs

### A program that ends or hangs is started again, and the screen says so

Nothing starts Klipper or Fluidd again after a crash, although one line in each start script would do it. A program that
hangs is never noticed.

<!-- behind: klipper-4 Monitor-1 Monitor-2 auto_addr_wrapper-3 master-server-24 master-server-71 -->
<details><summary>6 issues behind it</summary>

- [Nothing starts Klipper or Fluidd again after a crash](system.md#klipper-4)
- [A program that hangs is never started again](services.md#monitor-1)
- [A broken program is started every ten seconds for ever](services.md#monitor-2)
- [One error ends the search for boxes for good](serial_485_wrapper.md#auto_addr_wrapper-3)
- [Restarting single programs can leave the screen dark](master_server.md#master-server-24)
- [USB sticks and cables can stop being noticed until a restart](master_server.md#master-server-71)

</details>
<!-- end of the behind -->

### The printer starts with the parts that answer

One silent motor board stops the start, and nobody says which one. Name it, and keep the rest usable for the repair.

<!-- behind: motor_control_wrapper-9 motor_control_wrapper-20 mcu_util_485-6 mcu0_140-4 mcu_util-2 -->
<details><summary>5 issues behind it</summary>

- [A silent motor board stops the start, and nobody says which one](motor_control_wrapper.md#motor_control_wrapper-9)
- [Without the closed-loop motors the printer does not start](motor_control_wrapper.md#motor_control_wrapper-20)
- [Every start waits for CFS boxes that do not exist](flashing.md#mcu_util_485-6)
- [After FIRMWARE_RESTART the boards let you wait 15 seconds](mcu_firmware.md#mcu0_140-4)
- [The main board gets one second to answer, not three](flashing.md#mcu_util-2)

</details>
<!-- end of the behind -->

### The maker's tests stay with the maker

The factory's board test replaces your `printer.cfg`, and a leftover test command makes Klipper stand still.

<!-- behind: display-server-54 printer-32 load_ai-2 cfs6-8 display-server-48 -->
<details><summary>5 issues behind it</summary>

- [The factory's board test deletes your settings](display_server.md#display-server-54)
- [Fluidd shows Creality's test commands as plain buttons](klipper.md#printer-32)
- [A leftover test command makes Klipper stand still](ai.md#load_ai-2)
- [A factory order can make tags unreadable](cfs_pro.md#cfs6-8)
- [Security: a hidden page for the factory](display_server.md#display-server-48)

</details>
<!-- end of the behind -->

### What runs for months does not grow, and the compiler watches the memory

Orders from the app and long prints cost a little memory that never comes back, and above 150 MB the main program ends
itself, also during a print. A language that gives memory back by itself, and refuses to use what is gone, closes most of
this group.

<!-- behind: mymovie-1 master-server-26 cfs0-1 libcrealitycloud.so-7 app-server-23 libcrealitycloud.so-15 web-server-30 web-server-31 auto_addr_wrapper-2 mymovie-3 -->
<details><summary>10 issues behind it</summary>

- [Memory use grows during a print](mymovie.md#mymovie-1)
- [The screen goes dead for a while when the memory runs full](master_server.md#master-server-26)
- [After 1.7 km of filament one load fails](cfs_firmware.md#cfs0-1)
- [The connection to the app restarts now and then](app_server.md#libcrealitycloudso-7)
- [The number of a sent log can be wrong](app_server.md#app-server-23)
- [An update's download works with what it has thrown away](app_server.md#libcrealitycloudso-15)
- [An unplugged CFS box is read once more](web_server.md#web-server-30)
- [The slot's letter comes from a text that is already gone](web_server.md#web-server-31)
- [The search is meant to be slower during a pause](serial_485_wrapper.md#auto_addr_wrapper-1)
- [Small mistakes in the move planner without a known effect](mymovie.md#mymovie-3)

</details>
<!-- end of the behind -->

### The move comes first, and work that nobody needs is not done

The main program copies and compares its whole state a hundred times a second, also while the printer prints.

<!-- behind: virtual_sdcard-13 master-server-53 Monitor-3 get_sn_mac.sh-2 -->
<details><summary>4 issues behind it</summary>

- [The printer stands still for a moment at each start and end of a print](klipper.md#virtual_sdcard-13)
- [The printer is busy with itself while it prints](master_server.md#master-server-49)
- [Looking for ten programs starts fifty others](services.md#monitor-3)
- [Asking for the serial number reads all eight stored numbers](system.md#get_sn_macsh-2)

</details>
<!-- end of the behind -->

### Everything is source, and can be kept up to date

Creality's changes sit in the middle of Klipper's files from 2022, some parts come compiled, and the Linux is from 2020. What
is special about this printer belongs in files of its own, so that Klipper, Moonraker, Fluidd and the kernel can move on.

<!-- behind: kernel-4 klipper-6 klipper-7 kernel-3 mcu0_140-10 opkg-1 kernel-1 tlsc6x.ko-3 -->
<details><summary>8 issues behind it</summary>

- [Security: the printer's Linux is from 2020](system.md#kernel-4)
- [The printer's Klipper is from the end of 2022](system.md#klipper-6)
- [Creality's own parts of Klipper are closed](system.md#klipper-7)
- [The source of the printer's Linux is not public](system.md#kernel-3)
- [Creality's published source does not give the program that they ship](mcu_firmware.md#mcu0_140-10)
- [The printer cannot install more software](system.md#opkg-1)
- [USB boards for Klipper are not found](system.md#kernel-1)
- [Another Linux does not know one of the two touch chips](services.md#tlsc6xko-3)

</details>
<!-- end of the behind -->

## What owners miss

The printer cannot do these, or could and does not. What gives most for the work comes first. The lines are those of
Creality's version.

<!-- missed: display-server-1 box_wrapper-50 printer-16 web-server-25 box_wrapper-51 box_wrapper-75 pause_resume-3 display-server-60 printer-20 master-server-51 box_wrapper-53 box_wrapper-76 box_wrapper-74 display-server-59 master-server-61 virtual_sdcard-16 motor_control_wrapper-23 prtouch_v3_wrapper-13 display-server-42 printer-19 virtual_sdcard-17 box_wrapper-73 motor_control_wrapper-24 mcu_update-1 upgrade-server-1 auto_uvc.sh-2 web-server-24 webrtc_local-2 prtouch_v3_wrapper-18 cfs0-21 kernel-1 kernel-2 master-server-72 display-server-30 tlsc6x.ko-3 libcrealitycloud.so-9 web-server-23 libcrealitycloud.so-14 libcrealitycloud.so-13 mcu_util_485-6 klipper-6 printer-27 -->
1. [No emergency stop on the screen, and Stop does nothing at
   times](master_server.md#the-stop-button-can-take-minutes-or-do-nothing-at-all). *Better:* Every page has an emergency
   stop, and it works in every state. *It takes:* Let Stop through in every state, and an emergency stop beside it (30
   lines).
2. [Every change waits up to 25 s for the fan](box_wrapper.md#box_wrapper-50). *Better:* Measure how long a flushed piece
   needs to set, and do the slow steps of a change at the same time. *It takes:* Make the time a setting, and try 1 to 2 s (2
   lines).
3. [Useful parts of Klipper are there but switched off](klipper.md#printer-16). *Better:* What the system can do is switched
   on, or the settings page offers it. *It takes:* Four lines in `printer.cfg`.
4. [The printer's own address in a browser shows nothing](web_server.md#web-server-25). *Better:* The printer's address opens
   its page. *It takes:* Let it lead to Fluidd (1 line).
5. [Every change throws away at least 160 mm of filament](box_wrapper.md#box_wrapper-51). *Better:* Flush into infill or a
   waste object, and learn the smallest clean flush for each pair. *It takes:* Take the slicer's number when it gives one;
   the minimum only without one (3 lines).
6. [After every print the filament goes back into the box](box_wrapper.md#box_wrapper-75). *Better:* The filament stays in
   the head until another one is needed or the printer rests for long. *It takes:* Leave it in when the next file begins with
   the same slot, and pull it back after some minutes (25 lines).
7. [You cannot tell a running print to pause at a layer](klipper.md#pause_resume-3). *Better:* "Pause at this layer", set
   from the screen or a browser while the print runs, with a note of what you want to do then. *It takes:* Compare the
   layer's number with the wish each time it goes up (15 lines).
8. [Nothing tells you how crooked the bed is](display_server.md#display-server-60). *Better:* After each measurement the
   screen shows the bed as a map, and says which corner to turn, which way and how far. *It takes:* A page with the map, and
   a message above a limit that names the corner (screen).
9. [No slow cooling after ABS, ASA or PC](klipper.md#printer-20). *Better:* The filament says how fast a part may cool. Bed
   and chamber go down together at that speed, and the screen says when you can open the door. *It takes:* Lower bed and
   chamber in steps when the chamber was heated (10 lines in the end macro).
10. [Nobody notices an empty print from the spool
    holder](master_server.md#nobody-notices-an-empty-print-from-the-spool-holder). *Better:* Every print is watched for flow,
    wherever the filament comes from. *It takes:* Use the sensor of the spool holder too (20 lines).
11. [The rest of a spool goes into the waste](box_wrapper.md#box_wrapper-53). *Better:* Use the last metres in the print, and
    say before the start whether the spool is long enough. *It takes:* Print the rest first when refill is off, as with
    refill on (10 lines).
12. [A refill leaves its mark wherever the spool ends](box_wrapper.md#box_wrapper-76). *Better:* The change waits for the
    infill of the layer in which the tube runs empty. The box has told of the end long before. *It takes:* Remember that the
    spool has ended and stop at the next inner line or layer (30 lines).
13. [A colour cannot move to another slot once the print runs](box_wrapper.md#box_wrapper-74). *Better:* Colours and slots
    can be changed at any time. It holds from the next change of filament on, and the screen says so. *It takes:* Open the
    page with colours and slots in a pause too (30 lines).
14. [The temperatures of a slot can be seen, but not changed](display_server.md#display-server-59). *Better:* Temperature and
    speed of a slot can be typed in on the screen, without an account, and every step uses them. *It takes:* Open the keypad,
    and let the CFS use what was typed (screen, 15 lines).
15. [Nothing looks for warped, loose or dragged parts](master_server.md#nothing-looks-for-warped-loose-or-dragged-parts).
    *Better:* The camera also looks for warped, loose and dragged parts. *It takes:* Start them every few minutes like the
    check for spaghetti (30 lines).
16. [A cancelled print cannot be taken up again](klipper.md#virtual_sdcard-16). *Better:* A print can be taken up at any
    layer, after a cancel, a fault or a restart. *It takes:* Keep the place until the next print starts, and offer to go on
    (40 lines and a page on the screen).
17. [The motors measure their heat, and nobody can see it](motor_control_wrapper.md#motor_control_wrapper-23). *Better:*
    Heat, voltage and load of each motor stand on the status page, and one that gets warmer than usual is named early. *It
    takes:* Raise the limit from 12 to 18 (2 lines), and show the numbers.
18. [The measurement of a print's area is not kept](prtouch_v3_wrapper.md#prtouch_v3_wrapper-13). *Better:* Keep a mesh for
    each plate and temperature, and say on the screen how old the one in use is. *It takes:* Save it together with the area
    and temperature (4 lines).
19. [A spool without a tag always counts as full](display_server.md#display-server-42). *Better:* Every spool has a weight,
    from its tag or typed in, and the printer counts it down. *It takes:* A field for the weight, counted down by the length
    that was printed (60 lines).
20. [Nobody helps you to free a clogged nozzle](klipper.md#printer-19). *Better:* The message about a clog leads into the
    cleaning, step by step with pictures, and the print waits as long as it takes. *It takes:* A macro with four steps and
    messages between them (40 lines).
21. [The reminder for the CFS's desiccant counts hours, not humidity](klipper.md#virtual_sdcard-17). *Better:* Reminders come
    from what is measured: humidity for the desiccant, force for rods and belts, filament for the nozzle. *It takes:* Remind
    when the humidity stays above a limit for a day (15 lines).
22. [One print cannot use the CFS and the spool holder together](box_wrapper.md#box_wrapper-73). *Better:* The spool holder
    is one more slot. At its turn the printer stops, asks you to push the filament in, loads it and goes on. *It takes:*
    Treat the holder as a slot that is loaded by hand: stop, ask for the filament, go on (60 lines).
23. [The motors feel dirt and wear, and nobody asks them](motor_control_wrapper.md#motor_control_wrapper-24). *Better:* A
    check-up at the push of a button: each axis runs its length, and the printer compares the force with the day it was new
    and shows where it got stiff. *It takes:* Move each axis over its whole length now and then and keep the current as a
    curve (60 lines).
24. [Nothing warns you while the boards get new programs](flashing.md#mcu_update-1). *Better:* The screen names the board
    that gets its new program, shows how far it is, and says: do not switch off. *It takes:* Write a line on the start
    picture while the updater works (30 lines).
25. [An update does not show how far it is](flashing.md#upgrade-server-1). *Better:* Every update shows which part it writes
    and how far it is. *It takes:* Read the steps that swupdate and the board updater print, and pass them on (40 lines).
26. [The size of the live picture cannot be changed](camera.md#auto_uvcsh-2). *Better:* Size and rate are settings, among
    those that the camera offers. *It takes:* Read the values from a file (6 lines).
27. [The fans can only be switched on and off from the network](web_server.md#web-server-24). *Better:* What can be read can
    be set, in the same unit. *It takes:* Hand on the percent (3 lines).
28. [Home automation and other programs cannot show the camera](camera.md#webrtc_local-2). *Better:* A plain stream and
    single pictures at an address that every program understands. *It takes:* Offer single pictures and a plain stream as
    well (200 lines).
29. [The force sensor in the head rests while it prints](prtouch_v3_wrapper.md#prtouch_v3_wrapper-18). *Better:* The head
    notices a clog or a hit by the force on the nozzle and pauses before the print is lost. *It takes:* Read it during a
    print too and compare it with what is usual. That needs trials on a printer.
30. [You cannot write tags for your own spools](cfs_firmware.md#cfs0-21). *Better:* Read an open format for tags beside
    Creality's, so that every spool can have one. *It takes:* Read an open format beside it (a few hundred lines).
31. [USB boards for Klipper are not found](system.md#kernel-1). *Better:* The drivers for the usual USB boards are in the
    kernel. *It takes:* Build the driver as a module for this kernel, as programs/touch-drivers/ does for the touch panel (1
    option).
32. [No VPN and no containers on the printer](system.md#kernel-2). *Better:* The kernel has a tunnel device, so the printer
    can be reached safely from outside. *It takes:* The tunnel as a module (1 option); containers need a kernel of its own,
    such as the one of linux/kernel/.
33. [A print cannot start at a set time](master_server.md#master-server-72). *Better:* A print starts at a set time, after
    the camera has seen an empty bed. *It takes:* Start the chosen file at the time (60 lines and a page on the screen).
34. [Ten pages that nothing opens](display_server.md#display-server-30). *Better:* The measured bed is a page of its own. *It
    takes:* Take them out, or give them a button.
35. [Another Linux does not know one of the two touch chips](services.md#tlsc6xko-3). *Better:* Both touch chips work. *It
    takes:* Send the patch to Linux.
36. [A large update never arrives over a slow line](app_server.md#libcrealitycloudso-9). *Better:* Downloads go on after a
    break. *It takes:* Go on where it stopped (20 lines).
37. [Each change of a print file sends the whole list again](web_server.md#web-server-23). *Better:* Lists are sent once and
    then as changes. *It takes:* Send the changed entry (30 lines).
38. [A file from a cloud of your own does not load](app_server.md#libcrealitycloudso-14). *It takes:* Take the name from the
    address and check only a sum that is there (8 lines).
39. [Two printers push each other off a cloud of your own](app_server.md#libcrealitycloudso-13). *Better:* Every printer has
    a name of its own. *It takes:* Use the printer's serial name (1 line).
40. [Every start waits for CFS boxes that do not exist](flashing.md#mcu_util_485-6). *Better:* The printer remembers which
    boards it had, and waits only for those. *It takes:* Stop after a round that found nothing new (3 lines).
41. [The printer's Klipper is from the end of 2022](system.md#klipper-6). *Better:* Everything that is special about this
    printer lies in files of its own, so that Klipper, Moonraker and Fluidd can be kept up to date. *It takes:* Take over
    single improvements, file by file; the whole is work for weeks.
42. [A pause leaves little room above a tall part](klipper.md#printer-27). *Better:* You choose how far the bed goes down in
    a pause. *It takes:* A setting for the distance in the macro for the pause (2 lines).
<!-- end of the missed -->

<!-- These are better or a feature too, but nobody misses them in daily use. -->
<!-- left out: burn-server-1 prtouch_v3_wrapper-19 auto_addr_wrapper-5 box_wrapper-57 cfs0-11 filament_rack_wrapper-9 master-server-53 motor_control_wrapper-21 rfd0-4 serial_485_wrapper-5 virtual_sdcard-13 web-server-22 fstab-1 get_sn_mac.sh-2 swupdate_cmd-2 Monitor-3 -->
