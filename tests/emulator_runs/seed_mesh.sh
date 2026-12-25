#!/bin/bash
# A printer's own config for a print, made at run time and never committed (it holds unit data), for K2_BOOT_CONFIG:
# stock F008's config files, with printer.cfg built as stock's update_config builds one
# (/etc/init.d/klipper:79-83): stock's, a newline, then the unit's SAVE_CONFIG header and its [bed_mesh default]
# section alone. stock's copy_config keeps it unchanged (equal versions; run sm_1), and the first print takes the
# section alone. stock's copy_config keeps it unchanged (equal versions), and the first print takes the
# usage: tests/emulator_runs/seed_mesh.sh <unit printer.cfg> <new dir>
set -euo pipefail
stock=${K2_ROOTFS:-$HOME/k2-firmware/1.1.8.0/rootfs}/usr/share/klipper/config/F008_CR0CN240319C13
[ ! -e "$2" ] || { echo "$2 exists" >&2; exit 2; }
grep -q '^#\*# \[bed_mesh default\]$' "$1" || { echo "no [bed_mesh default] in $1" >&2; exit 2; }
mkdir "$2"
cp -p "$stock"/*.cfg "$2"/
{ echo; sed -n '/^#\*# <-* SAVE_CONFIG -*>$/,/^#\*#$/p' "$1"; sed -n '/^#\*# \[bed_mesh default\]$/,/^#\*#$/p' "$1"; } \
  >> "$2/printer.cfg"
sha256sum "$2/printer.cfg"
