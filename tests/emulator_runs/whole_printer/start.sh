#!/bin/sh
# Userland hook of the whole printer (K2_BOOT_API, tests/emulator/options.md): scene.py does everything once klippy's socket is open.
# usage: start.sh start | stop
[ "$1" = start ] || exit 0
exec /usr/bin/python3 /userland/scene.py /out/scene
