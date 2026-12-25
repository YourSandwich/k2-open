#!/bin/bash
# The Klipper part for build.sh: the six modules, the C library, and the firmware of the main and nozzle board, into OUT as they lie under
# usr/share/klipper on the printer. Needs what tools/needs.sh asks for and Creality's image in K2_ROOTFS.
# usage: tools/build_klipper.sh OUT
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(realpath -m -- "$1")
cache=${K2_CACHE:-$HOME/.cache/k2-open}

fetch() { [ -f "$1" ] || { curl -fsSL -o "$1.part" "$2" && mv -- "$1.part" "$1"; }; }

echo "== modules"
mkdir -p "$cache/cython/src"  # klipper/toolchain/cython_build.sh checks the sums of both archives
fetch "$cache/cython/src/Cython-0.29.21.tar.gz" https://files.pythonhosted.org/packages/source/C/Cython/Cython-0.29.21.tar.gz
fetch "$cache/cython/src/Python-3.9.12.tar.xz" https://www.python.org/ftp/python/3.9.12/Python-3.9.12.tar.xz
# the first one alone, it makes the container and unpacks the archives; the others side by side, the largest takes the most time
klipper/toolchain/cython_build.sh klipper/modules/serial_485_wrapper.py
running=()
for module in motor_control box filament_rack prtouch_v3; do
  klipper/toolchain/cython_build.sh "klipper/modules/${module}_wrapper.py" & running+=($!)
done
klipper/toolchain/cython_build.sh klipper/modules/mymodule/move.pyx mymovie & running+=($!)
for job in "${running[@]}"; do wait "$job" || { wait; exit 1; }; done
for module in serial_485 motor_control box filament_rack prtouch_v3; do
  install -Dm755 "$cache/cython/${module}_wrapper.cpython-39.so" -t "$out/klippy/extras"
done
install -Dm755 "$cache/cython/mymovie.cpython-39.so" -t "$out/klippy/mymodule"

echo "== C library"
podman image exists localhost/k2-chelper-buster || podman build --arch arm -t localhost/k2-chelper-buster klipper/toolchain/chelper
klipper/chelper/build.sh "$cache/chelper"
install -Dm755 "$cache/chelper/c_helper.so" -t "$out/klippy/chelper"

echo "== main and nozzle board, each compared with Creality's image"
work=$cache/boards # stays with its logs when a board does not build
rm -rf -- "${work:?}"
mkdir "$work"
for board in mcu0_140 noz0_130; do
  firmware/main_and_nozzle/build.sh --ours "$board" "$work/$board" || [ $? = 1 ] # not the same: build.sh decides whether that is an error
  install -Dm644 "$work/$board/tree/out/${board}"_*.bin -t "$out/fw/F008"
done
rm -rf -- "${work:?}"
