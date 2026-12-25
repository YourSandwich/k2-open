#!/bin/bash
# Builds one of the camera programs or libraries, compiled and linked as stock's was: gcc 8.3, position-independent, the libraries of the
# stock image (tools/stock_image.sh) in stock's order.
# Before the first run: tests/master_server/headers.sh, for webrtc also programs/camera/headers.sh.
# usage: programs/camera/build.sh PART OUT      PART is one of those below; the file is OUT/PART or OUT/PART.so
set -euo pipefail
[ $# = 2 ] || { sed -n '5s/^# //p' "$0" >&2; exit 2; }
part=$1 OUT=$(realpath -m -- "$2")
cd "$(dirname -- "$0")/../.."
now= # set where a library was linked to be resolved at its start and has no folder
runpath=0 # the length of the folder a program was linked with: Creality wiped it from the finished file and left its place
case $part in
  libshm) sources=(libshm/shm.c) libraries=(librt.so.1 libpthread.so.0) ;;
  capture) sources=(capture/capture.c) libraries=(libshm.so librt.so.1 libpthread.so.0) runpath=177 ;;
  ai_capture | libai_capture)
    sources=(ai_capture/ai_snapshot.c common/ai_image.c ai_capture/{raw_stream_parser,decode_h264,g2d_interface,mem_interface,nv21_to_bmp}.c)
    libraries=(libshm.so librt.so.1 libpthread.so.0 libMemAdapter.so libvdecoder.so libvideoengine.so libcdc_base.so libCrLog.so libuapi.so libjpeg.so.62)
    runpath=177 ;;
  cam_app)
    sources=(cam_app/allwinner_video.cpp common/cam_support.c cam_app/{timelapse.c,h264_sps.cpp} common/{local_socket,ai_image}.c)
    libraries=(libpthread.so.0 libshm.so libCrLog.so libjson-c.so.5 libdelivery.so librt.so.1 libstdc++.so.6 libm.so.6 libgcc_s.so.1) runpath=177 ;;
  cam_sub_app)
    sources=(cam_sub_app/allwinner_sub_video.c common/{cam_support,ai_image}.c)
    libraries=(libpthread.so.0 libshm.so libCrLog.so libjson-c.so.5 librt.so.1) runpath=177 ;;
  libdelivery)
    sources=(libdelivery/{deliveryOperation/{subscribe,publish,delivery}Manager,deliveryStation/deliveryStation,localData/dataProcess}.cpp
      libdelivery/{localSocket/{localSocket,localServer,socketTest},timer/{timerManager,deliveryTimer}}.cpp)
    libraries=(libfmtlog-wrapper.so libfmtlog.so libfmt.so.11 libpthread.so.0 librt.so.1 libstdc++.so.6 libm.so.6 libgcc_s.so.1) now=1 ;;
  webrtc | webrtc_local)
    main=webrtc_video
    [ "$part" = webrtc ] || main=webrtc_video_local
    sources=(webrtc/{"$main.cpp",h264_packetizer.c} common/local_socket.c webrtc/signaling_{mqtt,websockets}.c)
    libraries=(libglib-2.0.so.0 libgobject-2.0.so.0 libssl.so.1.1 libcrypto.so.1.1 libnice.so.10 libsrtp2.so.1 libpthread.so.0 libwebsockets.so.19
      libcjson.so.1 libCrLog.so libdelivery.so librt.so.1 libstdc++.so.6 libm.so.6 libgcc_s.so.1) runpath=177
    objects=("$main" h264_{packetizer,parser} local_socket media_stream peer_connection rtcp_packet rtp_packet session_description
      signaling{,_http,_mqtt,_observer,_websockets} utils dtls_transport nice_agent_bio
      rtp-{payload,vp8-unpack,mp4v-es-unpack,ps-unpack,mpeg1or2es-unpack,av1-pack,h264-unpack,packet,profile,h264-pack,ts-pack,av1-unpack,payload-helper}
      rtp-{h265-pack,mpeg4-generic-pack,unpack,pack,ts-unpack,vp9-pack,vp9-unpack,h265-unpack,mp4a-latm-pack,mpeg4-generic-unpack,vp8-pack}
      rtp-{mp4v-es-pack,mpeg1or2es-pack,mp4a-latm-unpack}) ;;
  cam_util)
    sources=(cam_util/{cam_util,error,hid_ota,t31_camera,SonixCamera,sonix_device}.c)
    dfu=({dfuse,suffix,prefix,dfu_file,dfu_util,dfuse_mem,main,quirks,dfu,dfu_load}.o) # dfu-util 0.10, linked behind hid_ota.o
    libraries=(librt.so.1 libpthread.so.0 libusb-1.0.so.0) now=1 ;;
  *) echo "no camera part $part" >&2; exit 2 ;;
esac
. tests/harness/rootfs.sh
. tests/harness/header_stamp.sh
. klipper/toolchain/chelper/cross/image.sh
HEADERS=$(realpath -m "${K2_MS_HEADERS:-$HOME/.cache/k2-open/ms_headers}")
file=$part
[[ $part != lib* ]] || file=$part.so
mkdir -p "$OUT/obj"
K2_MS_PROGRAM=$part tests/master_server/build.sh "$OUT/obj" "${sources[@]/#/programs/camera/}" > "$OUT/compile.log" 2>&1 ||
  { cat "$OUT/compile.log" >&2; exit 2; }
if [[ $part == webrtc* ]]; then # libpeer and media-server's RTP library, as headers.sh has them
  built_in= fetched=()
  for o in "${objects[@]}"; do
    for f in libpeer/src libpeer/examples/video_on_demand media-server/librtp/payload media-server/librtp/source; do
      [ ! -f "$HEADERS/webrtc/$f/$o.c" ] || [ "$o" = h264_packetizer ] || fetched+=("$f/$o.c")
    done
  done
  program=$part OUT=$OUT/obj . programs/camera/prepare.sh
  podman run --rm --arch "$COMPILER_ARCH" --network none -v "$HEADERS":/headers:ro -v "$PWD":/src:ro -v "$OUT/obj":/out -w /headers/webrtc \
    -e BUILT_IN="$built_in" "$COMPILER" sh -euc '
      own="-I /src/programs/camera/webrtc -I /src/programs/services/libCrLog -I /src/programs/master_server/include"
      for h in glib libnice/agent libnice libsrtp/include libsrtp/crypto/include media-server/librtp/include media-server/librtp/payload httpserver cJSON \
        libpeer/src; do own="$own -I $h"; done
      for f in "$@"; do
        case $f in
          libpeer/src/*) flags="-Os -fno-pie -DNDEBUG -fmacro-prefix-map=libpeer/src/=$BUILT_IN" ;;
          libpeer/*) flags="-O0 -fPIC" ;;
          *) flags="-Os -fPIE -DDEBUG -fmacro-prefix-map=media-server/librtp/=" ;;
        esac
        gcc-8 $flags -fno-caller-saves -D_FORTIFY_SOURCE=2 -mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon -w $own -I /headers \
          -c -o "/out/$(basename "$f" .c).o" "$f"
      done' sh "${fetched[@]}"
  objects=("${objects[@]/%/.o}")
else
  objects=()
  for s in "${sources[@]}"; do s=${s##*/}; objects+=("${s%.*}.o"); done
fi
# h264_sps.cpp is not Creality's code (docs/origins.md). So that the file can be compared as a whole, theirs comes from your image in its place;
# K2_OWN_PARTS=yes takes ours. tests/camera/h264_sps/check.sh compares what the two do.
if [ "$part" = cam_app ] && [ -z "${K2_OWN_PARTS:-}" ]; then
  python3 -I tools/image_part.py "$ROOTFS/usr/bin/cam_app" "$OUT/obj/h264_sps.o" --text 0x176f0-0x198f4 --rodata 0x1c298-0x1c2b6 --bss 12,4 \
    --name _Z21h264_clear_sps_timingPhj=0x17e40 --got _ZNSt6vectorIiSaIiEED1Ev=0x189a0
fi
if [ "$part" = cam_util ]; then
  objects=("${objects[@]:0:3}" "${dfu[@]}" "${objects[@]:3}")
  rm -rf -- "${OUT:?}/dfu-util"
  programs/camera/cam_util/fetch.sh "$OUT/dfu-util"
fi
files=()
for l in "${libraries[@]}"; do [ -f "$ROOTFS/lib/$l" ] && files+=("$ROOTFS/lib/$l") || files+=("$ROOTFS/usr/lib/$l"); done
: > "$OUT/obj/exports" # a library exports all its globals anyway
[[ $part == lib* || $part == cam_util ]] || python3 -I programs/camera/older_linker.py exports "${objects[@]/#/$OUT/obj/}" "${files[@]}" > "$OUT/obj/exports"
podman run --rm --arch "$COMPILER_ARCH" --network none -v "$OUT":/out -v "$ROOTFS":/rootfs:ro -v "$PWD":/src:ro -v "$HEADERS":/headers:ro -w /out/obj \
  -e RUNPATH_LENGTH="$runpath" -e NOW="$now" "$COMPILER" sh -euc '
    part=$1; shift
    folder=${NOW:+-Wl,-z,now}
    [ "$RUNPATH_LENGTH" = 0 ] || folder="-Wl,-z,now,-rpath,$(printf "%${RUNPATH_LENGTH}s" | tr " " X)"
    own() { gcc-8 -print-file-name="$1"; }
    link() {
      gcc-8 -nostartfiles -Wl,-z,relro,--hash-style=sysv,--no-as-needed,--build-id=none,--disable-new-dtags,--strip-all \
        -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib -L /rootfs/lib -L /rootfs/usr/lib "$@"
    }
    for n in 1 2 3 4; do gcc-8 -c -DPART=$n -o "start$n.o" /src/programs/master_server/start/nonshared.S; done
    "$(gcc-8 -print-prog-name=ar)" rcs start.a start[1-4].o # each only where it is used
    if [ "$part" = cam_util ]; then
      cpu="-mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon"
      for s in ../dfu-util/*.c; do
        n=$(basename "$s" .c)
        gcc-8 -Os -fno-caller-saves -D_FORTIFY_SOURCE=2 -fno-pie $cpu -w -DHAVE_UNISTD_H -DHAVE_NANOSLEEP -DHAVE_ERR "-Dmain=dfu_${n}_main" \
          -I ../dfu-util -I /headers -c -o "$n.o" "$s"
      done
      gcc-8 $cpu -I /headers/gcc -DL_aeabi_uldivmod -c -o divide1.o /headers/gcc/lib1funcs.S
      gcc-8 $cpu -I /headers/gcc -DL_dvmd_lnx -c -o divide2.o /headers/gcc/lib1funcs.S
      gcc-8 $cpu -I /headers/gcc -Os -w -DIN_LIBGCC2 -DL_udivmoddi4 -DLIBGCC2_UNITS_PER_WORD=4 -DMIN_UNITS_PER_WORD=4 -c -o divide3.o /headers/gcc/libgcc2.c
      set -- "$@" divide1.o divide2.o divide3.o
    fi
    case $part in
      lib*)
        gcc-8 -c -o crtbeginS.o /src/programs/fmtlog/crtbeginS.S
        # The older linker of stock exports seven names for the ends of the data; this one only provides them when they are used.
        rules="-shared -z relro ${folder:+-z now} --hash-style=sysv"
        $(gcc-8 -print-prog-name=ld) $rules --verbose | sed "1,/^=====/d; /^=====/,\$d
          s/PROVIDE (\(_edata\|_end\|__end__\|__bss_start\|__bss_start__\|_bss_end__\|__bss_end__\) = \.)/\1 = ./g" > shared.ld
        link -shared $folder -Wl,--exclude-libs,start.a -T shared.ld -o "/out/$part.so" "$(own crti.o)" crtbeginS.o "$@" -l:libc.so.6 start.a "$(own crtendS.o)" "$(own crtn.o)" ;;
      *)
        for name in crt1 crtbegin; do gcc-8 -c -o "$name.o" "/src/programs/master_server/start/$name.S"; done
        link -no-pie $folder $([ ! -s exports ] || echo -Wl,--dynamic-list=exports) -o "/out/$part" \
          crt1.o "$(own crti.o)" crtbegin.o "$@" -l:libc.so.6 start.a "$(own crtend.o)" "$(own crtn.o)" ;;
    esac' sh "$part" "${objects[@]}" "${libraries[@]/#/-l:}"
[ "$runpath" = 0 ] || python3 -I programs/camera/older_linker.py names "$OUT/$file" "$OUT/obj/exports"
echo "$OUT/$file"
