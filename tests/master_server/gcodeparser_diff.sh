#!/bin/bash
# Replay of what master-server reads out of a gcode file: builds gcodeparser_diff.so with stock's compiler line, writes
# one short file per slicer and some odd ones, runs stock master-server under qemu-arm-static with it preloaded (main
# never runs), exit 0 only when every case matches. --mutant NAME breaks one line of our copy, --mutants each in turn,
# four at a time: every run must then fail. Usage: tests/master_server/gcodeparser_diff.sh OUT_DIR [--mutant NAME | --mutants]
set -euo pipefail
cd "$(dirname "$0")/../.."
G=Control/GcodeParser M=Control/GcodEmetadata.c
SOURCES=($G/GcodeParser.c $G/CrealityParser.c $G/PrusaParser.c $G/CuraParser.c $G/SimplifyParser.c $M utils/base64.c)
# name <tab> file <tab> sed command; each changes one line.
MUTANTS="$(cat <<LIST
name	$G/GcodeParser.c	s/strstr(line, "enerated")/strstr(line, "Generated")/
line	$G/GcodeParser.c	s/gcodeParsers\[i\]->name = gcodeParsers\[i\]->match(line);/(void)gcodeParsers[i]->match(line);/
grep	$G/GcodeParser.c	s/if (strlen(out) == 0)/if (strlen(out) != 0)/
slicer-creality	$G/CrealityParser.c	s/"Creality_Cloud", "Creality"/"Creality_Cloud", "Crealitz"/
slicer-prusa	$G/PrusaParser.c	s/"PrusaSlicer", /"PrusaSlizer", /
slicer-orca	$G/PrusaParser.c	s/"OrcaSlicer", /"OrkaSlicer", /
slicer-bambu	$G/PrusaParser.c	s/"BambuStudio", /"BambuStudjo", /
slicer-cura	$G/CuraParser.c	s/"Cura_SteamEngine"/"Cura-SteamEngine"/
slicer-simplify	$G/SimplifyParser.c	s/"Simplify"/"Simplefy"/
time-creality	$G/CrealityParser.c	/"TIME:"/,/return 1;/s/numbers\[0\]/numbers[1]/
time-days	$G/CrealityParser.c	/"total estimated time:"/,/return 1;/s/numbers\[0\] \* 24/numbers[0] * 23/
time-prusa	$G/PrusaParser.c	s/numbers\[0\] \* 24 /numbers[0] * 25 /
time-simplify	$G/SimplifyParser.c	s/(numbers\[0\] \* 60 + numbers\[1\]) \* 60;/(numbers[0] * 60 + numbers[1]) * 61;/
length-creality	$G/CrealityParser.c	s/atof(text) \* 1000.0 + 0.5/atof(text) * 100.0 + 0.5/
length-list	$G/CrealityParser.c	s/if (filaments >= 16) {/if (filaments >= 15) {/
length-end	$G/CrealityParser.c	s/\*next = -1.0;/*next = -2.0;/
length-prusa	$G/PrusaParser.c	s/sum += length;/sum = length;/
length-simplify	$G/SimplifyParser.c	/"Filament length:"/,/^}/s/matches\[1\]/matches[0]/
layer-creality	$G/CrealityParser.c	/"Layer height:"/,/^    }/s/\*mm = atof(text);/*mm = atof(text) + 1;/
layer-prusa	$G/PrusaParser.c	/"; layer_height"/,/^}/s/\*mm = atof(text);/*mm = atof(text) + 1;/
layer-simplify	$G/SimplifyParser.c	/"layerHeight"/,/^}/s/\*mm = atof(text);/*mm = atof(text) + 1;/
box-min	$G/CrealityParser.c	/^int CrealityMinX/,/^}/s/ReadNumberBehind(line, "; MINX = "/ReadNumberBehind(line, "MINX "/
box-max	$G/CrealityParser.c	/^int CrealityMaxZ/,/^}/s/ReadNumberBehind(line, "; MAXZ = "/ReadNumberBehind(line, "MAXZ "/
material-creality	$G/CrealityParser.c	s/strstr(line, "filament_type = ") + 16/strstr(line, "filament_type = ") + 15/
material-prusa	$G/PrusaParser.c	s/strstr(line, "filament_type = ") + 16/strstr(line, "filament_type = ") + 15/
material-simplify	$G/SimplifyParser.c	s/strstr(line, "printMaterial,") + 14/strstr(line, "printMaterial,") + 13/
colours-creality	$G/CrealityParser.c	s/strstr(line, "default_filament_colour = ") + 26/strstr(line, "default_filament_colour = ") + 25/
colours-prusa	$G/PrusaParser.c	s/strstr(line, "filament_colour = ") + 18/strstr(line, "filament_colour = ") + 17/
colours-simplify	$G/SimplifyParser.c	s/strstr(line, "filament_colour = ") + 18/strstr(line, "filament_colour = ") + 17/
ids	$G/CrealityParser.c	s/strstr(line, "filament_ids = ") + 15/strstr(line, "filament_ids = ") + 14/
weights	$G/CrealityParser.c	s/strstr(line, "; filament used \[g\] = ") + 22/strstr(line, "; filament used [g] = ") + 21/
limits	$G/CrealityParser.c	s/memcpy(extruderText, text + matches\[3\].start/memcpy(extruderText, text + matches[1].start/
model	$G/CrealityParser.c	s/strstr(line, "printer_model = ") + 16/strstr(line, "printer_model = ") + 15/
nozzle	$G/CrealityParser.c	s/strstr(line, "nozzle_diameter = ") + 18/strstr(line, "nozzle_diameter = ") + 20/
height	$G/CrealityParser.c	s/strstr(line, "max_z_height: ") + 14/strstr(line, "max_z_height: ") + 15/
software	$G/CrealityParser.c	s/strstr(text, " V")/strstr(text, "V")/
line-end	$G/CrealityParser.c	/^void GcodeCutLineEnd/,/^}/s/strstr(text, "\\\\r\\\\n")/strstr(text, "\\\\n\\\\r")/
small-creality	$G/CrealityParser.c	s/thumbnail begin 96x96/thumbnail begin 97x97/
large-creality	$G/CrealityParser.c	s/png begin 300\*300/png begin 301*301/
end-creality	$G/CrealityParser.c	s/strstr(line, "png end")/strstr(line, "png fin")/
small-prusa	$G/PrusaParser.c	s/if (width < 300) {/if (width < 30) {/
large-prusa	$G/PrusaParser.c	s/if (width >= 300) {/if (width >= 500) {/
end-prusa	$G/PrusaParser.c	s/strstr(line, "thumbnail end")/strstr(line, "thumbnail fin")/
task	$M	s/text += strlen("creality_task_id");/text += strlen("creality_task");/
opacity	$M	s/length == 9 \&\& colour\[0\]/length == 8 \&\& colour[0]/
tail	$M	s/if (left > TAIL_SIZE) {/if (left > TAIL_SIZE * 4) {/
start-byte	$M	s/\*start = matches\[0\].start;/*start = matches[0].end;/
end-byte	$M	s/int byte = size - matches\[0\].start;/int byte = size - matches[0].end;/
temps	$M	s/job->bedTemp = temps\[1\];/job->bedTemp = temps[2];/
chamber	$M	s/temp > job->chamberTemp ? temp/temp < job->chamberTemp ? temp/
block-small	$M	/^int GcodEmetadataReadFile/,/^int GcodEmetadataSaveImage/s/encodedLength % 4;/encodedLength % 8;/
block-large	$M	/^int GcodEmetadataSaveImage/,/^static int Validate/s/encodedLength % 4;/encodedLength % 8;/
pixels	$M	s/number \* 100 + 0.5/number * 100/
no-small	$M	s/"_small.png"/"_tiny.png"/
no-large	$M	s/if (target == 1) {/if (target == 0) {/
fits-software	$M	s/job->fileCheckResult = 1;/job->fileCheckResult = 2;/
fits-model	$M	s/strcasecmp(printerModel, "Creality K2 Plus") == 0/strcmp(printerModel, "Creality K2") == 0/
fits-nozzle	$M	s/fabs(fileNozzle - deviceNozzle) <= 0.001/fabs(fileNozzle - deviceNozzle) <= 0.5/
fits-height	$M	s/if (fileHeight <= deviceHeight) {/if (fileHeight < deviceHeight) {/
fits-bed	$M	s/if (fileBedTemp <= deviceBedTemp) {/if (fileBedTemp < deviceBedTemp) {/
fits-extruder	$M	s/if (fileExtruderTemp <= deviceExtruderTemp) {/if (fileExtruderTemp < deviceExtruderTemp) {/
base64-second	utils/base64.c	s/second >> 4/second >> 5/
base64-end	utils/base64.c	/bits\[2\] > 63/s/> 63/> 64/
LIST
)"
usage() { echo "usage: $0 OUT_DIR [--mutant NAME | --mutants]; names: $(cut -f1 <<< "$MUTANTS" | tr '\n' ' ')" >&2; exit 2; }
[ $# -ge 1 ] || usage
if [ "${2:-}" = --mutants ]; then
  # 1: the traces differ, which is what a mutant is for
  cut -f1 <<< "$MUTANTS" | xargs -P 4 -I{} bash -c 'rc=0; "$1" "$2/{}" --mutant {} > /dev/null || rc=$?
    if [ "$rc" = 1 ]; then echo "killed {}"; else echo "SURVIVED {} (rc $rc)"; fi' _ "$0" "$1" | sort > "$1.mutants"
  cat "$1.mutants"
  ! grep -q SURVIVED "$1.mutants"
  exit
fi
mkdir -p "$1/src/GcodeParser" "$1/corpus/unpacked" "$1/pictures"
OUT=$(realpath "$1")
. tests/harness/rootfs.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
[ -f "$HEADERS/json-c/json.h" ] || { echo "no headers in $HEADERS: run tests/master_server/headers.sh" >&2; exit 2; }
cp "${SOURCES[@]/#/programs/master_server/}" programs/master_server/include/*.h tests/master_server/gcodeparser_diff.c "$OUT/src/"
cp programs/master_server/Control/GcodeParser/GcodeParser.h "$OUT/src/"
cp programs/master_server/Control/GcodeParser/GcodeParser.h "$OUT/src/GcodeParser/"
if [ "${2:-}" = --mutant ]; then
  IFS=$'\t' read -r _ file edit < <(awk -F'\t' -v n="${3:-}" '$1 == n' <<< "$MUTANTS") || usage
  sed -i "$edit" "$OUT/src/$(basename "$file")"
  [ "$(diff "programs/master_server/$file" "$OUT/src/$(basename "$file")" | grep -c '^>')" = 1 ] || { echo "mutant $3 not applied to one line" >&2; exit 3; }
elif [ $# -gt 1 ]; then
  usage
fi
# What these files call elsewhere is stock's own.
mapfile -t STOCK < <(awk -F'\t' '$1 == "extern" && $3 ~ /^(SaveFile|ShareState|GcodeManager|FileManager|SystemCmd)/ {print "-Wl,--defsym=" $3 "=" $2}' \
  tests/master_server/parity/{GcodEmetadata,GcodeParser,CrealityParser,PrusaParser,SimplifyParser}/parity.tsv | sort -u)
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -v "$HEADERS":/headers:ro -w /w/src \
  localhost/k2-chelper-buster sh -ec '
flags="-fPIC -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror -I . -I /headers"
gcc-8 -c -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 $flags -o base64.o base64.c
gcc-8 -shared -O0 $flags -Wno-unused-result -o /w/gcodeparser_diff.so gcodeparser_diff.c GcodeParser.c CrealityParser.c PrusaParser.c \
  CuraParser.c SimplifyParser.c GcodEmetadata.c base64.o -ldl "$@"' _ "${STOCK[@]}" || exit 4
c=$OUT/corpus
# picture BYTES: a picture's text as slicers write it, in comment lines of 78 letters
picture() { head -c "$1" < <(seq 1 "$1") | base64 -w 78 | sed 's/^/; /'; }
{
  printf '; HEADER_BLOCK_START\n; generated by Creality_Print V5.1.7.10514\n; creality_task_id = 4711abc\n'
  printf '; total layer number: 50\n; HEADER_BLOCK_END\n'
  printf '; MINX = 10.5\n; MINY = 20.25\n; MINZ = 0.2\n; MAXX = 110.75\n; MAXY = 95\n; MAXZ = 48.6\n'
  printf '; png begin 96*96 5000 1 2 3 4\n'; picture 5000; printf '; png end\n'
  printf '; png begin 300*300 4000 12.5 88.25 48.6 0.207\n'; picture 4000; printf '; png end\n'
  printf 'START_PRINT EXTRUDER_TEMP=220 BED_TEMP=60\nM141 S45.5\nM191 S35\nG28\nG1 X10 Y10 F6000\nG1 X20 E1\n'
  printf '; filament used [mm] = 1234.56, 78.9, 0.00\n; filament used [g] = 3.68, 0.24, 0.00\n'
  printf '; estimated printing time (normal mode) = 2h 3m 4s\n; layer_height = 0.24\n; default_filament_colour = #FF0000FF;#00FF00;#0000FF80\n; filament_ids = 01001;01002;01003\n'
  printf '; filament_type = PLA;PETG;PLA\n; max_print_temp = 120,350\n; nozzle_diameter = 0.4,0.4\n'
  printf '; printable_height = 350\n; printer_model = Creality K2 Plus\nM84\n'
} > "$c/creality.gcode"
{
  printf ';FLAVOR:Marlin\r\n;TIME:3661\r\n;Filament used: 1.234m, 0.5m\r\n;Layer height: 0.16\r\n;Generated by Creality_Cloud\r\n'
  printf ';Material Type:PLA\r\n;Material Name:Hyper PLA\r\n; printer_model = Creality K2\r\n; max_z_height: 200.50\r\n'
  printf '; max_print_temp = 90.5,280.5\r\n; nozzle_diameter = 0.6\r\n; default_filament_colour = #ABCDEF\r\n'
  printf '; thumbnail begin 96x96 900\r\n'; picture 700 | sed 's/$/\r/'; printf '; thumbnail end\r\n'
  printf '; thumbnail begin 300x300 5000 1 2\r\n'; picture 5001 | sed 's/$/\r/'; printf '; thumbnail end\r\n'
  printf 'M191 S50\r\nG28\r\nG0 X1 Y1\r\nG1 X2 E1\r\n;TIME:9999\r\nM104 S0\r\n'
} > "$c/creality_cloud.gcode"
# a time before the first move ends the reading there; stock takes the decimals of 220.5 for the bed's temperature
printf '; generated by Creality_Print V5.1.7\n; total estimated time: 1d 2h 3m 4s\nSTART_PRINT EXTRUDER_TEMP=220.5 BED_TEMP=60\nG1 X1 Y1\n; layer_height = 0.2\n' \
  > "$c/creality_days.gcode"
printf '; generated by Creality_Print V5.1.7\n; model printing time: 1h 2m 3s; total estimated time: 1h 8m 9s\nG1 X1 Y1\n; layer_height = 0.2\n' \
  > "$c/creality_two_times.gcode"
# the comments lie behind more than TAIL_SIZE of moves, and there are more filaments than a record holds
{
  printf '; generated by Creality_Print V6.0.0\nG28\nG1 X5 Y5\n; layer_height = 9.9\n'
  seq -f 'G1 X%g Y10.25 Z0.2 E0.04 ; a move to fill the file' 1 24000
  printf '; filament used [mm] = %s\n' "$(seq -s ', ' 1.5 1 18.5)"
  printf '; estimated printing time (normal mode) = 2h 3m 4s\n; layer_height = 0.12\n; printer_model = Creality K2 Pro\nM107\nM84\n'
} > "$c/creality_long.gcode"
# asks for all that the K2 Plus of the replay can do, and no more
printf '; generated by Creality_Print V5.1.7\n; printer_model = Creality K2 Plus\n; nozzle_diameter = 0.4\n; printable_height = 350\n; max_print_temp = 120.0,350.0\nG28\nG1 X1 Y1\nM84\n' \
  > "$c/creality_limits.gcode"
orca() { # orca NAME: the comments PrusaSlicer and its relatives share
  printf '; generated by %s on 2026-05-01 at 10:00:00\n' "$1"
  printf '; thumbnail begin 48x48 600\n'; picture 600; printf '; thumbnail end\n'
  printf '; thumbnail begin 300x300 7000\n'; picture 7000; printf '; thumbnail end\n'
  printf 'M140 S60\nSTART_PRINT EXTRUDER_TEMP=215 BED_TEMP=55.5\nG28\nG1 X1 Y2 F600\nG1 X3 E0.5\n'
  printf '; filament used [mm] = 100.5, 200.25, 300.125\n; filament used [g] = 0.3, 0.6, 0.9\n'
  printf '; estimated printing time (normal mode) = 1d 2h 3m 4s\n; default_filament_colour = ""\n'
  printf '; filament_colour = #112233;#445566FF\n; filament_type = PETG;ABS\n; layer_height = 0.2\n'
  printf '; max_layer_height = 0.28\n; nozzle_diameter = 0.4\n; printable_height = 250\n; printer_model = %s\nM84\n' "$2"
}
orca 'PrusaSlicer 2.6.0+linux-x64-GTK3' 'MK4' > "$c/prusaslicer.gcode"
{ printf 'G28\n'; orca 'OrcaSlicer 2.1.1' 'Creality K2 Plus'; } > "$c/orcaslicer.gcode"
orca 'BambuStudio 01.08.00.62' 'Bambu Lab X1' | sed 's/1d 2h 3m 4s/45s/' > "$c/bambustudio.gcode"
{
  printf ';FLAVOR:Marlin\n;TIME:754\n;Filament used: 0.7534m\n;Layer height: 0.2\n;MINX:1\n;Generated with Cura_SteamEngine 5.4.0\n'
  printf 'M190 S60\nG28\nG0 X10 Y10\nG1 X20 E1\n;End of Gcode\n'
} > "$c/cura.gcode"
{
  printf '; G-Code generated by Simplify3D(R) Version 4.1.2\n;   layerHeight,0.3\n;   printMaterial,ABS\n; filament_colour = #123456\n'
  printf 'G28\nG1 X10 Y10\nG1 X12 E1\n; Build Summary\n;   Build time: 1 hours 23 minutes\n;   Filament length: 4567.8 mm (4.57 m)\nM84\n'
} > "$c/simplify3d.gcode"
# a file out of a 3MF without pictures of its own: the ones beside it stand in
printf '; generated by Creality_Print V5.1.7\nG28\nG1 X1 Y1\nM84\n' > "$c/unpacked/plate_1.gcode"
touch "$c/unpacked/.3mf_dir" "$c/unpacked/plate_1.png" "$c/unpacked/plate_1_small.png"
long=$(printf 'x%.0s' $(seq 1 3000))
printf 'G28\nG1 X10\n' > "$c/no_header.gcode"
printf 'G28\n; printed with OrcaSlicer\n' > "$c/no_header_last_line_orca.gcode"
: > "$c/empty.gcode"
printf '; generated by Pru' > "$c/truncated_header.gcode"
printf 'G28\n; generated by OrcaSlicer' > "$c/header_without_newline.gcode"
printf '%sgenerated by PrusaSlicer\nG28\n' "${long:0:2040}" > "$c/long_marker_across_2047.gcode"
printf '%s generated by OrcaSlicer\nG28\n' "$long" > "$c/long_marker_after_2047.gcode"
printf '%sgenerated by OrcaSlicer\nG28\n' "${long:0:2030}" > "$c/long_name_across_2047.gcode"
printf '; generated by OrcaSlicer 2.6.0-dev on 2026-05-01 at 10:00:00\nG28\n; machine_start_gcode = ; HEADER_BLOCK_START\\n; generated by Creality_Print\n' \
  > "$c/orca_config_quoting_creality.gcode"
{ ls "$c"/*.gcode "$c"/unpacked/*.gcode; echo "$c/missing.gcode"; } > "$OUT/list"
echo "b54803954b106ccf8aa0ced0b6fbee8b995bd7d0da07b64f4a145d9569f3c36e  $ROOTFS/usr/bin/master-server" |
  sha256sum -c --quiet - || { echo "$ROOTFS/usr/bin/master-server is not stock's 1.1.8.0" >&2; exit 3; }
rc=0
systemd-run --user --scope --quiet --expand-environment=no -p MemoryMax=2G -p MemorySwapMax=0 -- \
  timeout 120 qemu-arm-static -L "$ROOTFS" -E LD_PRELOAD="$OUT/gcodeparser_diff.so" -E K2_GP_LIST="$OUT/list" -E K2_GP_OUT="$OUT" \
  "$ROOTFS/usr/bin/master-server" > "$OUT/result.txt" 2> "$OUT/stderr.txt" || rc=$?
grep -E '^(TOTAL|ERROR) ' "$OUT/result.txt" || { echo "no TOTAL line (rc $rc)"; exit 5; }
[ "$rc" = 0 ] && grep -qx "TOTAL $((6 * $(wc -l < "$OUT/list"))) MISMATCH 0" "$OUT/result.txt"
