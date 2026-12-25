#!/bin/bash
# Starts a small service, app-server or web-server twice in stock's root filesystem, stock's program and then ours (their build.sh), gives both
# the same messages and compares what they log, send, open and run. Without a network, without an update file: every program
# that would play, flash or restart something is a stand-in that writes its command line down (inside.sh).
# usage: tests/services/start_diff.sh PROGRAM OUR_PROGRAM OUT [STOCK_PROGRAM]     exit 0 all alike, 1 something differs
# STOCK_PROGRAM: another file in the place of stock's, to see that a difference is found.
# K2_CLOUD=FILE: app-server of ours runs with this libcrealitycloud.so (programs/cloud/build.sh) instead of stock's.
set -euo pipefail
[ $# = 3 ] || [ $# = 4 ] || { echo "usage: $0 PROGRAM OUR_PROGRAM OUT [STOCK_PROGRAM]" >&2; exit 2; }
program=$1 ours=$(realpath -- "$2") OUT=$(realpath -m -- "$3")
cd "$(dirname -- "$0")/../.."
[[ $program = @(app|web)-server || ( $program != */* && -f programs/services/$program/sources.txt ) ]] || { echo "no programs/services/$program" >&2; exit 2; }
. tests/harness/rootfs.sh
stock=$ROOTFS/usr/bin/$program
[ -f "$stock" ] || stock=$ROOTFS/sbin/$program
stock=$(realpath -- "${4:-$stock}")

options=() more=()
case $program in
  mdns) options=(--cap-add NET_ADMIN) ;; # its scene makes a network card inside the container
  web-server) options=(--security-opt seccomp=tests/services/no_sync.json -v "$PWD/programs/master_server/SystemProto":/proto:ro) ;; # each upload ends with sync
  boot-play) options=(--security-opt seccomp=tests/services/no_sync.json) ;; # it calls sync() at its end, which would write out the whole PC
  app-server) # it calls sync too, and its scene has a made-up cloud, which needs a certificate: a new one each time
    mkdir -p "$OUT"
    openssl req -x509 -newkey rsa:2048 -nodes -days 2 -subj /CN=made-up -keyout "$OUT/cloud.pem" -out "$OUT/cloud.pem" 2> "$OUT/openssl.log"
    options=(--security-opt seccomp=tests/services/no_sync.json -v "$OUT/cloud.pem":/cloud.pem:ro)
    [ -z "${K2_CLOUD:-}" ] || more=(-v "$(realpath -- "$K2_CLOUD")":/usr/lib/libcrealitycloud.so:ro) ;;
esac

start() {
  local side=$1 file=$2
  shift 2
  rm -rf -- "${OUT:?}/$side"
  mkdir -p "$OUT/$side"
  podman run --rm --network none "${options[@]}" "$@" --memory 1g -v "$PWD/tests/services":/harness:ro -v "$file":/program:ro \
    -v "$OUT/$side":/out --rootfs "$ROOTFS:O" /bin/sh /harness/inside.sh "$program" > "$OUT/$side/console" 2>&1
}
start stock "$stock" & first=$!
start ours "$ours" "${more[@]}" & second=$!
rc=0
wait "$first" || rc=2
wait "$second" || rc=2
[ $rc = 0 ] || { tail -n 5 "$OUT"/*/console >&2; exit $rc; }
python3 -I tests/services/reduce.py "$OUT/stock" "$OUT/ours"
for what in log messages commands files; do
  [ -f "$OUT/ours/$what" ] || continue # a program without a log
  if diff -u --label "stock/$what" --label "ours/$what" "$OUT/stock/$what" "$OUT/ours/$what"; then
    echo "$program: same $what, $(wc -l < "$OUT/ours/$what") lines"
  else rc=1; fi
done
exit $rc
