# AI checks

The printer can look at camera pictures to find spaghetti, things left on the plate and a missing plate, and to measure flow
and pressure advance. **All of it is off until you turn it on** on the screen, in the phone app or [from your
network](lan.md). A print works without it.

## What the screen says

| On the screen | What was seen | What happens |
|---|---|---|
| **AC0101** "A print quality issue has been detected and printing has been paused" | spaghetti in three pictures in a row | the print pauses. After you resume, it stays quiet for 20 minutes |
| **AC0500** "Printing quality issues detected by AI" | the same, with `pausePrint` turned off | nothing, the print continues |
| **AC0104** "Foreign object detected on the printing plate" | something on the plate before the print | the print waits for you. Clear the plate first, the printer does not look a second time. Then resume or cancel |
| **AC0123**, **AC0124** "Detected printing plate is missing" | no plate, or no plate and something on it | the same |
| **AC0521** "Camera detected as dirty or obstructed" | a dirty lens or something in front of it, before the print | the same |
| **AC0119** "Detected waste chute is block" | filament waste under the nozzle, twice in a row | the print pauses |
| **AC0103**, **AC0503** "Detected a issue with the print quality of the first layer" | the first layer, by laser. Never on a K2 Plus, it has none | pause, or only the message |
| **AC0504**, **AC0511**, **AC0512** "printing with default values" | the test of pressure advance or flow gave nothing | the print continues with the default. After AC0504 for a file that names no speeds the print can run without any pressure advance |

A check that cannot run never stops a print: `master-server` writes `camera ai detect fail` into its log and continues.

## When each check looks

| Check | When | Limit |
|---|---|---|
| dirty lens | before the print | 65 % |
| something on the plate, no plate | before the print, while the bed moves down | 62.5 % and 60 % |
| spaghetti | every 20 s while it prints. After a hit every 5 s | 60 %, and 70 % for the third picture |
| waste under the nozzle | in every third filament change with the CFS | 80 % |
| pressure advance, flow | in the calibration before a print, with lines printed for it | - |

Warping and blobs have a check in the program too, but nothing calls them.

The settings are under `ai_control` in `/mnt/UDISK/creality/userdata/config/user_print_refer.json`:

| Setting | What it does |
|---|---|
| `switch` | turns on the checks of lens, plate and spaghetti |
| `wasteSwitch` | turns on the check of the waste |
| `flowDetect`, `flowEmDetect` | turn on the tests of pressure advance and flow |
| `pausePrint` | 1 pauses at spaghetti or a bad first layer, 0 only tells you |
| `sundriesTruth`, `plateMissingTruth`, `wasteTruth` | the limits in percent. Those of spaghetti are fixed in `master-server` |
| `dataCollect` | keeps the pictures on the printer. Another switch decides [whether they are sent](#what-leaves-the-printer) |

## How it works

```
 master-server --> ai_engine CAMERA MODE --> libai_capture --> camera program --> picture
                        |
                        +--> libncnn_yolov5 with one of eight networks --> a line for each thing found --> master-server
```

One process is started for each look. It prints what it found as text and ends. There is no server and no port.

| Program | What it does |
|---|---|
| `ai_engine` | the checks. Mode 0 is spaghetti, 1 the plate, 4 the lens, 5 the waste, 7 a missing plate |
| `libncnn_yolov5.so` | runs the networks, with Tencent's `ncnn`. They are in `/usr/lib/yolov5`, 14 MB |
| `yolo_attention` | reads the test print and prints a number for the pressure advance. -1, -2 and -3 are errors |
| `EMdetection` | reads the test print and prints `em_value: N`, the flow in percent |
| `detection` | a test tool that nothing starts |
| `load_ai.py` | starts `ai_engine` from Klipper for the waste check |

For a check of your own, write a program with the name and the output of `ai_engine`: a line with the number of rows, a line
with titles, then for each thing its number, label, probability, and the place and size of its box.

## What leaves the printer

**Pictures leave the printer only when the switch for sharing data is on.** Accepting the privacy agreement on the screen
turns it on, and you can turn it off alone on the page for AI detection. The picture is then copied into a folder, together
with what was found, model, system version and the numbers of the print. For the flow test it is a zip of the pictures.
Creality's program for usage records sends them. **These are photos of the inside of your printer with your print on it.**

Klipper's `load_ai.py` also has a command that sends a picture of the nozzle camera to a fixed address. Nothing on the
printer uses it.

## Bugs in Creality's version

[What goes wrong with these checks](../notes/issues/ai.md), with what you can do about it.

## Try it on a PC

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
tests/ai/headers.sh                        # once: OpenCV, minizip and json, 150 MB
tests/ai/ncnn.sh                           # once: Tencent's ncnn, about ten minutes
programs/ai/build.sh ai_engine OUT         # or libncnn_yolov5, detection, yolo_attention, EMdetection
```

The source is in [`programs/ai/`](../programs/ai). All functions give the same machine code as Creality's.
`tests/ai/pictures_diff.sh` shows both the same 89 made-up pictures and compares the answers, the marked pictures and what
would go to the upload: no difference.

The networks cannot be written again: a build takes them from the image you download. On your own Linux the checks need
OpenCV 4.1, `ncnn`, `jsoncpp`, `minizip` and the [camera programs](cameras.md).
