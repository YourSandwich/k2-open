#!/bin/bash
# Builds libcrealitycloud.so, compiled and linked as stock's was: gcc 8.3, the libraries of the stock image (tools/stock_image.sh) in
# stock's order. Server names and keys come out of that image too (stock_data.tsv).
# Before the first run: tests/master_server/headers.sh.
# usage: programs/cloud/build.sh OUT      the library is OUT/libcrealitycloud.so
set -euo pipefail
[ $# = 1 ] || { sed -n '5s/^# //p' "$0" >&2; exit 2; }
OUT=$(realpath -m -- "$1")
cd "$(dirname -- "$0")/../.."
sources=(crealityCloud.cpp cloudInfo/{serverInfo,cloudParam,tbInfo,userInfo}.cpp cloudManager/{cloudManager,cloudUpgrade,commondProc,attributeProc}.cpp
  cloudTools/{cloudCurl,cloudMqttServer,httpServer,uploadLog,uploadVideo,uploadFile,cloudDownload,Crc64,Base64}.cpp)
libraries=(libfmtlog-wrapper.so libfmtlog.so libfmt.so.11 libjson-c.so.5 libpaho-mqtt3a.so.1 libpaho-mqtt3c.so.1 libcurl.so.4 libssl.so.1.1
  libcrypto.so.1.1 libqrencode.so.4 libpng16.so.16 libalibabacloud-oss-cpp-sdk.so libvod_sdk.so.3.0.0 liboss_c_sdk.so.3.0.0 libjsoncpp.so.24
  libmxml.so.1 libuuid.so.1 libapr-1.so.0 libcrypt.so.1 libpthread.so.0 libdl.so.2 libaprutil-1.so.0 librt.so.1)
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
mkdir -p "$OUT/obj"
K2_MS_PROGRAM=cloud tests/master_server/build.sh "$OUT/obj" "${sources[@]/#/programs/cloud/src/}" > "$OUT/compile.log"
objects=()
for s in "${sources[@]}"; do s=${s##*/}; objects+=("${s%.*}.o"); done
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 1g -v "$OUT":/out -v "$ROOTFS":/rootfs:ro -v "$PWD":/src:ro -w /out/obj \
  "$COMPILER" sh -euc '
    own() { gcc-8 -print-file-name="$1"; }
    gcc-8 -c -o crtbeginS.o /src/programs/fmtlog/crtbeginS.S
    gcc-8 -c -DPART=2 -o stat.o /src/programs/master_server/start/nonshared.S
    "$(gcc-8 -print-prog-name=ar)" rcs stat.a stat.o
    # The older linker of stock exports seven names for the ends of the data; this one only provides them when they are used.
    rules="-shared -z relro -z now --hash-style=sysv"
    $(gcc-8 -print-prog-name=ld) $rules --verbose | sed "1,/^=====/d; /^=====/,\$d
      s/PROVIDE (\(_edata\|_end\|__end__\|__bss_start\|__bss_start__\|_bss_end__\|__bss_end__\) = \.)/\1 = ./g" > shared.ld
    g++-8 -shared -nostartfiles -T shared.ld -o /out/libcrealitycloud.so \
      -Wl,-z,relro,-z,now,--hash-style=sysv,--no-as-needed,--build-id=none,--disable-new-dtags,--strip-all,--exclude-libs,stat.a \
      -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib -L /rootfs/lib -L /rootfs/usr/lib \
      "$(own crti.o)" crtbeginS.o "$@" -l:libstdc++.so.6 -l:libm.so.6 -l:libgcc_s.so.1 -l:libc.so.6 stat.a "$(own crtendS.o)" "$(own crtn.o)"' sh "${objects[@]}" "${libraries[@]/#/-l:}"
echo "$OUT/libcrealitycloud.so"
