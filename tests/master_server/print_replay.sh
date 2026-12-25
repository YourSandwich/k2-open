#!/bin/bash
# Print core replay, up to the first wait for klippy's state: builds print_replay.so with stock's compiler line, cuts the plan from a corpus record,
# runs stock master-server under qemu-arm-static chrooted into a scratch root in its own user, mount, IPC and PID
# namespaces (read-only rootfs binds; the record's configs and gcode file), and compares its records with the corpus;
# exit 0 only when every check passes. --mutant reply|state changes the plan, request drops a replayed request. Usage:
# tests/master_server/print_replay.sh OUT_DIR CORPUS.jsonl CONFIGS.tar GCODE KLIPPY.log DUMP_LINE BOOT_FIRST
# BOOT_LAST [--mutant reply|state|request] (the last four: print_corpus.py's usage). Needs the 1.1.7.0 image: the
# records it compares with are log lines of that version, found by their line numbers and thread entries.
set -euo pipefail
cd "$(dirname "$0")/../.."
usage() {
  echo "usage: $0 OUT_DIR CORPUS.jsonl CONFIGS.tar GCODE KLIPPY.log DUMP_LINE BOOT_FIRST BOOT_LAST" \
    "[--mutant reply|state|request]" >&2
  exit 2
}
[ $# = 8 ] || { [ $# = 10 ] && [ "$9" = --mutant ]; } || usage
OUT=$(realpath -m "$1")
corpus=$(realpath "$2")
configs=$(realpath "$3")
gcode=$(realpath "$4")
klippy_log=$(realpath "$5")
dump_line=$6
boot_first=$7
boot_last=$8
plan_args=()
compare_args=()
case ${10:-} in
  reply|state) plan_args=(--mutant "${10}") ;;
  request) compare_args=(--mutant request) ;;
  '') ;;
  *) usage ;;
esac
ROOTFS=${K2_ROOTFS:-$HOME/k2-firmware/1.1.7.0/rootfs}
[ -d "$ROOTFS" ] || { echo "no 1.1.7.0 image in $ROOTFS: set K2_ROOTFS to its unpacked root filesystem" >&2; exit 2; }
ROOTFS=$(realpath "$ROOTFS")
QEMU=$(command -v qemu-arm-static)
UNIT=${K2_PR_UNIT:-k2-print-replay-$$}
root=$OUT/root
[ ! -e "$root" ] || { echo "$root is left from an earlier run" >&2; exit 2; }
mkdir -p "$OUT/src"
trap 'rm -rf -- "${root:?}"' EXIT
cp tests/master_server/print_replay.c "$OUT/src/"
podman run --rm --arch arm --network none --memory 2g -v "$OUT":/w -w /w/src localhost/k2-chelper-buster sh -ec '
gcc-8 -shared -fPIC -O0 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -Wall -Wextra -Werror \
  -o /w/print_replay.so print_replay.c -ldl -lpthread'
python3 -I tests/master_server/print_corpus.py --plan "$corpus" "$klippy_log" "$dump_line" "$OUT/plan.txt" \
  "${plan_args[@]}"
mkdir -p "$root"/{lib,usr,etc,tmp,var,proc,dev/shm,replay,mnt/UDISK/printer_data/gcodes}
cp -a "$ROOTFS/etc/." "$root/etc/"
tar -xf "$configs" -C "$root/mnt/UDISK"
cp "$gcode" "$root/mnt/UDISK/printer_data/gcodes/"
cp "$OUT/print_replay.so" "$OUT/plan.txt" "$root/replay/"
touch "$root/qemu-arm-static" "$root/dev/null" "$root/dev/zero" "$root/dev/urandom"
systemd-run --user --scope --quiet --expand-environment=no --unit="$UNIT" -p MemoryMax=2G -p MemorySwapMax=0 \
  -p RuntimeMaxSec=1800 -- unshare -U -r -m -i -p -f -- sh -ec '
root=$1
for d in lib usr; do mount --bind "$2/$d" "$root/$d" && mount -o remount,bind,ro "$root/$d"; done
for d in null zero urandom; do mount --bind "/dev/$d" "$root/dev/$d"; done
mount --bind "$3" "$root/qemu-arm-static"
mount -t tmpfs -o size=64m shm "$root/dev/shm"
mount -t proc proc "$root/proc"
exec env -i chroot "$root" /qemu-arm-static -E LD_PRELOAD=/replay/print_replay.so -E K2_PR_PLAN=/replay/plan.txt \
  -E K2_PR_OUT=/replay/out.tsv /usr/bin/master-server' sh "$root" "$ROOTFS" "$QEMU" \
  > "$OUT/stdout.txt" 2> "$OUT/stderr.txt" && rc=0 || rc=$?
[ -f "$root/replay/out.tsv" ] || { echo "replay exit $rc and no record" >&2; exit 1; }
cp "$root/replay/out.tsv" "$OUT/out.tsv"
python3 -I tests/master_server/print_corpus.py --compare "$corpus" "$OUT/out.tsv" "$boot_first" "$boot_last" \
  "${compare_args[@]}" && crc=0 || crc=$?
echo "replay exit $rc, compare exit $crc"
[ "$rc" = 0 ] && [ "$crc" = 0 ]
