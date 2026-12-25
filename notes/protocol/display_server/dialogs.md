# The dialogs of the screen

You need this page when you write a screen program of your own and want Creality's texts and buttons for an error. What an
owner does about an error is on [Errors on the screen](../../../docs/errors.md).

`display-server` 1.1.8.0. Stock's own function for the text of a dialog (`0x114a38`) was run for every number from 1 to 3999, in English, for an idle printer,
a running and a paused print. 182 numbers have a text of their own and stand below. Every other number shows the bare number, "Unknown exception" and OK.

## How a dialog comes

`master-server` puts a number and a text of values into `fault` in the shared memory ([state.md](contracts/state.md)) and sends 307. The
number is klippy's key + 2000, or one of `master-server`'s own. The screen then

1. does nothing when the file `/mnt/UDISK/creality/userdata/stop_error` exists (`0x17e5c`),
2. builds title, text and buttons from the number and the values,
3. sends 369 with number and text,
4. shows the dialog, unless a more serious one is open. An error is more serious than a warning, a question more than an error.

The values are a JSON array. The first is the axis (`x`, `y`, `z`, `z1`, `e`) for a motor and the box for the CFS, the second the slot.
Without values a motor fault has no text at all.

Some numbers get no dialog. 2890 names the slots in its values in a line that goes away after three seconds, and so do 2095, 2211,
2585, 2586 and 2587 after one second while no print is on. 2060 never takes the place of a dialog that is open.

A QR code beside the text leads to `https://wiki.creality.com/en/printers-general-documents/` and the code in the second
column, in Chinese under `/zh/`.

## What the buttons do

| button | what it sends |
|---|---|
| OK | clears the fault; for 2781 to 2830 `retryMotor` first, for 2831 to 2931 `clearMaterialBox` first |
| Retry | clears the fault; then for 2781 to 2830 `retryMotor`, and for 2784 it also resumes the print; for 2831 to 2931 `retryMaterialBox`; for any other number it resumes a paused print |
| Resume printing, Stop printing | for 115 the print that a power cut ended: `printCtr` 4 or 5 |
| Refill | clears the fault and opens the page with load and unload |

The fields stand in [commands.md](contracts/commands.md). The button is found by its text in the language of the screen, not by a number.

## The table

`<axis>`, `<box>` and `<slot>` are the values. Where the text depends on the axis, the axis stands before it. "On" in the last column means:
while a print runs or is paused.

| number | code | text | kind | buttons |
|---|---|---|---|---|
| 100 | XD0100 | File exception, please retry | warning | OK |
| 101 | AC0101 | A print quality issue has been detected and printing has been paused | error | OK; on: also Retry |
| 102 | XD0102 | File exception, please retry | warning | OK |
| 103 | AC0103 | Detected a issue with the print quality of the first layer,printing has been paused | error | OK; on: also Retry |
| 104 | AC0104 | Foreign object detected on the printing plate, printing paused | error | OK; on: also Retry |
| 109 | CF0109 | Abnormal heat break fan! | error | OK; on: also Retry |
| 110 | BM0110 | Motherboard Connection Failure | warning | OK |
| 111 | BM0111 | Nozzle connection abnormal | warning | OK |
| 112 | BM0112 | Hotbed Connection Abnormal | warning | OK |
| 113 | BS0113 | Current storage space usage has reached <used>G/<all>G(<percent>%), please clean up in time | warning | OK |
| 114 | XD0114 | CrealityCloud G-code download exception. | error | OK |
| 115 | CM0115 | Detected unfinished task, do you wish to continue printing | question | Resume printing, Stop printing |
| 116 | TR0116 | Out of filaments, printing paused. Need a refill. | question | OK, Refill |
| 117 | AC0117 | A model warping issue has been detected, printing has been paused | error | OK; on: also Retry |
| 119 | AC0119 | Detected waste chute is block. Please clean it up and try again. | error | OK, Retry |
| 120 | CA0120 | Belt tension abnormal. Please rerun the Input Shaping before using the printer | error | OK; on: also Retry |
| 121 | FR0121 | CFS filament in use. If a spool holder filament is required, retract the CFS filament first, then feed the spool holder filament and restart. | error | OK; on: also Retry |
| 122 | FR0122 | Spool holder filament in use. If CFS filaments are required, retract the spool holder filament and restart. | error | OK; on: also Retry |
| 123 | AC0123 | Detected printing plate is missing, printing paused | error | OK; on: also Retry |
| 124 | AC0124 | Detected printing plate is missing and foreign object on the printing plate, printing paused | error | OK; on: also Retry |
| 125 | XD0125 | The current version doesn't support T command desassembled G-code files. Please upgrade the firmware. | error | OK |
| 126 | FS0126 | CFS not detected. | error | OK, Retry |
| 500 | AC0500 | Printing quality issues detected by AI | warning | OK |
| 501 | TF0501 | Heat break fan speed detected to be too low | warning | OK |
| 502 | CF0502 | Mainboard fan exception | warning | OK |
| 503 | AC0503 | Detected a issue with the print quality of the first layer | error | OK; on: also Retry |
| 504 | AC0504 | Current file does not support Auto PA calibration, printing with default values. | warning | OK |
| 505 | AL0505 | AI LiDAR anomaly | warning | OK |
| 506 | AL0506 | AI LiDAR calibration failure | warning | OK |
| 507 | AL0507 | AI LiDAR alignment failure | warning | OK |
| 508 | BS0508 | Current storage space usage has reached <used>G/<all>G(<percent>%), please clean up in time | warning | OK |
| 509 | AC0509 | Chamber temp too high, camera off. It'll auto-on when temp normalizes. | warning | OK |
| 510 | AC0510 | Cavity camera failed to start, try restarting. | warning | OK |
| 511 | AC0511 | Current file does not support flow ratio calibration, printing with default values | warning | OK |
| 512 | AC0512 | Current filament does not support flow ratio calibration, printing with default values. | warning | OK |
| 513 | AC0513 | Auto PA calibration image anomaly, printing with default values | warning | OK |
| 514 | AC0514 | Auto PA calibration failed, printing with default values | warning | OK |
| 515 | AC0515 | Flow ratio calibration image anomaly, printing with default values | warning | OK |
| 516 | AC0516 | Flow ratio calibration failed, printing with default values | warning | OK |
| 517 | AC0517 | Auto PA calibration failed, printing with default values. | warning | OK |
| 521 | AC0521 | Camera detected as dirty or obstructed | warning | OK |
| 523 | AC0523 | A model warping issue has been detected | warning | OK |
| 526 | TF0526 | Model fan speed detected to be too low | warning | OK |
| 527 | AC0527 | Detected waste chute is block. | warning | OK |
| 528 | FO0528 | Printer seems to be printing without extruding | warning | OK |
| 529 | AC0529 | Nozzle camera failed to start, try restarting. | warning | OK |
| 530 | CL0530 | The leveling sensor data abnormal, printing plate detection failed. | warning | OK |
| 2000 | XS2000 | System error, try restarting | error | OK; on: also Retry |
| 2001 | XS2001 | System error, try restarting | error | OK; on: also Retry |
| 2022 | CZ2581 | Z-axis homing abnormality | error | OK |
| 2023 | CZ2581 | Z-axis homing abnormality | error | OK |
| 2060 | XS2060 | System error, try restarting | error | OK; on: also Retry |
| 2092 | XS2092 | System error, try restarting | error | OK; on: also Retry |
| 2093 | XS2093 | System error, try restarting | error | OK; on: also Retry |
| 2094 | XS2094 | System error, try restarting | error | OK; on: also Retry |
| 2095 | CX2095 | Please home in before moving the axes | warning | OK |
| 2111 | TE2111 | The nozzle temperature is below the minimum extrusion temperature | error | OK; on: also Retry |
| 2211 | Error | Print task paused | none | OK |
| 2294 | XS2294 | System error, try restarting | error | OK; on: also Retry |
| 2298 | BM2298 | Can not update MCU {0} config as it is shutdown | error | OK |
| 2351 | CZ2351 | Z-axis homing timeout, possible obstruction at the machine's base. | error | OK; on: also Retry |
| 2352 | CZ2352 | Hotbed failed to return to the maximum Z-axis position or tilt calibration at this position failed,please try again after resolving. | error | OK |
| 2353 | XS2353 | System error, try restarting | error | OK; on: also Retry |
| 2355 | BM2355 | MCU task scheduling failed, possibly due to high load or communication issues. | error | OK |
| 2357 | CL2357 | Hotbed failed to reach the maximum position. Check for sensor issues or bed tilt.Please check and retry. | error | OK |
| 2455 | XD2455 | Print file command parameters are abnormal. | error | OK |
| 2505 | Error | Motor drive exception | error | OK |
| 2509 | TE2509 | Unable to obtain nozzle temperature, the thermistor may be disconnected | error | OK; on: also Retry |
| 2510 | CB2510 | Hotbed thermistor open circuit | error | OK; on: also Retry |
| 2511 | CT2511 | The chamber thermistor may be open circuit | warning | OK |
| 2512 | BM2512 | The motherboard temperature is abnormal | error | OK; on: also Retry |
| 2515 | TE2515 | Nozzle temperature exceeds limit, thermistor may be short-circuited | error | OK; on: also Retry |
| 2516 | CB2516 | Hotbed thermistor short circuit | error | OK; on: also Retry |
| 2517 | CT2517 | The chamber thermistor may be short circuit | warning | OK |
| 2519 | CP2519 | Chamber heater fan abnormal, chamber heating closed | warning | OK |
| 2520 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2521 | CL2536 | The leveling sensor may encounter hardware failure | error | OK; on: also Retry |
| 2522 | CL2536 | The leveling sensor may encounter hardware failure | error | OK; on: also Retry |
| 2523 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2524 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2526 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2527 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2529 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2532 | CL2536 | The leveling sensor may encounter hardware failure | error | OK; on: also Retry |
| 2533 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2536 | CL2536 | The leveling sensor may encounter hardware failure | error | OK; on: also Retry |
| 2537 | CL2537 | The leveling sensor may have an external disturbance, please try again after resolving | error | OK; on: also Retry |
| 2559 | CP2559 | Chamber heating issue, please ensure the printer is sealed | warning | OK |
| 2562 | CB2562 | Hotbed Connection Abnormal | warning | OK |
| 2564 | TE2564 | The nozzle is not heating as expected | error | OK; on: also Retry |
| 2565 | CB2565 | The heat bed is not heating as expected | error | OK; on: also Retry |
| 2566 | CX2566 | X-axis motor drive abnormality | error | OK; on: also Retry |
| 2567 | CY2567 | Y-axis motor drive abnormality | error | OK; on: also Retry |
| 2568 | CZ2568 | Z-axis motor drive abnormality | error | OK; on: also Retry |
| 2571 | XD2571 | Print file is corrupted | error | OK |
| 2573 | CX2573 | X-axis homing abnormality | error | OK; on: also Retry |
| 2577 | CY2577 | Y-axis homing abnormality | error | OK; on: also Retry |
| 2581 | CZ2581 | Z-axis homing abnormality | error | OK; on: also Retry |
| 2585 | CX2585 | X-axis print coordinates out of range | error | OK; on: also Retry |
| 2586 | CY2586 | Y-axis print coordinates out of range | error | OK; on: also Retry |
| 2587 | CZ2587 | Z-axis print coordinates out of range | error | OK; on: also Retry |
| 2588 | CZ2588 | Z Offset Exceeds Limit | error | OK; on: also Retry |
| 2710 | CA2710 | Belt tension module abnormal | warning | OK |
| 2711 | CA2711 | Auto belt tension failure | warning | OK |
| 2712 | CA2712 | Belt tension module error, right side belt communication line may be connected improperly | warning | OK |
| 2713 | CA2713 | Belt tension module error, left side belt communication line may be connected improperly | warning | OK |
| 2714 | CA2714 | Belt tension module error, right side belt tension module not calibrated, please recalibrate the module | warning | OK |
| 2715 | CA2715 | Belt tension module error, left side belt tension module not calibrated, please recalibrate the module | warning | OK |
| 2716 | CA2716 | Belt tension module error, please troubleshoot and try recalibrating | warning | OK |
| 2717 | CA2717 | Belt tension module error, please troubleshoot and try recalibrating | warning | OK |
| 2718 | CA2718 | Belt tension timeout failure, please try retightening or restarting | warning | OK |
| 2719 | CA2719 | Belt tension timeout failure, please try retightening or restarting | warning | OK |
| 2720 | CA2720 | Abnormal belt tensioning module, right belt tensioning module calibration value abnormal, please recalibrate the module | warning | OK |
| 2721 | CA2721 | Abnormal belt tensioning module, left belt tensioning module calibration value abnormal, please recalibrate the module | warning | OK |
| 2761 | TE2761 | Unable to read nozzle leveling sensor data, the connection between the nozzle and the motherboard may be loose or disconnected. | error | OK |
| 2762 | TE2762 | The extruder leveling sensor may be damaged or the wiping module may have fallen off. Please check or try restarting | error | OK |
| 2766 | TE2766 | Failed to return to XY axes position, can't perform nozzle cleaning. | error | OK |
| 2768 | CZ2768 | Z-axis homing issue, may have an external disturbance | error | OK |
| 2781 | CM2781-<axis> | x: XY Motor: XY motor speed limit exceeded. The motor will be released. Please reduce the print speed or re-slice and print again z: Z Motor: Z motor speed limit exceeded. The motor will be released. Please reduce the print speed or re-slice and print again e: E Motor: Extruder speed limit exceeded. The motor will be released. Please reduce the print speed or re-slice and print again | error | OK |
| 2782 | CM2782-<axis> | x, e: <axis> step-servo hardware abnormal, please try again after resolving. z: <axis> step-servo hardware abnormal, print plate may fall. | error | OK |
| 2783 | CM2783-<axis> | x: Abnormal resistance in the <axis>-axis movement direction, motor released. Fix issue and restart. z: Abnormal resistance under the hotbed (<axis>), motor released. Fix issue and restart. e: Extruder extrusion anomaly, possible clog or blockage. motor released. | error | OK; e, on: also Retry |
| 2784 | CM2784-<axis> | x: Abnormal resistance in the <axis>-axis movement direction, motor released. Fix issue and restart. z: Abnormal resistance under the hotbed (<axis>), motor released. Fix issue and restart. e: Extruder extrusion anomaly, possible clog or blockage. motor released. | error | OK; e, on: also Retry |
| 2785 | CM2785-<axis> | x: Abnormal resistance in the <axis>-axis movement direction, motor released. Fix issue and restart. z: Abnormal resistance under the hotbed (<axis>), motor released. Fix issue and restart. e: Extruder extrusion anomaly, possible clog or blockage. motor released. | error | OK; e, on: also Retry |
| 2786 | CM2786-<axis> | x: XY Motor: XY motor speed limit exceeded. The motor will be released. Please reduce the print speed or re-slice and print again z: Z Motor: Z motor speed limit exceeded. The motor will be released. Please reduce the print speed or re-slice and print again e: E Motor: Extruder speed limit exceeded. The motor will be released. Please reduce the print speed or re-slice and print again | error | OK |
| 2787 | CM2787-<axis> | x, e: <axis> step-servo hardware abnormal, please try again after resolving. z: <axis> step-servo hardware abnormal, print plate may fall. | error | OK |
| 2788 | CM2788-<axis> | x, e: <axis> step-servo hardware abnormal, please try again after resolving. z: <axis> step-servo hardware abnormal, print plate may fall. | error | OK |
| 2789 | CM2789-<axis> | x: Abnormal resistance in the <axis>-axis movement direction, motor released. Fix issue and restart. z: Abnormal resistance under the hotbed (<axis>), motor released. Fix issue and restart. e: Extruder extrusion anomaly, possible clog or blockage. motor released. | error | OK; e, on: also Retry |
| 2790 | CM2790-<axis> | <axis> Motor: <axis> motor identification error detected. The motor wire may be connected improperly or the motor may be damaged | error | OK |
| 2791 | CM2791-<axis> | <axis> Motor: <axis> motor identification error detected. The motor wire may be connected improperly or the motor may be damaged | error | OK |
| 2792 | CM2792-<axis> | <axis> Motor: <axis> motor identification error detected. The motor wire may be connected improperly or the motor may be damaged | error | OK |
| 2793 | CM2793-<axis> | <axis> Motor: <axis> motor identification error detected. The motor wire may be connected improperly or the motor may be damaged | error | OK |
| 2794 | CM2794-<axis> | <axis> Motor: <axis> motor identification error detected. The motor wire may be connected improperly or the motor may be damaged | error | OK |
| 2797 | BM2797 | Extruder MCU temperature is too high, possibly due to high chamber temperature or delayed cooling of the extruder motherboard. | error | OK |
| 2798 | CM2798-<axis>,<axis> | <axis>, <axis> axis step-servo motor initialization error, motor communication line may be connected incorrectly | error | OK |
| 2799 | CM2799-<axis> | <axis> axis step-servo motor initialization error, motor communication line may be connected incorrectly | error | OK |
| 2800 | CM2800-<axis> | <axis> axis step-servo motor initialization error, motor communication line may be connected incorrectly | error | OK |
| 2801 | CM2801-<axis> | <axis> axis step-servo motor initialization error, motor communication line may be connected incorrectly | error | OK |
| 2802 | CM2802-<axis> | <axis> axis step-servo motor initialization error, motor communication line may be connected incorrectly | error | OK |
| 2831 | FS2831 | No.<box> communication issue, please try again after resolving | error | OK |
| 2832 | FR2832 | Retract issue, check for filament or spool jams. Click "Retry" after resolving. | error | OK, Retry |
| 2833 | FR2833 | Feed issue, check for filament or spool jams. Click "Retry" after resolving | error | OK, Retry |
| 2834 | FS2834 | CFS system error | warning | OK |
| 2835 | FR2835 | Feed issue,filament may be stuck from loader to CFS hub. Please resolve the issue and click the "Retry" button | error | OK, Retry |
| 2836 | FR2836 | Feed issue,filament may be blocked between the CFS hub and extruder filament detector. Please resolve the issue and click "Retry" button | error | OK, Retry |
| 2837 | FO2837 | Feed issue, filament may be jammed between the extruder sensor and the extruder gear. Please resolve the issue and click the "Retry" button | error | OK, Retry |
| 2838 | FO2838 | Feed issue , filament may be stuck between the CFS hub sensor and the gear. Please resolve the issue and click the "Retry" button | error | OK, Retry |
| 2839 | FR2839 | <slot> filament runs out, please refill | error | OK, Retry |
| 2840 | FS2840 | Command failed, current scenario does not support this command | warning | OK |
| 2841 | TC2841 | Cutter issue, cutter might be jammed, please try again after resolving | error | OK, Retry |
| 2843 | FS2843 | <slot> RFID cannot be read, please manually edit filament | warning | OK |
| 2844 | FB2844 | PTFE tube may have detached from the pneumatic fitting, please try again after resolving | error | OK, Retry |
| 2845 | FO2845 | Extruder may be clogged. Click "Retry" after resolving. | error | OK, Retry |
| 2846 | FB2846 | The filament buffer signal is abnormal,the buffer may be stuck or the filament may be tangle | error | OK, Retry |
| 2847 | FB2847 | Filament may tangled, please try again after resolving | error | OK, Retry |
| 2848 | FR2848 | <slot> filament may be broken in CFS | error | OK, Retry |
| 2849 | FR2849 | Retract issue, filament cannot be returned to CFS hub. Please resolve the issue and click the "Retry" button | error | OK, Retry |
| 2850 | FR2850 | Retract issue, other filaments may be inserted into the CFS hub. Remove properly and click the "Retry" button | error | OK, Retry |
| 2851 | FR2851 | Retract issue, Filament Buffer failure. Please resolve and click "Retry" button | error | OK, Retry |
| 2852 | TR2852 | Filament detector triggered abnormally, filament may have broken inside the extruder or inserted into a spool holder filament. | warning | OK |
| 2853 | FH2853 | CFS temperature and humidity sensor abnormal | warning | OK |
| 2854 | TC2854 | Filament detected in the extruder, affecting the cutter calibration. Please unload the filament and try again | error | OK |
| 2855 | TC2855 | Cutter calibrat failed. Please try again after resolving | error | OK |
| 2856 | TC2856 | Cutter issue, the cutter may be jammed or missing. Click "Retry" after resolving | error | OK, Retry |
| 2857 | FM2857 | CFS feeding motor overload, maybe excessive load or unload resistance or the filament tangled or stuck | error | OK, Retry |
| 2858 | FS2858 | CFS EEPROM abnormal. | warning | OK |
| 2859 | FO2859 | CFS filament odometry abnormal | warning | OK |
| 2860 | FB2860 | CFS filament buffer abnormal | warning | OK |
| 2861 | FS2861 | CFS left RFID board abnormal | warning | OK |
| 2862 | FS2862 | CFS right RFID board abnormal | warning | OK |
| 2863 | TR2863 | Retract issue, extruder filament sensor anomaly triggered, filament may have broken inside the extruder | error | OK; on: also Retry |
| 2864 | FB2864 | Feed issue, filament buffer failure. Please resolve and click "Retry" button. | error | OK, Retry |
| 2865 | FR2865 | Feed issue, filament failed to exit extruder. Please resolve and click "Retry" button. | error | OK, Retry |
| 2866 | TC2866 | Cutter not detected. | error | OK |
| 2870 | FT2870 | Abnormal heating in the R Chamber. Active Drying stopped! Please check the device and retry. | error | OK |
| 2871 | FT2871 | Heating temperature above the maximum in the R Chamber. Active Drying stopped! Please check the device and retry. | error | OK |
| 2872 | FP2872 | R Chamber fan fault. Active Drying stopped! Please check the device and retry. | error | OK |
| 2873 | FT2873 | Temperature sensor fault in the R Chamber. Active Drying stopped! Please check the device and retry. | error | OK |
| 2874 | FF2874 | R Chamber fan fault. Active Drying is stopped! Please check the device and retry. | error | OK |
| 2875 | FV2875 | Independent drying power disconnected. Please check the power status and retry. | error | OK |
| 3000 | XS3000 | System error, try restarting | error | OK; on: also Retry |
| 3001 | XS3001 | System error, try restarting | error | OK; on: also Retry |
| 3002 | XS3002 | System error, try restarting | error | OK; on: also Retry |
