#!/bin/bash
# Cuts one of Creality's print samples short for an emulated print: lines 1 to <last body line>, then the tail from
# <first tail line> on (END_PRINT and the settings, which metadata.py reads). Prints both sha256s. The result is
# Creality's file and stays out of here.
# usage: tests/emulator_runs/print_cut.sh <sample> <last body line> <first tail line> <new out file>
# For print_benchy.gcode: 3DBenchy_PLA_34m1s.gcode 59188 122035 (usr/share/klipper/gcodes/F008/, through its third T)
# gives
#   c3fdb3bbfc0b21a0ec714a9de2ad7536d6c103c3e3d6e930a611ee5733df9135
set -euo pipefail
[ ! -e "$4" ] || { echo "$4 exists" >&2; exit 2; }
{ head -n "$2" "$1"; tail -n +"$3" "$1"; } > "$4"
sha256sum "$1" "$4"
