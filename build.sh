#!/bin/bash
# Builds from Creality's 1.1.8.0 image, which it fetches if it is not there: the Klipper part, and with --all Creality's programs and
# libraries too, as far as their source is in this repository, each compared with Creality's file. OUT becomes the printer's tree. OUT/list.tsv is written last, one line per file: path,
# SHA-256 of Creality's file and of ours, size, "same" (the same loaded bytes as Creality's), "built" (not compared) or "changed" (by you),
# "install" or "keep" (not for a printer). A second call builds only what is new; the work lies in K2_CACHE/all.
# --vendor adds the chip maker's nine files. Their sources are downloaded from other people's pages, and most name no open licence. If one is
# missing, its files are named and left out.
# With Creality's programs, OUT holds their keys and passwords, taken from the image: do not publish it.
# usage: ./build.sh [--all [--vendor]] [--changed NAME]... [OUT]   (default: build)   NAME: a program, library or board (mcu0_140) whose
#        source you changed, it is not compared. K2_JOBS files are compiled at once (4). K2_ROOTFS and K2_CACHE: docs/building.md
set -euo pipefail
cd "$(dirname -- "$0")"
stop() { echo "build.sh: $*" >&2; exit 1; }
usage() { sed -n '/^# usage/,/^# *source/s/^# //p' "$0" >&2; exit 2; }
all='' without=vendor-tools changed=() # without: the folder whose files are left out
while [[ ${1:-} == -* ]]; do
  case $1 in
    --all) all=yes ;;
    --vendor) without='^$' ;;
    --changed) [ -n "${2:-}" ] || usage; changed+=("$2"); shift ;;
    *) usage ;;
  esac
  shift
done
[ $# -le 1 ] || usage
[ -n "$all" ] || [ "$without" = vendor-tools ] || usage
has_source() { [ -f "${1%% *}" ]; } # BUILD: the last column of the table below
for name in "${changed[@]}"; do
  case $name in
    mcu0_140 | noz0_130) ;;
    *[!A-Za-z0-9._-]*) usage ;;
    *) { [ -n "$all" ] && row=$(grep -E "^/(.* /)?[a-z/]+/$name(\.so)?"$'[ \t]' "${0##*/}" | grep -v "$without") &&
      has_source "$(cut -f4 <<< "$row")"; } ||
      stop "--changed $name: this call compares nothing of that name" ;;
  esac
done
is_changed() { [[ " ${changed[*]} " == *" ${1%.so} "* ]]; }
out=$(realpath -m -- "${1:-build}")
export K2_CACHE=${K2_CACHE:-$HOME/.cache/k2-open}
export K2_MS_HEADERS=${K2_MS_HEADERS:-$K2_CACHE/ms_headers}
export K2_VENDOR_SOURCES=${K2_VENDOR_SOURCES:-$K2_CACHE/vendor-tools}
work=$K2_CACHE/all

. tools/needs.sh
need_tools ${all:+ar readelf python3}
# A server that is busy for a moment ("429 Too Many Requests") is asked again; the scripts called below inherit this.
curl() { command curl --retry 5 "$@"; }
export -f curl
[ -n "${K2_ROOTFS:-}" ] || tools/stock_image.sh
. tests/harness/rootfs.sh
export K2_ROOTFS=$ROOTFS
mkdir -p "$out" "$work"
rm -f -- "$out/list.tsv"

sum() { sha256sum < "$1" | cut -d' ' -f1; }
inputs() { # FILE_OR_FOLDER...: one sum over what a part is made from, and over the place of Creality's image
  { echo "$K2_ROOTFS" && find "$@" -type f ! -path '*/__pycache__/*' ! -path '*/target/*' -print0 | sort -z | xargs -0 sha256sum; } | sha256sum
}
# A part's record: the sum of its inputs, then its lines of the list.
unchanged() { # RECORD INPUTS: made from the same, and its files are in OUT as they were
  local path ours
  [ -f "$1" ] && [ "$(head -n 1 "$1")" = "$2" ] || return 1
  while IFS=$'\t' read -r path _ ours _; do
    [ -f "$out$path" ] && [ "$(sum "$out$path")" = "$ours" ] || return 1
  done < <(tail -n +2 "$1")
}
line() { # PATH same|built|changed install|keep
  printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$1" "$(sum "$ROOTFS$1")" "$(sum "$out$1")" "$(stat -c %s -- "$out$1")" "$2" "$3"
}

klipper() {
  local record=$work/klipper/record place=/usr/share/klipper file made_from board how other=()
  made_from="$(inputs build.sh tools/build_klipper.sh klipper firmware/main_and_nozzle tests/harness/{rootfs,run}.sh)$(for board in mcu0_140 noz0_130; do ! is_changed $board || printf ' %s' $board; done)"
  ! unchanged "$record" "$made_from" || { echo "== the Klipper part: unchanged"; return 0; }
  mkdir -p "$work/klipper"
  rm -rf -- "$record" "$work/klipper/build"
  tools/build_klipper.sh "$work/klipper/build"
  {
    echo "$made_from"
    while IFS= read -r file; do
      install -D -m "$(stat -c %a -- "$work/klipper/build/$file")" -- "$work/klipper/build/$file" "$out$place/$file"
      case $file in
        fw/*)
          board=${file##*/} how=same
          if is_changed "${board:0:8}"; then how=changed; else
            cmp -s -- "$ROOTFS$place/$file" "$out$place/$file" || other+=("${board:0:8}")
          fi
          line "$place/$file" "$how" keep ;;
        *) line "$place/$file" built install ;;
      esac
    done < <(cd "$work/klipper/build" && find klippy fw -type f | LC_ALL=C sort)
  } > "$record.part"
  [ ${#other[@]} = 0 ] || stop "the firmware of ${other[*]} is not equal to Creality's. If you changed it:$(printf ' --changed %s' "${other[@]}")"
  mv -- "$record.part" "$record"
}

shared=(build.sh tests/harness/rootfs.sh tests/master_server/whole_parity.py klipper/toolchain/chelper/cross) # what all these builds read

missing=() records=()
program() { # "PATH..." install|keep "FOLDER..." BUILD [NAME]; the files of one build are compared or changed together
  local use=$2 paths folders names name path made_from began=$SECONDS how=same rc=0
  read -ra paths <<< "$1"
  read -ra folders <<< "$3"
  shift 3
  names=("${paths[@]##*/}")
  local dir=$work/${names[0]}
  for name in "${names[@]}"; do ! is_changed "$name" || how=changed; done
  made_from="$(inputs "${shared[@]}" "${folders[@]}") $how"
  if unchanged "$dir/record" "$made_from"; then
    records+=("$dir/record")
    echo "== ${paths[*]}: unchanged"
    return 0
  fi
  mkdir -p "$dir/build"
  rm -f -- "$dir/record"
  K2_OWN_PARTS=$([ "$how" = same ] || echo yes) "$@" "$dir/build" > "$dir/log" 2>&1 || rc=$? # programs/camera/build.sh reads it
  if [ "$rc" = 69 ]; then
    missing+=("${paths[@]}")
    echo "== ${paths[*]}: left out, a source is missing: $(tail -n 1 "$dir/log")"
    return 0
  fi
  [ "$rc" = 0 ] || { tail -n 20 "$dir/log" >&2; stop "${paths[*]} was not built, see $dir/log"; }
  (cd -- "$dir/build" && cp -- "${names[@]}" "$dir/")
  # Creality's files are stripped too: the names of functions, which no program loads
  podman run --rm --arch "$COMPILER_ARCH" --network none -v "$dir":/work -w /work "$COMPILER" arm-linux-gnueabihf-strip --strip-all "${names[@]}"
  for path in "${paths[@]}"; do
    [ "$how" = changed ] || python3 -I tests/master_server/whole_parity.py "$dir/${path##*/}" "${path#/}" > "$dir/compared" ||
      stop "$path is not equal to Creality's. If you changed it: --changed $(basename -- "$path" .so). For programmers: $dir/compared has the places"
    install -D -m 755 -- "$dir/${path##*/}" "$out$path"
  done
  { echo "$made_from" && for path in "${paths[@]}"; do line "$path" "$how" "$use"; done; } > "$dir/record.part"
  mv -- "$dir/record.part" "$dir/record"
  records+=("$dir/record")
  echo "== ${paths[*]}: $([ "$how" = changed ] && echo "changed, not compared" || echo "the same loaded bytes as Creality's") ($((SECONDS - began)) s)"
}

prepare() { # the headers and containers that the programs need
  . klipper/toolchain/chelper/cross/image.sh
  [ -f programs/master_server/build.sh ] || return 0
  shared+=(programs/master_server programs/fmtlog programs/services/libCrLog tests/harness/header_stamp.sh tests/master_server/build.sh
    tests/display_server/stock_data.py tests/protobuf "$K2_MS_HEADERS/stamps")
  . tests/harness/header_stamp.sh
  if ! headers_fit "$K2_MS_HEADERS" tests/master_server/headers.sh || ! headers_fit "$K2_MS_HEADERS" tests/master_server/headers.sh:calc_psd; then
    tests/master_server/headers.sh "$K2_MS_HEADERS" calc_psd
  fi
  for script in tests/display_server/headers.sh programs/camera/headers.sh tests/ai/headers.sh tests/ai/ncnn.sh; do
    headers_fit "$K2_MS_HEADERS" "$script" || "$script" "$K2_MS_HEADERS"
  done
  podman image exists localhost/k2-protoc-c || podman build --arch amd64 -t localhost/k2-protoc-c tests/protobuf
}

programs() { # libCrLog.so is the last to install: Creality's tool for the boards loads it at every start
  local paths use folders build absent=''
  while IFS=$'\t' read -r -u 3 paths use folders build; do
    [[ ! $folders =~ $without ]] || continue
    [ -d programs/texts ] || folders=${folders% programs/texts} # the texts then come out of the image
    has_source "$build" || { absent=yes; continue; }
    read -ra build <<< "$build"
    program "$paths" "$use" "$folders" "${build[@]}"
  done 3<< 'PROGRAMS'
/usr/lib/libshm.so	install	programs/camera programs/services	programs/camera/build.sh libshm
/usr/lib/libdelivery.so	install	programs/camera programs/services	programs/camera/build.sh libdelivery
/usr/lib/libai_capture.so	install	programs/camera programs/services	programs/camera/build.sh libai_capture
/usr/bin/ai_capture	install	programs/camera programs/services	programs/camera/build.sh ai_capture
/usr/bin/cam_app	install	programs/camera programs/services	programs/camera/build.sh cam_app
/usr/bin/cam_sub_app	install	programs/camera programs/services	programs/camera/build.sh cam_sub_app
/usr/bin/cam_util	install	programs/camera programs/services	programs/camera/build.sh cam_util
/usr/bin/capture	install	programs/camera programs/services	programs/camera/build.sh capture
/usr/bin/webrtc	install	programs/camera programs/services	programs/camera/build.sh webrtc
/usr/bin/webrtc_local	install	programs/camera programs/services	programs/camera/build.sh webrtc_local
/usr/bin/detection	install	programs/ai	programs/ai/build.sh detection
/usr/bin/ai_engine	install	programs/ai programs/camera	programs/ai/build.sh ai_engine
/usr/bin/yolo_attention	install	programs/ai	programs/ai/build.sh yolo_attention
/usr/bin/EMdetection	install	programs/ai	programs/ai/build.sh EMdetection
/usr/lib/libncnn_yolov5.so	install	programs/ai	programs/ai/build.sh libncnn_yolov5
/usr/lib/libcrealitycloud.so	install	programs/cloud	programs/cloud/build.sh
/usr/bin/audio-server	install	programs/services	programs/services/build.sh audio-server
/usr/bin/burn-server	keep	programs/services	programs/services/build.sh burn-server
/usr/bin/calc_psd	install	programs/services	programs/services/build.sh calc_psd
/usr/bin/device_manager	install	programs/services	programs/services/build.sh device_manager
/usr/bin/device_query	keep	programs/services	programs/services/build.sh device_query
/usr/bin/mdns	install	programs/services	programs/services/build.sh mdns
/usr/bin/ubus_call	install	programs/services	programs/services/build.sh ubus_call
/usr/bin/app-server	install	programs/app_server programs/services programs/cloud programs/texts	programs/services/build.sh app-server
/usr/bin/web-server	install	programs/web_server programs/app_server	programs/web_server/build.sh
/usr/bin/master-server	install	programs/master_server	programs/master_server/build.sh
/usr/bin/display-server	install	programs/display_server programs/app_server programs/texts	programs/display_server/build.sh
/sbin/boot-play	keep	programs/services	programs/services/build.sh boot-play
/usr/bin/wipe_data	keep	programs/services	programs/services/build.sh wipe_data
/lib/libwifimg-v2.0.so	keep	programs/vendor-tools	programs/vendor-tools/build.sh libwifimg
/lib/libwirelesscom.so	keep	programs/vendor-tools	programs/vendor-tools/build.sh libwirelesscom
/usr/lib/libuapi.so	keep	programs/vendor-tools	programs/vendor-tools/build.sh libuapi
/lib/libtinymp3.so /bin/tinyplayer	keep	programs/vendor-tools	programs/vendor-tools/build.sh tinymp3
/lib/libsetlbf.so	keep	programs/vendor-tools	programs/vendor-tools/build.sh libsetlbf
/lib/libota-burnboot.so /sbin/ota-burnboot0 /sbin/ota-burnuboot	keep	programs/vendor-tools	programs/vendor-tools/build.sh ota-burnboot
/usr/lib/libCrLog.so	install	programs/services	programs/services/build.sh libCrLog
PROGRAMS
  [ -z "$absent" ] || echo "== Creality's own programs: not built, their source is not in this repository. The printer keeps the ones it has"
}
if [ -n "$all" ]; then
  prepare
  programs
fi
klipper # last, because it takes the longest: an emulated compiler makes the modules

for record in "$work/klipper/record" "${records[@]}"; do tail -n +2 "$record"; done > "$out/list.tsv.part"
mv -- "$out/list.tsv.part" "$out/list.tsv"
read -r files same < <(awk -F'\t' '$5 == "same" { n++ } END { print NR, n + 0 }' "$out/list.tsv")
echo "== built in $out: $files files. $same are compared and load the same bytes as Creality's, $((files - same)) are not compared: Klipper's modules, its C library and what you changed. list.tsv names each"
[ -z "$all" ] || [ "$without" != vendor-tools ] ||
  echo "== not built: the chip maker's nine files, whose sources mostly name no open licence (programs/vendor-tools/README.md). --vendor builds them. The printer does not need them from you"
[ ${#missing[@]} = 0 ] || echo "== left out: ${missing[*]}. The printer does not need them from you: install/ keeps Creality's. The lines above say what is missing"
echo "== next: install/README.md, how to put them on a printer"
