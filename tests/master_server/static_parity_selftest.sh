#!/bin/bash
# Selftest of tests/master_server/static_parity.py on SaveFile.c's table: the tree passes (exit 0), a bad table,
# stock line or invocation is refused (exit 2, with its reason), each mutant (one engine rule each) exits 1, and a
# local static pairs by name (renumbered, in two functions), is caught renamed and refused when one function has two
# of a name. A bss row is refused with two objects that have a .bss; on FileManager's table it passes, and fails once
# removed or moved. One word before gcode_point.c's code passes, with a changed constant it does not. DiskInfo.c passes
# with its own functions in another order, and fails when one of their addresses is another's. PrintControl.c passes,
# and fails when a variable of its .bss lies elsewhere. The two copies of a virtual destructor, one name in c++filt, are
# told apart: flow_detector.cpp passes, and fails with their rows swapped. FileSystem.cpp is built -Os and shares
# std::function's code with -O0 objects, whose copy the linker kept: it passes by the second build, not without it, and a
# wrong own function fails. base64.c is in the program Monitor too: its table there passes, and what the source has for
# Monitor alone fails there and not in master-server.
# ui_screen_PrintHome.c passes, and fails with two addresses of a local array swapped. printinfo.cpp passes though the
# linker kept another file's copy of a header's function, and fails with another line number in its log text.
# MaterialManager.cpp passes with its tables of virtual functions followed. A changed function that only such a table reaches
# is missed without the follow line and found with it, and so is a slot whose function the table names differently.
# webrtc_video.cpp passes, and fails with a number or the address of a local record changed.
# localSocket.cpp, position-independent, passes, and fails with another text, two variables swapped, another library's function and
# another callback.
# Usage: tests/master_server/static_parity_selftest.sh SCRATCH
set -euo pipefail
cd "$(dirname "$0")/../.."
[ $# -eq 1 ] || { echo "usage: $0 SCRATCH" >&2; exit 2; }
S=$(realpath -m "$1")
T=$S/tree
mkdir -p "$T/klipper/toolchain" "$T/programs" "$T/tests"
cp -r klipper/toolchain/chelper "$T/klipper/toolchain/"
cp -r tests/master_server tests/harness "$T/tests/"
cp -r programs/master_server "$T/programs/"
cp -r tests/master_server/parity/MaterialDetect "$T/tests/master_server/parity/"
src=$T/programs/master_server/Control/MaterialDetect.c
cp "$src" "$S/pristine.c"
table=$T/tests/master_server/parity/MaterialDetect/parity.tsv
run() {
  local limit=$1 name=$2
  shift 2
  rc=0
  timeout "$limit" python3 -I "$T/tests/master_server/static_parity.py" "$@" > "$S/$name.log" 2>&1 || rc=$?
}
run 900 base "$table"
[ $rc -eq 0 ] || { echo "base: FAIL (rc $rc), the tree itself does not pass"; cat "$S/base.log"; exit 1; }
echo "base: pass ($(tail -1 "$S/base.log"))"
failed=0
refuse() {
  local name=$1 reason=$2
  shift 2
  run 30 "$name" "$@"
  if [ $rc -eq 2 ] && grep -qE -- "$reason" "$S/$name.log"; then
    echo "$name: refused ($(head -1 "$S/$name.log"))"
  else
    echo "$name: rc $rc, not 2 with '$reason'"
    failed=1
  fi
}
stock=$(grep -m1 -P '^stock\t' "$table")
bin=$(cut -f2 <<< "$stock")
sum=$(cut -f3 <<< "$stock")
fixture() { printf '%s\n' "${@:2}" > "$S/$1.tsv"; }
fixture backwards "$stock" $'func\t0x19b9a0\t0x19b77c\tf()'
fixture not_hex "$stock" $'func\t0x1g\t0x20\tf()'
fixture negative "$stock" $'extern\t-0x10\tf()'
fixture keyword "$stock" $'sauce\tmaster_server/Control/MaterialDetect.c'
fixture outside "$stock" $'func\t0x10\t0x20\tf()'
fixture bss_bare "$stock" 'bss'
fixture bss_not_hex "$stock" $'bss\t0x1g'
fixture follow_other "$stock" $'follow\tall'
fixture two_follow "$stock" $'follow\tvtables' $'follow\tvtables'
fixture two_bss "$stock" $'bss\t0x458920' $'bss\t0x458920'
mkfifo "$S/fifo.tsv"
grep -vP '^stock\t' "$table" > "$S/no_stock.tsv"
fixture two_stock "$stock" "$stock"
fixture stock_outside $'stock\t../x\t'"$sum"
fixture stock_absolute $'stock\t/etc/hostname\t'"$sum"
fixture stock_missing $'stock\tusr/bin/no_such\t'"$sum"
mkdir "$S/fiforoot" && mkfifo "$S/fiforoot/stock.fifo"
fixture stock_fifo $'stock\tstock.fifo\t'"$sum"
fixture stock_sum $'stock\t'"$bin"$'\t'"$(tr 0-9a-f 1-9a-f0 <<< "$sum")"
fixture stock_short_sum $'stock\t'"$bin"$'\t'"${sum:1}"
refuse missing_table 'not a regular file' "$S/no_such.tsv"
for c in 'backwards:bad line' 'not_hex:bad line' 'negative:bad line' 'keyword:bad line' \
  'bss_bare:bad line' 'bss_not_hex:bad line' 'two_bss:a second bss line' 'follow_other:bad line' 'two_follow:bad line' \
  'outside:is not inside one stock section' 'fifo:not a regular file' 'no_stock:no stock line' \
  'two_stock:a second stock line' 'stock_outside:not a path inside the root filesystem' \
  'stock_absolute:not a path inside the root filesystem' 'stock_missing:not a regular file' \
  'stock_sum:sha256 [0-9a-f]{64}, the table names' 'stock_short_sum:bad line'; do
  refuse "${c%%:*}" "${c#*:}" "$S/${c%%:*}.tsv"
done
K2_ROOTFS=$S/fiforoot refuse stock_fifo 'not a regular file' "$S/stock_fifo.tsv"
refuse unknown_diff 'no func line of that name' "$table" --diff 'no_such()'
refuse usage 'usage: python3' "$table" --dif 'no_such()'
fixture bss_two_objects "$stock" $'source\tprograms/master_server/Control/GcodeCmdResAnl.c' \
  $'source\tprograms/master_server/Base/ShareState/ShareState.c' "$(grep -m1 -P '^func\t' "$table")" $'bss\t0x458920'
run 900 bss_two_objects "$S/bss_two_objects.tsv"
if [ $rc -eq 2 ] && grep -q 'a bss line, but 2 objects have a .bss' "$S/bss_two_objects.log"; then
  echo "bss_two_objects: refused ($(head -1 "$S/bss_two_objects.log"))"
else
  echo "bss_two_objects: rc $rc, not 2 with its reason"
  failed=1
fi
# FileManager's bss row on stock's own words: kept; removed, which FileManagerInit's section anchor (.bss + 0xbfd0)
# shows; moved, which its first named variable shows.
cp -r tests/master_server/parity/FileManager "$T/tests/master_server/parity/"
fm=$T/tests/master_server/parity/FileManager/parity.tsv
grep -vP '^bss\t' "$fm" > "$S/fm_no_bss.tsv"
sed 's/^bss\t0x458920$/bss\t0x458a20/' "$fm" > "$S/fm_bss_moved.tsv"
for c in "fm_bss 0 - $fm" "fm_no_bss 1 0x12dc $S/fm_no_bss.tsv" "fm_bss_moved 1 0x1008 $S/fm_bss_moved.tsv"; do
  read -r name want at file <<< "$c"
  run 900 "$name" "$file"
  if [ "$rc" != "$want" ]; then
    echo "$name: rc $rc, want $want"
    failed=1
  elif [ "$want" = 1 ] && ! grep -q "^0x1a2f5c FileManagerInit: DIFFERS at +$at:" "$S/$name.log"; then
    echo "$name: rc 1, but not at FileManagerInit +$at"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done
# gcode_point.c has 8-byte constants: one word before its code moves their filler words, which the second build answers;
# a changed constant is still caught.
cp -r tests/master_server/parity/gcode_point "$T/tests/master_server/parity/"
gp=$T/programs/master_server/Base/PluginGcode/gcode_point.c
cp "$gp" "$S/pristine_gp.c"
for c in 'half_word:0:s|^#include "gcode_point.h"$|&\n__asm__(".word 0");|' \
  'half_word_mutant:1:s|^#include "gcode_point.h"$|&\n__asm__(".word 0");|;s|0\.0001) {|0.0002) {|'; do
  name=${c%%:*} rest=${c#*:}
  sed -e "${rest#*:}" "$S/pristine_gp.c" > "$gp"
  run 900 "$name" "$T/tests/master_server/parity/gcode_point/parity.tsv"
  if cmp -s "$S/pristine_gp.c" "$gp" || [ "$rc" != "${rest%%:*}" ]; then
    echo "$name: rc $rc, want ${rest%%:*}, or not applied"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done
cp "$S/pristine_gp.c" "$gp"
cp -r tests/master_server/parity/flow_detector "$T/tests/master_server/parity/"
fd=$T/tests/master_server/parity/flow_detector/parity.tsv
sed -E 's/(~FlowDetector\(\)) \[deleting\]$/\1/; t; s/~FlowDetector\(\)$/& [deleting]/' "$fd" > "$S/fd_swapped.tsv"
for c in "destructors 0 $fd" "destructors_swapped 1 $S/fd_swapped.tsv"; do
  read -r name want file <<< "$c"
  run 900 "$name" "$file"
  if [ "$rc" != "$want" ] || { [ "$want" = 1 ] && [ "$(grep -cE '~FlowDetector\(\)( \[deleting\])?: DIFFERS' "$S/$name.log")" != 2 ]; }; then
    echo "$name: rc $rc, want $want with both destructors differing or none"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done
# DiskInfo.c is built -Os: the address of one of its own functions is compared by name, wherever gcc has put it.
# PrintControl.c is built -O0, where variables lie as they are declared: its bss row holds each one to stock's place.
while IFS=$'\t' read -r -u 3 name file want at edit; do
  mkdir -p "$T/tests/master_server/parity/${file##*/}"
  cp "tests/master_server/parity/${file##*/}/parity.tsv" "$T/tests/master_server/parity/${file##*/}/"
  sed -e "$edit" "programs/master_server/$file.c" > "$T/programs/master_server/$file.c"
  run 900 "$name" "$T/tests/master_server/parity/${file##*/}/parity.tsv"
  cp "programs/master_server/$file.c" "$T/programs/master_server/$file.c"
  if [ "$rc" != "$want" ] || { [ "$rc" = 1 ] && ! grep -q "$at: DIFFERS" "$S/$name.log"; }; then
    echo "$name: rc $rc, want $want (at $at)"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
own_function	ConfigFile/DiskInfo	0	-	
own_function_mutant	ConfigFile/DiskInfo	1	DiskInfoGetSortedFolder	s|= CompareSizeDown;$|= CompareSizeSwap;|; s|= CompareSizeUp;$|= CompareSizeDown;|; s|= CompareSizeSwap;$|= CompareSizeUp;|
variable_order	Control/PrintControl	0	-	
variable_order_mutant	Control/PrintControl	1	SerialSendNext	/^static pthread_mutex_t serialSendMutex;$/d; s|^static struct ring_link sendGcodeList;$|static pthread_mutex_t serialSendMutex;\n&|
CASES
# FileSystem.cpp: the second build has to be the unoptimised one, and must not hide the file's own functions.
mkdir -p "$T/tests/master_server/parity/FileSystem"
cp tests/master_server/parity/FileSystem/parity.tsv "$T/tests/master_server/parity/FileSystem/"
while IFS=$'\t' read -r -u 3 name file want at edit; do
  sed -e "$edit" "$file" > "$T/$file"
  run 900 "$name" "$T/tests/master_server/parity/FileSystem/parity.tsv"
  cp "$file" "$T/$file"
  if [ "$rc" != "$want" ] || { [ "$rc" = 1 ] && ! grep -qF "$at" "$S/$name.log"; }; then
    echo "$name: rc $rc, want $want (at $at)"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
kept_copy	programs/master_server/utils/FileSystem.cpp	0	-	
kept_copy_optimised	tests/master_server/build.sh	1	::~_Function_base(): DIFFERS	s/ || opt=-O0$/ || opt="$opt"/
kept_copy_mutant	programs/master_server/utils/FileSystem.cpp	1	RemoveFileAdapter(char const*): DIFFERS	s/return RemoveFile(path, true);/return RemoveFile(path, false);/
CASES
# What a local array of addresses starts with is a constant without a name: each address in it is compared.
mkdir -p "$T/tests/harness"
cp -r programs/display_server "$T/programs/"
cp tests/harness/rootfs.sh "$T/tests/harness/"
cp -r tests/display_server "$T/tests/"
cp -r tests/display_server/parity/ui_screen_PrintHome "$T/tests/display_server/parity/"
home=programs/display_server/k1_horizontal_ui/ui_screen_PrintHome.c
while IFS=$'\t' read -r -u 3 name want edit; do
  sed -e "$edit" "$home" > "$T/$home"
  [ -z "$edit" ] || ! cmp -s "$home" "$T/$home" || { echo "$name: edit not applied"; failed=1; }
  run 900 "$name" "$T/tests/display_server/parity/ui_screen_PrintHome/parity.tsv"
  if [ "$rc" != "$want" ] || { [ "$rc" = 1 ] && ! grep -q '^0x180ab4 AskStop: DIFFERS' "$S/$name.log"; }; then
    echo "$name: rc $rc, want $want"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
address_array	0	
address_array_mutant	1	s|{StopDeclined, StopConfirmed}|{StopConfirmed, StopDeclined}|
CASES
# The first values of a local record are a constant without a name, too, and may start with numbers: those are compared, and the address behind.
cp -r programs/camera programs/services "$T/programs/"
mkdir -p "$T/tests/camera/parity"
cp -r tests/camera/parity/webrtc "$T/tests/camera/parity/"
video=programs/camera/webrtc/webrtc_video.cpp
while IFS=$'\t' read -r -u 3 name want edit; do
  sed -e "$edit" "$video" > "$T/$video"
  [ -z "$edit" ] || ! cmp -s "$video" "$T/$video" || { echo "$name: edit not applied"; failed=1; }
  run 900 "$name" "$T/tests/camera/parity/webrtc/webrtc_video.tsv"
  if [ "$rc" != "$want" ] || { [ "$rc" = 1 ] && ! grep -q '^0x15e40 signaling_mqtt(void\*): DIFFERS' "$S/$name.log"; }; then
    echo "$name: rc $rc, want $want"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
local_record	0	
local_record_number	1	s|{SIGNALING_PROTOCOL_MQTT, "", "", 443, index_html}|{SIGNALING_PROTOCOL_MQTT, "", "", 444, index_html}|
local_record_address	1	s|{SIGNALING_PROTOCOL_MQTT, "", "", 443, index_html}|{SIGNALING_PROTOCOL_MQTT, "", "", 443, index_html + 1}|
CASES
# Position-independent code reaches a text, a variable, another library's function and its own callback by distances or by the table of
# addresses. localSocket.cpp has all four.
mkdir -p "$T/tests/camera/parity/libdelivery"
cp tests/camera/parity/libdelivery/localSocket.tsv "$T/tests/camera/parity/libdelivery/"
socket=programs/camera/libdelivery/localSocket/localSocket.cpp
while IFS=$'\t' read -r -u 3 name want at edit; do
  sed -e "$edit" "$socket" > "$T/$socket"
  [ -z "$edit" ] || ! cmp -s "$socket" "$T/$socket" || { echo "$name: edit not applied"; failed=1; }
  run 900 "$name" "$T/tests/camera/parity/libdelivery/localSocket.tsv"
  if [ "$rc" != "$want" ] || { [ "$rc" = 1 ] && ! grep -qE "$at.*: DIFFERS" "$S/$name.log"; }; then
    echo "$name: rc $rc, want $want (at $at)"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
pic	0	-	
pic_text	1	send_message\(char	s|"pack data failed"|"pack data wrong!"|
pic_variable	1	localSocket::localSocket	s|reset_buffer(defaultCacheSize, askCacheSize)|reset_buffer(askCacheSize, defaultCacheSize)|
pic_import	1	clear_socket_buffer	s|recv(fd, buffer, sizeof(buffer), 0)|send(fd, buffer, sizeof(buffer), 0)|
pic_callback	1	set_epoll.*lambda	s|{ epoll_callback(event); }|{ event->events = 0; }|
CASES
for table_of in services/parity/Monitor/base64 master_server/parity/base64; do
  mkdir -p "$T/tests/$table_of"
  cp "tests/$table_of/parity.tsv" "$T/tests/$table_of/"
done
base64=programs/master_server/utils/base64.c
while IFS=$'\t' read -r -u 3 name table_of want edit; do
  sed -e "$edit" "$base64" > "$T/$base64"
  [ -z "$edit" ] || ! cmp -s "$base64" "$T/$base64" || { echo "$name: edit not applied"; failed=1; }
  run 900 "$name" "$T/tests/$table_of/parity.tsv"
  cp "$base64" "$T/$base64"
  if [ "$rc" != "$want" ] || { [ "$rc" = 1 ] && ! grep -qF 'Base64_encode: DIFFERS' "$S/$name.log"; }; then
    echo "$name: rc $rc, want $want"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
other_program	services/parity/Monitor/base64	0	
other_program_alone	services/parity/Monitor/base64	1	s|^        c\[0\] = (i \& ~0x3) >> 2;$|#ifdef K2_PROGRAM_MONITOR\n        c[0] = (i \& ~0x3) >> 3;\n#else\n&\n#endif|
first_program	master_server/parity/base64	0	s|^        c\[0\] = (i \& ~0x3) >> 2;$|#ifdef K2_PROGRAM_MONITOR\n        c[0] = (i \& ~0x3) >> 3;\n#else\n&\n#endif|
CASES
# The linker kept multiColor.cpp's copy of a function in idConversion.h, whose log line names the header without "./".
cp -r programs/app_server programs/cloud "$T/programs/"
cp -r tests/app_server "$T/tests/"
header=programs/app_server/Function/multiColor/idConversion.h
while IFS=$'\t' read -r -u 3 name want edit; do
  sed -e "$edit" "$header" > "$T/$header"
  [ -z "$edit" ] || ! cmp -s "$header" "$T/$header" || { echo "$name: edit not applied"; failed=1; }
  run 900 "$name" "$T/tests/app_server/parity/printinfo.tsv"
  if [ "$rc" != "$want" ] || { [ "$rc" = 1 ] && ! grep -q 'idConversion::getInfoFromFile(.*: DIFFERS' "$S/$name.log"; }; then
    echo "$name: rc $rc, want $want"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
header_path	0	
header_path_mutant	1	s|__FILE__ ":87"|__FILE__ ":88"|
CASES
mkdir -p "$T/tests/master_server/parity/MultiColor"
mm=$T/tests/master_server/parity/MultiColor/materialmanager_parity.tsv
cp tests/master_server/parity/MultiColor/materialmanager_parity.tsv "$mm"
{ cat "$mm"; printf 'follow\tvtables\n'; } > "$S/mm_follow.tsv"
{ cat "$S/mm_follow.tsv"; printf 'extern\t0x184470\tcondTask::taskExit()\n'; } > "$S/mm_slot.tsv"
{ grep -v 'vtable for' "$mm"; printf 'follow\tvtables\n'; } > "$S/mm_no_vtable.tsv"
task=programs/master_server/Control/MultiColor/condTask.hpp
while IFS=$'\t' read -r -u 3 name file want says edit; do
  sed -e "$edit" "$task" > "$T/$task"
  [ -z "$edit" ] || ! cmp -s "$task" "$T/$task" || { echo "$name: edit not applied"; failed=1; }
  [ "$file" = whole ] && file=$mm || file=$S/$file.tsv
  run 900 "$name" "$file"
  if [ "$rc" != "$want" ] || ! grep -qF "$says" "$S/$name.log"; then
    echo "$name: rc $rc, want $want with '$says'"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))"
  fi
done 3<< 'CASES'
vtables	mm_follow	0	2 tables of virtual functions followed	
vtables_missed	whole	0	0 differ	/virtual int taskExit/,/}/ s/return 0/return 1/
vtables_mutant	mm_follow	1	condTask::taskExit(): DIFFERS	/virtual int taskExit/,/}/ s/return 0/return 1/
vtables_slot	mm_slot	1	vtable for condTask +0x14: condTask::taskInit() vs stock condTask::taskExit(): DIFFERS	
vtables_none	mm_no_vtable	2	no extern row names a table of virtual functions	
CASES
declare -A M=(
  [word]='s|^    md.isPrint = 1;$|    md.isPrint = 2;|'
  [string]='s|"MaterialDetect print start"|"MaterialDetect print stop"|'
  [branch]='s|^        if (md.boxMaterialStatus == 0)$|        if (md.boxMaterialStatus != 0)|'
  [global_field]='/^int isNeedTcmd/,/^}/s|if (md.boxEnable)|if (md.isPrint)|'
  [call_target]='/^void MaterialDetectSetBoxStatus/,/^}/s|MaterialDetectPrintState();|MaterialDetectInit();|'
  [size]='/^void MaterialDetectPrintEnd/,/^}/s|^    if (md.isPrint != 0)$|    if (1)|'
)
for name in $(printf '%s\n' "${!M[@]}" | sort); do
  sed -e "${M[$name]}" "$S/pristine.c" > "$src"
  if cmp -s "$S/pristine.c" "$src"; then
    echo "$name: mutant not applied"
    failed=1
    continue
  fi
  run 900 "$name" "$table"
  if [ $rc -eq 0 ]; then
    echo "$name: SURVIVED"
    failed=1
  elif [ $rc -eq 1 ] && grep -qE '^[0-9]+ functions, [0-9]+ paired instances, [1-9][0-9]* differ$' "$S/$name.log"; then
    echo "$name: caught ($(tail -1 "$S/$name.log"))"
  else
    echo "$name: engine did not report (rc $rc: crash or build failure)"
    failed=1
  fi
done
# A function-local static shadowing md keeps MaterialDetectInit's words; GCC names it md.<number>.
hdr=$T/programs/master_server/include/MaterialDetect.h
cp "$hdr" "$S/pristine.h"
shadow='/^void MaterialDetectInit/,/^}/s|^    memset(&md, 0, sizeof(md));$|    static __typeof__(md) md;\n    memset(\&md, 0, sizeof(md));|'
renamed='/^void MaterialDetectInit/,/^}/s|^    memset(&md, 0, sizeof(md));$|    static __typeof__(md) mdRenamed;\n    memset(\&mdRenamed, 0, sizeof(mdRenamed));|'
functions="$shadow"';/^static void MaterialDetectPrintState/,/^}/s|^    logcImpl(1, "Control/MaterialDetect.c:26",$|    static __typeof__(md) md;\n&|'
blocks='/^void MaterialDetectInit/,/^}/s|^    memset(&md, 0, sizeof(md));$|    {\n        static __typeof__(md) md;\n        memset(\&md, 0, sizeof(md));\n    }\n    {\n        static __typeof__(md) md;\n        memset(\&md, 0, sizeof(md));\n    }|'
names=(static_shadow static_renamed static_two_functions static_two_blocks static_renumbered)
wants=(0 1 0 2 0)
edits=("$shadow" "$renamed" "$functions" "$blocks" "$shadow")
staticName() {
  bash "$T/tests/master_server/build.sh" "$S/obj_$1" programs/master_server/Control/MaterialDetect.c > /dev/null &&
    readelf -sW "$S/obj_$1/MaterialDetect.o" | grep -oE ' md\.[0-9]+$' | tr -d ' '
}
for i in "${!names[@]}"; do
  name=${names[$i]} want=${wants[$i]} before= after=
  sed -e "${edits[$i]}" "$S/pristine.c" > "$src"
  cp "$S/pristine.h" "$hdr"
  if [ "$name" = static_renumbered ]; then
    before=$(staticName shadow || true)
    echo 'extern int staticParitySelftestRenumber;' >> "$hdr"
    after=$(staticName renumbered || true)
    if [ -z "$before" ] || [ -z "$after" ] || [ "$before" = "$after" ]; then
      echo "$name: header edit did not renumber ($before, $after)"
      failed=1
      continue
    fi
  fi
  if cmp -s "$S/pristine.c" "$src"; then
    echo "$name: edit not applied"
    failed=1
    continue
  fi
  run 900 "$name" "$table"
  if [ "$rc" != "$want" ]; then
    echo "$name: rc $rc, want $want"
    failed=1
  elif [ "$want" = 1 ] && ! grep -qE '^[0-9]+ functions, [0-9]+ paired instances, [1-9][0-9]* differ$' "$S/$name.log"; then
    echo "$name: rc 1 without a differ count"
    failed=1
  elif [ "$want" = 2 ] && ! grep -q 'MaterialDetectInit has 2 local statics named md' "$S/$name.log"; then
    echo "$name: rc 2 without its reason"
    failed=1
  else
    echo "$name: rc $rc as wanted ($(tail -1 "$S/$name.log"))${before:+, $before -> $after}"
  fi
done
cp "$S/pristine.h" "$hdr"
cp "$S/pristine.c" "$src"
exit $failed
