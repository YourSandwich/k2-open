#!/bin/bash
# Link the objects build.sh made (with the stock image given, for the key table) into our RFID app image: ld.lld with
# rfd0.ld, a raw binary, then ../app_header.py writes the tag and fills the header's CRC and size. Writes rfd0.elf,
# rfd0.map and rfd0_010_G21-<tag>.bin, the name stock's update selection reads (notes/protocol/flashing.md).
# <tag> is stock's rfd0_000_010 unless given; rfd0_901_010 serves only the power-on write's need rule ((i) (2)).
# usage: firmware/rfid/link.sh <out dir> [tag]
set -euo pipefail
out=${1:?usage: link.sh <out dir> [tag]}
tag=${2:-rfd0_000_010}
here=$(cd -- "$(dirname -- "$0")" && pwd)
[ -e "$out/tag_keys.o" ] || { echo "link.sh: $out/tag_keys.o missing: run build.sh with the stock image" >&2; exit 2; }
ld.lld --version
ld.lld -T "$here/rfd0.ld" -Map "$out/rfd0.map" -o "$out/rfd0.elf" "$out"/*.o
llvm-objcopy -O binary "$out/rfd0.elf" "$out/rfd0_linked.bin"
# The board has 0xD000 bytes for the app.
python3 -I "$here/../app_header.py" write "$out/rfd0_linked.bin" "$out/rfd0_010_G21-$tag.bin" 0xD000 "$tag"
