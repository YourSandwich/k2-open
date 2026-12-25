# Checks with the camera: known issues

These programs look at the camera's pictures: for spaghetti, things on the bed, the plate, and in the tests of flow and
pressure advance.

**Worth knowing first:**

<!-- first: master-server-28 master-server-7 master-server-60 master-server-61 load_ai-1 -->
1. [The check for spaghetti can stop working in the middle of a print](master_server.md#master-server-28). A short Pause and
   Resume starts it again. Look at the print yourself now and then.
2. [The camera checks say all is clear when they could not
   look](master_server.md#the-camera-checks-say-all-is-clear-when-they-could-not-look). Look at the plate yourself before a
   print. A clean start is no proof that the check ran.
3. [After a warning about spaghetti the camera is silent for 20
   minutes](master_server.md#after-a-warning-about-spaghetti-the-camera-is-silent-for-20-minutes). Take the loose filament
   out before you go on, or stay with the printer.
4. [Nothing looks for warped, loose or dragged parts](master_server.md#nothing-looks-for-warped-loose-or-dragged-parts). Look
   at the print yourself now and then.
5. [The check of the waste chute costs time and sees one change in three](#load_ai-1). Switch it off when you empty the chute
   yourself before long prints.
<!-- end of the first -->

<!-- words -->
The worst come first. A number on the screen, such as FS2831, is explained [with all the others](../../docs/errors.md).
<!-- end of the words -->

<!-- issues: load_ai.py EMdetection libncnn_yolov5.so -->

## These cost you time

The print can be saved, or the printer has to be switched off and on.

- <a name="load_ai-2"></a>**A leftover test command makes Klipper stand still.** Do not use it.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>A leftover test command makes Klipper stand still (load_ai-2)</summary>

- **What you see:** The command `LOAD_AI_DEAL` sends a picture to a computer of Creality's own developers. Nobody answers
  there, Klipper waits for the connection and does nothing else meanwhile, and a running print breaks off.
- **When:** By hand: `LOAD_AI_DEAL`.
- **Where:** `load_ai.py:526` in Creality's image
- **How to mend it:** Take the command out.
- **In a program of your own:** No test of the maker's in the printer you buy.

</details>

</details>

## Annoying, but the print goes on

- <a name="load_ai-1"></a>**The check of the waste chute costs time and sees one change in three.** Switch it off when you
  empty the chute yourself before long prints.
- <a name="emdetection-1"></a>**The test for the flow hardly looks at its own pictures.** Leave this test off, and find the
  flow with a test print of your slicer.

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The check of the waste chute costs time and sees one change in three (load_ai-1)</summary>

- **What you see:** With this check switched on, every third filament change stops for a picture and its judgement, from
  about 3 to 13 seconds. The two changes in between are not checked.
- **When:** Always, with the check of the waste chute switched on.
- **Where:** `load_ai.py:280` in Creality's image, `load_ai.py:439` in Creality's image
- **How to mend it:** Take the picture at each change and judge it while the print goes on (20 lines).
- **In a program of your own:** The picture is judged beside the print. The print stops only when the chute is full.

</details>

<details><summary>The test for the flow hardly looks at its own pictures (EMdetection-1)</summary>

- **What you see:** The test for the flow takes its number from the print file and not from its pictures. Only a file that
  was sliced with a flow of exactly 0.95 gets what the pictures show. With any other, they move the number by 3 percent at
  most.
- **When:** Always, with the test for the flow switched on. It is off when the printer is new.
- **Where:** [`em_detection.cpp:767`](../../programs/ai/EMdetection/em_detection.cpp#L767),
  [`em_detection.cpp:581`](../../programs/ai/EMdetection/em_detection.cpp#L581),
  [`AppFuncModule.c:3657`](../../programs/master_server/Control/AppFuncModule.c#L3657)
- **How to mend it:** Give out what was measured, for every flow (10 lines).
- **In a program of your own:** A test tells what it measured, or that it could not measure.

<!-- text: EMdetection-1 -->

The answer lies within 3 of `100 - (flow * 100 - 95)`: one of the three measured estimates when it is that near, otherwise
this number less 1, 2 or 3 (`adjust_value` `0x19e30`, `nearest_whole` `0x18d30`). With a flow of exactly 1 it is an estimate
that is 2 to 4 away from 95, otherwise 100.

<!-- end of the text -->

</details>

</details>

## Harmless

- <a name="libncnn_yolov5so-1"></a>**The second check for a missing plate never finds anything.**

<details><summary>More about each of these, also for programmers</summary>

<details><summary>The second check for a missing plate never finds anything (libncnn_yolov5.so-1)</summary>

- **What you see:** A second way to look for a missing plate compares pictures. Its settings are not on the printer, so it
  never finds anything. With settings it would work the wrong way round: a plate that is there would be reported as missing.
- **When:** Always; it would do harm only when somebody adds the settings.
- **Where:** [`yolov5.cpp:985`](../../programs/ai/ncnn_yolov5/yolov5.cpp#L985),
  [`AppPrint.c:2712`](../../programs/master_server/Control/AppPrint.c#L2712)
- **How to mend it:** Take a high number as "the plate is there" (1 line), and add the settings.
- **In a program of your own:** One check for the plate, tried with and without a plate.

<!-- text: libncnn_yolov5.so-1 -->

The settings are `/usr/lib/yolov5/config/plate_config.json`. The folder is empty in the image (`detect_traditional_alg`
`0x1e0ac`).

`PlatformDet` `0x30bf8` gives how well the picture matches that of the plate, so a high number means the plate is there. Both
who read the number take it the other way: `master-server` (`Control/AppPrint.c` `0xff720`), and the record for the data
collection (`DataTracker::uploadDataDecideK610` `0x2b0d8`). On a PC a picture that matched at 0.9999 was written down as
`anomaly` with result 7, one without the plate at -0.17 as `normal`.

<!-- end of the text -->

</details>

</details>
<!-- end of the issues -->

## For programmers

The source here is in `programs/ai/` and keeps all of this. An address is the function's in Creality's file. [The
marks](README.md#the-marks) of the folded texts. "Stock" is Creality's version.

<details><summary>More that was found, without a line in the list</summary>

**`ai_engine`**

| Where | What | How sure | How likely |
|---|---|---|---|
| - | A length that the library gives is not checked, so the program can damage its own memory | read | not known |
| `Detector::detect` `0x4d51c` | When the old picture cannot be deleted, the message for it prints a program object instead of the text the command gave | read | after a fault |
| `Detector::cut_blob` `0x4e550` | The settings for the blob check are looked for at `../blob_opt/parameter.xml`, from whatever folder the program was started in | read | never in stock: nothing asks for the blob check |
| `cflags_parse` `0x7e3ec` | An option it does not know is taken without a word; the test for it can never be true | read | by hand |
| `is_valid` `0x7e14c` | Every option is checked by the rule of the first one | read | never in stock: no option has a rule |
| - | Not every character of an encoded text is checked before it is decoded | read | never in stock |

**`libncnn_yolov5.so`**

| Where | What | How sure | How likely |
|---|---|---|---|
| `detect_yolov5` `0x22e1c` | The check for a blob on the nozzle loads `yolov5n-blob`, a network that is not in the image, and goes on when that fails | read | never in stock: `master-server` does not ask for it |
| `PlatformDet` `0x30bf8` | The last `return` is missing. When the comparison gives neither "there" nor "missing", as without the settings above, the program runs on into the code for an empty picture: it frees the picture a second time, which finds nothing left, and answers -1, "failed", by luck | read | always, when it is asked for; without effect |
| `get_results` `0x1f9e0` | The number that says whether a thing lies on the plate is never set by most checks, so the program prints whatever was in memory (`platform:1097696960`). Only spaghetti and the plate check set it. `ai_engine` does not pass it on | tested | always; without effect |
| `cv2d::MSSIM` `0x2ff74` | The settings object it makes for every check of the purge chute is never freed | read | always; the program ends right after |
| `cv2d::similarity` `0x2dbbc` | The function that should read its settings file does nothing, so the limits for "the same picture" are always the built-in ones | read | always |
| `cv2d::SpecularHighlightRemoval` `0x2cfe0` | Memory taken with `malloc` in `0x2d058` is given back with `delete[]` | read | never in stock: the check that uses it is not called |
| `PlatformSeg::square_projection` `0x387bc` | A point of the plate's edge is left out when it lies too far to one side of the camera, but not when it lies too far to the other | read | not known |

**`EMdetection`, the flow test**

| Where | What | How sure | How likely |
|---|---|---|---|
| `main` `0x1a9e0` | For a test of one layer the answer is 99 when the measured value is below 101, and 101 otherwise | read | always, with such a test |
| `main` `0x1a9e0` | For ABS one of the two tables of line widths is never filled, so the third of the three estimates is always 0 | read | always, with ABS |
| `main` `0x1a9e0` | A picture folder without usable pictures ends the program with success and without a number | read | after a fault |

**`yolo_attention`, the pressure advance test**

| Where | What | How sure | How likely |
|---|---|---|---|
| `main` `0x19bc0` | With a printer type it does not know the program aborts itself | read | by hand |

**`detection`, a test tool that nothing starts**

| Where | What | How sure | How likely |
|---|---|---|---|
| - | The same unchecked length as in `ai_engine` | read | by hand |

Ideas for something better: see [README](README.md). The networks themselves were not judged here: how often a check is right
or wrong can only be counted with many pictures of real prints.

</details>
