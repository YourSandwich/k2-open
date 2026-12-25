#!/bin/bash
# Builds one of the AI programs or their library, compiled and linked as stock's was: gcc 8.3, the libraries of the stock image
# (tools/stock_image.sh) in stock's order.
# Before the first run: tests/master_server/headers.sh, tests/ai/headers.sh, tests/ai/ncnn.sh.
# usage: programs/ai/build.sh PART OUT      PART is libncnn_yolov5, ai_engine, detection, yolo_attention or EMdetection; the file is OUT/PART or OUT/PART.so
set -euo pipefail
[ $# = 2 ] || { sed -n '5s/^# //p' "$0" >&2; exit 2; }
part=$1 OUT=$(realpath -m -- "$2")
cd "$(dirname -- "$0")/../.."
opencv() { printf 'libopencv_%s.so.4.1 ' "$@"; }
archives=
before=() # libraries that the linker meets ahead of the objects: that decides the order of the names in .dynstr
case $part in
  libncnn_yolov5)
    sources=(ncnn_yolov5/{yolov5,gcode_rect,decide,data_tracker,file_utils,image_utils,platform_det,platform_seg}.cpp)
    before=(-l:librt.so.1 -l:libpthread.so.0)
    archives="-l:libopencv_videoio.so.4.1 -l:libopencv_ximgproc.so.4.1 -l:libjsoncpp.so.24 -l:libminizip.so.1 /headers/ncnn/lib/libncnn.a"
    libraries="libcurl.so.4 $(opencv imgcodecs calib3d features2d imgproc flann core) libgomp.so.1" ;;
  ai_engine)
    sources=(ai_engine/util/{base64,file_util,string_util,system_util,signal_util,md5,checksum,json_util}.cpp ai_engine/{main,detector}.cpp ai_engine/cflags/cflags.c
      ../camera/common/cam_support.c) # the table of cameras, which nothing here reads
    archives=filesystem.a # made below
    libraries="libpthread.so.0 libdl.so.2 librt.so.1 libgomp.so.1 libncnn_yolov5.so $(opencv imgcodecs core imgproc) libai_capture.so" ;;
  detection | yolo_attention)
    sources=("$part/$part.cpp")
    [ "$part" = detection ] || archives=/headers/ncnn/lib/libncnn.a
    before=(-l:librt.so.1 -l:libpthread.so.0)
    libraries="libncnn_yolov5.so $(opencv videoio ximgproc imgcodecs calib3d features2d imgproc flann core)
      libgomp.so.1 libjsoncpp.so.24 libminizip.so.1 libcurl.so.4" ;;
  EMdetection)
    sources=(EMdetection/{em_detection,dbscan}.cpp)
    libraries="librt.so.1 libpthread.so.0 $(opencv gapi aruco bioinspired ccalib dnn_objdetect dnn_superres fuzzy hfs img_hash \
      line_descriptor plot quality reg rgbd saliency structured_light surface_matching xfeatures2d ximgproc highgui videoio datasets \
      text dnn phase_unwrapping ml calib3d features2d flann imgcodecs imgproc core)" ;;
  *) echo "no AI part $part" >&2; exit 2 ;;
esac
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
HEADERS=$(realpath -m -- "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
mkdir -p "$OUT/obj"
K2_MS_PROGRAM=$part tests/master_server/build.sh "$OUT/obj" "${sources[@]/#/programs/ai/}" > "$OUT/compile.log"
objects=()
for s in "${sources[@]}"; do s=${s##*/}; objects+=("${s%.*}.o"); done
if [ "$part" = EMdetection ]; then # a class that fits lines and that nothing calls: its source has no licence, so it comes from your image
  python3 -I tools/image_part.py "$ROOTFS/usr/bin/EMdetection" "$OUT/obj/line_fit.o" --text 0x33220-0x3a288 --rodata 0x3b458-0x3b4f8 --data 0x4f040-0x4f044 --bss 16,8
  objects+=(line_fit.o)
fi
read -ra libraries <<< "$(tr '\n' ' ' <<< "$libraries") libstdc++.so.6 libm.so.6 libgcc_s.so.1 libc.so.6"
: > "$OUT/obj/exports"
if [ "$part" = ai_engine ]; then
  filesystem=({dir,ops,path,std-dir,std-ops,std-path}.o) # GCC's own, with the switches of Creality's compiler
  podman run --rm --arch "$COMPILER_ARCH" --network none --memory 2g -v "$OUT/obj":/out -v "$HEADERS/gcc-filesystem":/src:ro -w /out "$COMPILER" sh -euc '
    for o in "$@"; do
      g++-8 -std=gnu++17 -Os -fno-caller-saves -fPIC -ffunction-sections -fdata-sections \
        -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -c -o "$o" "/src/${o%.o}.cc"
    done
    rm -f filesystem.a
    "$(gcc-8 -print-prog-name=ar)" rcs filesystem.a "$@"' sh "${filesystem[@]}"
  files=("${objects[@]/#/$OUT/obj/}" "${filesystem[@]/#/$OUT/obj/}")
  for l in "${libraries[@]}"; do [ -f "$ROOTFS/lib/$l" ] && files+=("$ROOTFS/lib/$l") || files+=("$ROOTFS/usr/lib/$l"); done
  python3 -I programs/camera/older_linker.py exports "${files[@]}" > "$OUT/obj/exports"
fi
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 2g -v "$OUT":/out -v "$ROOTFS":/rootfs:ro -v "$PWD":/src:ro \
  -v "$HEADERS":/headers:ro -w /out/obj "$COMPILER" sh -euc '
    part=$1; shift
    own() { gcc-8 -print-file-name="$1"; }
    link() {
      gcc-8 -nostartfiles -nodefaultlibs -Wl,-z,relro,-z,now,--hash-style=sysv,--no-as-needed,--build-id=none,--disable-new-dtags,--strip-all \
        -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib -L /rootfs/lib -L /rootfs/usr/lib "$@"
    }
    for n in 1 2 3 4; do gcc-8 -c -DPART=$n -o "start$n.o" /src/programs/master_server/start/nonshared.S; done
    "$(gcc-8 -print-prog-name=ar)" rcs start.a start[1-4].o # each only where it is used
    case $part in
      lib*)
        gcc-8 -c -o crtbeginS.o /src/programs/fmtlog/crtbeginS.S
        # The older linker of stock exports seven names for the ends of the data; this one only provides them when they are used.
        rules="-shared -z relro -z now --hash-style=sysv"
        $(gcc-8 -print-prog-name=ld) $rules --verbose | sed "1,/^=====/d; /^=====/,\$d
          s/PROVIDE (\(_edata\|_end\|__end__\|__bss_start\|__bss_start__\|_bss_end__\|__bss_end__\) = \.)/\1 = ./g" > shared.ld
        link -shared -T shared.ld -Wl,-Bsymbolic-functions,--exclude-libs,start.a,-soname,"$part.so" -o "/out/$part.so" "$(own crti.o)" crtbeginS.o "$@" \
          -lgcc start.a "$(own crtendS.o)" "$(own crtn.o)" ;;
      *)
        for name in crt1 crtbegin; do gcc-8 -c -o "$name.o" "/src/programs/master_server/start/$name.S"; done
        # ai_engine was linked with a folder of 177 characters for libraries, which Creality emptied later.
        link -no-pie $([ ! -s exports ] || echo "-Wl,--dynamic-list=exports,-rpath,$(printf "%177s" | tr " " X)") -o "/out/$part" \
          crt1.o "$(own crti.o)" crtbegin.o "$@" start.a "$(own crtend.o)" "$(own crtn.o)" ;;
    esac' sh "$part" "${before[@]}" "${objects[@]}" $archives "${libraries[@]/#/-l:}"
[ "$part" != ai_engine ] || python3 -I programs/camera/older_linker.py names "$OUT/$part" "$OUT/obj/exports"
[[ $part != lib* ]] || part=$part.so
echo "$OUT/$part"
