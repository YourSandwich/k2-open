#!/bin/sh
# Scripted G-code hook of tests/emulator's API mode (K2_BOOT_API, tests/emulator/options.md): run.sh's input file, read at
# /input.gcode, sent line by line through klippy's API socket by client.py, recorded in /out/userland/gcode.jsonl.
# usage: start.sh start | stop  (start returns once the script has run; stop has nothing to end)
[ "$1" = start ] || exit 0
mkdir -p /out/userland
# under K2_BOOT_SCALE (entry.sh) the script's ;@sleep and ;@timeout count klippy seconds
exec ${K2_BOOT_SCALE_ENV:+env $K2_BOOT_SCALE_ENV} /usr/bin/python3 /userland/client.py /tmp/klippy_uds \
    '/out/status-*-ready.json' /input.gcode /out/userland/gcode.jsonl
