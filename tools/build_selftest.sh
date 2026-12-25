#!/bin/bash
# Selftest of build.sh in a made-up repository whose builds copy a text: the list is whole, a second call builds nothing, a change
# builds what reads the changed file and nothing else, a file that is not equal to Creality's stops with one sentence and no list, and
# without the network, or without one source of the chip maker's files, the rest is built. Without --vendor none of theirs is asked for.
# In a repository without the source of Creality's programs the rest is built, and one line says so.
# usage: tools/build_selftest.sh SCRATCH      needs no container
set -euo pipefail
[ $# = 1 ] || { sed -n '6s/^# //p' "$0" >&2; exit 2; }
S=$(realpath -m -- "$1")
[ -z "$(ls -A -- "$S" 2> /dev/null)" ] || { echo "$S is not empty" >&2; exit 2; }
cd "$(dirname -- "$0")/.."
repo=$S/repo stock=$S/stock failed=0
mkdir -p "$repo"/{tools,klipper/toolchain/chelper/cross,klipper/modules,firmware/main_and_nozzle,programs/vendor-tools,tests/{master_server,display_server,ai,harness,protobuf}} "$S/bin" "$S/vendor" "$stock/usr/share/klipper"
cp build.sh "$repo/"
cp tools/needs.sh "$repo/tools/"
cp tests/harness/{header_stamp,rootfs}.sh "$repo/tests/harness/"
cp klipper/toolchain/chelper/cross/image.sh "$repo/klipper/toolchain/chelper/cross/"
echo module > "$repo/klipper/modules/box.py"
echo board > "$repo/firmware/main_and_nozzle/board.c"
touch "$repo"/{tests/harness/run.sh,tests/master_server/build.sh,tests/display_server/stock_data.py,tests/protobuf/Containerfile}

# podman knows every image, and its strip takes a last line "names" away. It compiles the chip maker's files from their fetched sources.
cat > "$S/bin/podman" <<'E2'
#!/bin/bash
[ "$1" != image ] || exit 0
if [[ "$*" == *" -w /out/src "* ]]; then
  while [[ "$1" != *:/out ]]; do shift; done
  echo "${!#}" >> "$CALLS"
  while read -r name; do { echo "$name" && cat "${1%:/out}/src"/* && echo names; } > "${1%:/out}/$name"; done < "$VENDOR/${!#}"
  exit
fi
[[ "$*" == *"arm-linux-gnueabihf-strip --strip-all"* ]] || { echo "podman $*" >&2; exit 99; }
while [ "$1" != -v ]; do shift; done
cd "${2%%:*}" && while [ "$1" != --strip-all ]; do shift; done && sed -i '/^names$/d' "${@:2}"
E2
# A download is the name of the file, unless its address is in "gone" or in "other"
cat > "$S/bin/curl" <<'E2'
#!/bin/bash
echo "$*" >> "$VENDOR/../downloads"
[[ "$*" == *" -o "* ]] || exit 0
! grep -qf "$VENDOR/../gone" <<< "${!#}" || { echo "curl: (6) Could not resolve host" >&2; exit 6; }
while [ "$1" != -o ]; do shift; done
echo "${!#}" | sed 's|.*/||' > "$2"
! grep -qf "$VENDOR/../other" <<< "${!#}" || echo other >> "$2"
E2
touch "$S"/{gone,other}
chmod +x "$S/bin"/{podman,curl}
cat > "$repo/tests/master_server/whole_parity.py" <<'E2'
import os, sys
sys.exit(open(sys.argv[1]).read() != open(os.path.join(os.environ['K2_ROOTFS'], sys.argv[2])).read())
E2
for script in tests/master_server tests/display_server tests/ai programs/camera; do
  mkdir -p "$repo/$script"
  printf '#!/bin/bash\n. tests/harness/header_stamp.sh\ncurl -fsSL %s\nmkdir -p "$1"\n[ "${2:-}" != calc_psd ] || headers_done "$1" %s:calc_psd\nheaders_done "$1" %s\n' \
    "$script" "$script/headers.sh" "$script/headers.sh" > "$repo/$script/headers.sh"
done
sed 's|tests/ai/headers.sh|tests/ai/ncnn.sh|g' "$repo/tests/ai/headers.sh" > "$repo/tests/ai/ncnn.sh"
# Each build says that it ran, and its program is what its folder's source says.
for folder in master_server display_server web_server cloud camera ai services; do
  mkdir -p "$repo/programs/$folder"
  echo "$folder" > "$repo/programs/$folder/source.c"
  cat > "$repo/programs/$folder/build.sh" <<'E2'
#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
folder=$(basename "$(dirname "$0")")
case $folder in master_server | display_server | web_server) name=${folder/_/-} ;; cloud) name=libcrealitycloud ;; *) name=$1 ;; esac
[[ $name != lib* ]] || name=$name.so
echo "$name" >> "$CALLS"
{ echo "$name" && command cat "programs/$folder/source.c" && echo names; } > "${!#}/$name"
E2
done
mkdir -p "$repo"/programs/{app_server,fmtlog,services/libCrLog}
echo app > "$repo/programs/app_server/source.c"
echo log > "$repo/programs/services/libCrLog/CrLog.c"
echo fmt > "$repo/programs/fmtlog/logc.cpp"
# The chip maker's: one source for each part, and without the archives that fetch.sh unpacks for the player
cp programs/vendor-tools/build.sh "$repo/programs/vendor-tools/"
sed '/^if \[ "$part" = tinymp3 \]/,/^fi$/d' programs/vendor-tools/fetch.sh > "$repo/programs/vendor-tools/fetch.sh"
cat > "$repo/tools/build_klipper.sh" <<'E2'
#!/bin/bash
set -euo pipefail
echo klipper >> "$CALLS"
mkdir -p "$1"/{klippy/extras,fw/F008}
cp klipper/modules/box.py "$1/klippy/extras/box_wrapper.cpython-39.so"
cp firmware/main_and_nozzle/board.c "$1/fw/F008/mcu0_140_x.bin"
[ ! -f firmware/main_and_nozzle/nozzle.c ] || cp firmware/main_and_nozzle/nozzle.c "$1/fw/F008/noz0_130_x.bin"
E2
find "$repo" -name '*.sh' -exec chmod +x {} +

part=(--all --vendor)
run() { # the build; its words are in $S/said, the builds that ran in $S/calls
  : > "$S/calls"
  (cd / && PATH=$S/bin:$PATH CALLS=$S/calls VENDOR=$S/vendor K2_CACHE=$S/cache K2_ROOTFS=$stock K2_MS_HEADERS='' K2_VENDOR_SOURCES='' "$repo/build.sh" "${part[@]}" "$S/out") > "$S/said" 2> "$S/errors"
}
told() { # NAME WANTED_EXIT WANTED_BUILDS
  local rc=0 ran
  run || rc=$?
  ran=$(sort "$S/calls" | tr '\n' ' ')
  if [ "$rc" = "$2" ] && [ "$ran" = "$3" ]; then echo "$1: as wanted"; else
    echo "$1: exit $rc, want $2; built: $ran; want: $3"
    cat "$S/errors"
    failed=1
  fi
}
check() { # NAME TEST...
  if "${@:2}"; then echo "$1: as wanted"; else echo "$1: not so"; failed=1; fi
}

# Creality's files: what the builds make, without the names
all=() files=0 vendor=() vendor_files=0
printf 'gcc\tGCC\tlibgcc/division.S\t%s\n' "$(sha256sum <<< division.S | cut -d' ' -f1)" > "$repo/programs/vendor-tools/sources.tsv"
while IFS=$'\t' read -r paths _ folders build; do
  folder=$(cut -d/ -f2 <<< "$build") ran=${paths##*/} source=''
  if [ "$folder" = vendor-tools ]; then
    ran=${build##* } source=$ran.c
    vendor+=("$ran")
    printf '%s\tPLATFORM\tplace/src/%s\t%s\n' "$ran" "$source" "$(sha256sum <<< "$source" | cut -d' ' -f1)" >> "$repo/$folders/sources.tsv"
    for path in $paths; do echo "${path##*/}"; done > "$S/vendor/$ran"
    vendor_files=$((vendor_files + $(wc -l < "$S/vendor/$ran")))
  fi
  for path in $paths; do
    mkdir -p "$stock${path%/*}"
    { echo "${path##*/}" && if [ -n "$source" ]; then echo "$source"; else cat "$repo/programs/$folder/source.c"; fi; } > "$stock$path"
    files=$((files + 1))
  done
  all+=("$ran")
done < <(sed -n "/^  done 3<< 'PROGRAMS'/,/^PROGRAMS/p" build.sh | grep '^/')
mkdir -p "$stock"/usr/share/klipper/{klippy/extras,fw/F008}
echo other > "$stock/usr/share/klipper/klippy/extras/box_wrapper.cpython-39.so"
echo board > "$stock/usr/share/klipper/fw/F008/mcu0_140_x.bin"
names() { printf '%s\n' "$@" | sort | tr '\n' ' '; }
programs=$(names "${all[@]}")

part=()
told klipper_alone 0 "$(names klipper)"
check its_list [ "$(cut -f1,6 "$S/out/list.tsv" | tr '\t\n' '  ')" = '/usr/share/klipper/fw/F008/mcu0_140_x.bin keep /usr/share/klipper/klippy/extras/box_wrapper.cpython-39.so install ' ]
check no_headers_for_it [ ! -e "$S/cache/ms_headers" ]
part=(--vendor)
told vendor_needs_all 2 ''
part=(--all)
others=$(printf '%s\n' "${all[@]}" | grep -vxFf <(printf '%s\n' "${vendor[@]}") | sort | tr '\n' ' ')
told without_the_chip_makers 0 "$others"
check without_them_in_the_list [ "$(wc -l < "$S/out/list.tsv")" = $((files + 2 - vendor_files)) ]
check said_that_they_are_out grep -q "^== not built: the chip maker's nine files" "$S/said"
check said_what_is_next [ "$(tail -n 1 "$S/said")" = '== next: install/README.md, how to put them on a printer' ]
check none_of_their_sources_asked_for [ ! -e "$S/cache/vendor-tools" ]
part=(--all --changed tinyplayer)
told their_change_needs_them 1 ''
part=(--all --vendor)
told with_them 0 "$(names "${vendor[@]}")"
check counted grep -q ": $((files + 2)) files\. $((files + 1)) are compared .*, 1 are not compared: " "$S/said"
check whole_list [ "$(wc -l < "$S/out/list.tsv")" = $((files + 2)) ]
sums() { while IFS=$'\t' read -r path theirs ours size _; do
  [ "$(sha256sum < "$stock$path")" = "$theirs  -" ] && [ "$(sha256sum < "$S/out$path")" = "$ours  -" ] && [ "$(stat -c %s "$S/out$path")" = "$size" ] || return 1
done < "$S/out/list.tsv"; }
check sums_of_the_list sums
check compared_or_not [ "$(cut -f1,5,6 "$S/out/list.tsv" | grep -c $'\tbuilt\tinstall$')" = 1 ]
check kept_back [ "$(grep -c 'keep$' "$S/out/list.tsv")" = $((vendor_files + 5)) ]
check logger_last [ "$(tail -n 1 "$S/out/list.tsv" | cut -f1)" = /usr/lib/libCrLog.so ]
cp "$S/out/list.tsv" "$S/first.tsv"
check busy_servers_asked_again [ "$(grep -c '^--retry 5 -fsSL ' "$S/downloads")" = "$(wc -l < "$S/downloads")" ]
told second 0 ''
check same_list cmp -s "$S/first.tsv" "$S/out/list.tsv"
echo '// a remark' >> "$repo/programs/app_server/source.c"
told app_changed 0 "$(names app-server display-server web-server)"
echo '# a remark' >> "$repo/programs/master_server/headers_used.txt"
told shared_changed 0 "$programs"
echo module2 > "$repo/klipper/modules/box.py"
told module_changed 0 "$(names klipper)"
part=(--all --vendor --changed mdns --changed libshm --changed mcu0_140)
told own_changes 0 "$(names klipper libshm.so mdns)"
check own_changes_named [ "$(grep -c $'\tchanged\t' "$S/out/list.tsv")" = 3 ]
part=(--changed mcu0_140 --changed noz0_130)
told both_boards 0 "$(names klipper)"
check both_boards_list [ "$(wc -l < "$S/out/list.tsv")" = 2 ]
check both_boards_counted grep -q ': 2 files\. 0 are compared .*, 2 are not compared: ' "$S/said"
told both_boards_again 0 ''
part=(--all --vendor --changed nothing_of_that)
told unknown_change 1 ''
part=(--changed mdns)
told change_needs_all 1 ''
part=(--all --vendor)
told compared_again 0 "$(names klipper libshm.so mdns)"
echo damaged >> "$S/out/usr/bin/mdns"
told file_damaged 0 "$(names mdns)"
touch "$S/cache/ms_headers/stamps/more"
told headers_changed 0 "$programs"

# Without the network and without one of the chip maker's sources, the rest is built and the exit is 0.
rm -rf -- "${S:?}/cache/vendor-tools"
echo '# a remark' >> "$repo/programs/vendor-tools/sources.tsv"
echo module3 > "$repo/klipper/modules/box.py"
echo https: > "$S/gone"
told no_network 0 "$(names klipper)"
check left_out_of_the_list [ "$(wc -l < "$S/out/list.tsv")" = $((files + 2 - vendor_files)) ]
check left_out_named [ "$(grep -c 'left out, a source is missing: https://.*/lib.*\.c cannot be downloaded$' "$S/said")" = 4 ]
check left_out_at_the_end grep -q '^== left out: /lib/libwifimg-v2.0.so .* /sbin/ota-burnuboot\.' <(tail -n 2 "$S/said")
: > "$S/gone"
echo libuapi > "$S/other"
told another_source_there 0 "$(names "${vendor[@]}" | sed 's/libuapi //')"
check another_source_named grep -q '^== /usr/lib/libuapi.so: left out, a source is missing: https://.*/libuapi.c is not the file it was$' "$S/said"
: > "$S/other"
echo ota-burnboot >> "$S/cache/vendor-tools/$(sha256sum <<< ota-burnboot.c | cut -d' ' -f1)"
echo '# a remark' >> "$repo/programs/vendor-tools/sources.tsv"
told sources_back 0 "$(names "${vendor[@]}")"
check nothing_left_out [ "$(wc -l < "$S/out/list.tsv")" = $((files + 2)) ]
part=(--all --vendor --changed tinyplayer --changed libwifimg-v2.0)
told own_player 0 "$(names tinymp3 libwifimg)"
check own_player_named [ "$(grep -cE '^/(lib/libwifimg-v2.0.so|lib/libtinymp3.so|bin/tinyplayer)'$'\t.*\tchanged\tkeep$' "$S/out/list.tsv")" = 3 ]
part=(--all --vendor)
told player_compared_again 0 "$(names tinymp3 libwifimg)"

cp "$repo/programs/cloud/source.c" "$S/cloud"
cp "$repo/programs/display_server/source.c" "$S/display"
echo different > "$repo/programs/cloud/source.c"
rc=0; run || rc=$?
check unequal_stops [ "$rc" = 1 ]
part=(--all --vendor --changed libcrealitycloud)
told unequal_but_told 0 "$(names app-server libcrealitycloud.so)" # app-server is made from its folder too
echo '// another edit' >> "$repo/programs/display_server/source.c"
part=(--all --vendor --changed libcrealitycloud --changed display-server)
told another_edit 0 "$(names display-server)"
cp "$S/display" "$repo/programs/display_server/source.c"
check told_so_in_the_list grep -q $'^/usr/lib/libcrealitycloud.so\t.*\tchanged\tinstall$' "$S/out/list.tsv"
part=(--all --vendor)
rc=0; run || rc=$?
check without_the_word_it_stops [ "$rc" = 1 ]
check unequal_one_sentence [ "$(wc -l < "$S/errors")" = 1 ]
check unequal_named grep -q '/usr/lib/libcrealitycloud.so is not equal to Creality' "$S/errors"
check unequal_no_list [ ! -e "$S/out/list.tsv" ]
cp "$S/cloud" "$repo/programs/cloud/source.c"
echo board2 | tee "$repo"/firmware/main_and_nozzle/{board,nozzle}.c > "$S/said"
echo board > "$stock/usr/share/klipper/fw/F008/noz0_130_x.bin"
rc=0; run || rc=$?
check board_stops [ "$rc" = 1 ]
check taken_back_is_compared_again [ "$(grep -cxE 'display-server|libcrealitycloud.so' "$S/calls")" = 2 ]
unequal() { [ "$(cat "$S/errors")" = "build.sh: the firmware of $1 is not equal to Creality's. If you changed it: $2" ]; }
check both_boards_named unequal 'mcu0_140 noz0_130' '--changed mcu0_140 --changed noz0_130'
part=(--all --vendor --changed mcu0_140)
rc=0; run || rc=$?
check other_board_stops [ "$rc" = 1 ]
check other_board_named unequal noz0_130 '--changed noz0_130'
check board_no_list [ ! -e "$S/out/list.tsv" ]
part=(--all --vendor)
rm -- "$repo/firmware/main_and_nozzle/nozzle.c"
echo board > "$repo/firmware/main_and_nozzle/board.c"
told mended 0 "$(names klipper)"
# Without the source of Creality's programs
rm -rf -- "${repo:?}"/programs/{master_server,display_server,web_server,app_server,cloud,camera,ai,services,fmtlog} "$repo"/tests/{display_server,ai,protobuf} \
  "$repo"/tests/master_server/{headers,build}.sh "$S/cache/ms_headers"
part=(--all)
told no_source 0 ''
check no_source_list [ "$(wc -l < "$S/out/list.tsv")" = 2 ]
check no_source_said_once [ "$(grep -c "^== Creality's own programs: not built, their source is not in this repository" "$S/said")" = 1 ]
check no_source_no_headers [ ! -e "$S/cache/ms_headers" ]
part=(--all --vendor)
told no_source_chip_makers 0 "$(names "${vendor[@]}")"
check no_source_chip_makers_list [ "$(wc -l < "$S/out/list.tsv")" = $((vendor_files + 2)) ]
part=(--all --vendor --changed mdns)
told no_source_no_change 1 ''
part=(--all --vendor --changed tinyplayer)
told no_source_own_player 0 "$(names tinymp3)"
# A PC without one of the tools is told before anything is built.
mkdir "$S/few"
for tool in bash dirname realpath env; do ln -s "$(command -v $tool)" "$S/few/"; done
rc=0; (PATH=$S/few CALLS=$S/calls K2_CACHE=$S/cache K2_ROOTFS=$stock "$repo/build.sh" --all "$S/out" > "$S/said" 2> "$S/errors") || rc=$?
check tools_missing [ "$rc" = 2 ]
check tools_named grep -qx 'build.sh needs git' "$S/errors"
exit "$failed"
