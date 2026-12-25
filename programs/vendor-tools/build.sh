#!/bin/bash
# Builds one part of the chip maker's small tools from its published sources (fetch.sh), compiled and linked as Creality's files were.
# Before the first run: tools/stock_image.sh, whose libraries it links.
# usage: programs/vendor-tools/build.sh PART OUT      PART: ota-burnboot, tinymp3, libsetlbf, libuapi, libwirelesscom, libwifimg; OUT: the folder for the files. Exit 69: a source is missing
set -euo pipefail
[ $# = 2 ] || { sed -n '4s/^# //p' "$0" >&2; exit 2; }
part=$1 OUT=$(realpath -m -- "$2")
cd "$(dirname -- "$0")/../.."
case $part in ota-burnboot | tinymp3 | libsetlbf | libuapi | libwirelesscom | libwifimg) ;; *) echo "no part $part" >&2; exit 2 ;; esac
. tests/harness/rootfs.sh
. klipper/toolchain/chelper/cross/image.sh
SOURCES=$(realpath -m -- "${K2_VENDOR_SOURCES:-$HOME/.cache/k2-open/vendor-tools}")
mkdir -p "$OUT"
rm -rf -- "${OUT:?}/src" "${OUT:?}/obj" "${OUT:?}/gcc"
programs/vendor-tools/fetch.sh "$part" "$OUT/src"
programs/vendor-tools/fetch.sh gcc "$OUT/gcc"
mkdir "$OUT/obj"
# the empty files stand for headers of GCC's own build
for h in tconfig.h coretypes.h tm.h ieee754-sf.S; do : > "$OUT/gcc/$h"; done
echo '#include <stddef.h>' > "$OUT/gcc/tsystem.h"
echo '#include "bpabi-lib.h"' > "$OUT/gcc/libgcc_tm.h"
podman run --rm --arch "$COMPILER_ARCH" --network none --memory 1g -v "$PWD":/src:ro -v "$ROOTFS":/rootfs:ro -v "$SOURCES":/sources:ro \
  -v "$OUT":/out \
  -w /out/src "$COMPILER" sh -euc '
    cpu="-mcpu=cortex-a7 -mfpu=neon -mfloat-abi=hard -marm -march=armv7ve+neon"
    gcc="-I /out/gcc -I /out/gcc/libgcc -I /out/gcc/libgcc/config/arm -I /out/gcc/include"
    size="-Os -fno-caller-saves -D_FORTIFY_SOURCE=2"
    cc() { gcc-8 $cpu -w "$@"; }
    objects() { # FLAGS SOURCE...: each into /out/obj, all at once
      flags=$1 jobs=; shift
      for s in "$@"; do o=${s##*/}; cc $flags -c -o "/out/obj/${o%.c}.o" "$s" & jobs="$jobs $!"; done
      for j in $jobs; do wait "$j"; done
    }
    own() { gcc-8 -print-file-name="$1"; }
    link() {
      gcc-8 -nostartfiles -nodefaultlibs -Wl,-z,relro,-z,now,--hash-style=sysv,--no-as-needed,--build-id=none,--disable-new-dtags,--strip-all \
        -Wl,-rpath-link=/rootfs/lib:/rootfs/usr/lib -L /out -L /rootfs/lib -L /rootfs/usr/lib "$@"
    }
    start=/src/programs/master_server/start
    cd /out/obj
    gcc-8 -c -o crtbeginS.o /src/programs/fmtlog/crtbeginS.S
    for name in crt1 crtbegin; do gcc-8 -c -o "$name.o" "$start/$name.S"; done
    for n in 1 2 3 4; do gcc-8 -c -DPART=$n -o "start$n.o" "$start/nonshared.S"; done
    # GCC has the division of integers without the instruction; stock has it in ARM code, Debian in Thumb.
    for f in divsi3 udivsi3 dvmd_lnx aeabi_ldivmod aeabi_uldivmod; do cc $gcc -DL_$f -c -o "$f.o" /out/gcc/libgcc/config/arm/lib1funcs.S; done
    cc $gcc -Os -fexceptions -DIN_LIBGCC2 -DL_udivmoddi4 -DLIBGCC2_UNITS_PER_WORD=4 -DMIN_UNITS_PER_WORD=4 -c -o udivmoddi4.o /out/gcc/libgcc/libgcc2.c
    ar=$(gcc-8 -print-prog-name=ar) # of an archive the linker takes what is asked for
    "$ar" rcs start.a start[1-4].o
    "$ar" rcs divide.a divsi3.o udivsi3.o aeabi_ldivmod.o aeabi_uldivmod.o dvmd_lnx.o udivmoddi4.o
    # The older linker of stock exports seven names for the ends of the data; this one only provides them when they are used.
    rules="-shared -z relro -z now --hash-style=sysv"
    $(gcc-8 -print-prog-name=ld) $rules --verbose | sed "1,/^=====/d; /^=====/,\$d
      s/PROVIDE (\(_edata\|_end\|__end__\|__bss_start\|__bss_start__\|_bss_end__\|__bss_end__\) = \.)/\1 = ./g" > shared.ld
    library() { # FILE ARG...
      file=$1; shift
      link -shared -T shared.ld -Wl,--exclude-libs,ALL -o "/out/$file" "$(own crti.o)" crtbeginS.o "$@" divide.a -l:libc.so.6 start.a "$(own crtendS.o)" "$(own crtn.o)"
    }
    program() { # FILE ARG...
      file=$1; shift
      link -no-pie -o "/out/$file" crt1.o "$(own crti.o)" crtbegin.o "$@" divide.a -l:libc.so.6 start.a "$(own crtend.o)" "$(own crtn.o)"
    }
    # Their Makefiles name the libraries before the objects, which decides the order of the names in .dynstr.
    threads="-l:librt.so.1 -l:libpthread.so.0"
    cd /out/src
    case $1 in
      tinymp3)
        sound="-I . -I libplayer -I libplayer/libaudio -I include"
        objects "$size $sound -fPIC" libplayer/mp3player.c libplayer/linklist.c libplayer/libaudio/ao_alsa.c libplayer/libaudio/audio.c \
          libplayer/libaudio/ao_alsa_amixer.c
        objects "$size $sound -fPIC" tinyplayer.c
        # Stock has this part from a library made with another compiler, Linaro GCC 6.4.
        /sources/gcc-linaro-6.4.1-2017.11-x86_64_arm-linux-gnueabihf/bin/arm-linux-gnueabihf-gcc -Os -marm -march=armv7-a -mtune=cortex-a7 -mfpu=neon -mfloat-abi=hard -fPIC -Wall -Wextra -Werror \
          -I libplayer -c -o /out/obj/audio_gain.o /src/programs/vendor-tools/audio_gain.c
        cd /out/obj
        system="$threads -l:libdl.so.2 -l:libm.so.6"
        library libtinymp3.so $system mp3player.o linklist.o ao_alsa.o audio.o ao_alsa_amixer.o audio_gain.o
        echo "{ thread1; };" > exports # the older linker exports a name whose address is taken from the table of addresses
        program tinyplayer -Wl,--dynamic-list=exports tinyplayer.o -l:libtinymp3.so $system -l:libasound.so.2 -l:libmad.so.0 ;;
      ota-burnboot)
        # The Makefile of this library passes no switches on: it is built without optimisation.
        objects -fPIC BurnNandBoot.c BurnSpinor.c BurnSdBoot.c OTA_BurnBoot.c Utils.c
        objects "$size -fno-pie" ota-burnboot0.c ota-burnuboot.c
        cd /out/obj
        library libota-burnboot.so $threads BurnNandBoot.o BurnSpinor.o BurnSdBoot.o OTA_BurnBoot.o Utils.o
        for p in ota-burnboot0 ota-burnuboot; do program $p -l:libota-burnboot.so $threads $p.o; done ;;
      libsetlbf)
        objects "$size -fPIC" service/setlbf.c
        cd /out/obj
        library libsetlbf.so -Wl,-soname,libsetlbf.so $threads setlbf.o ;;
      libuapi)
        objects "$size -fPIC -D__SUNXI_DISPLAY2__ -DCONF_KERNEL_VERSION_5_4 -DCONF_KERNEL_IOMMU -I include -I include/video" ion_alloc.c yuv_rotate.c videoOutPort.c
        cd /out/obj
        library libuapi.so $threads ion_alloc.o yuv_rotate.o videoOutPort.o ;;
      libwirelesscom)
        objects "$size -fPIC -DOS_NET_LINUX_OS -I api_action -I os -I os/linux -I tracing" api_action/*.c tracing/*.c os/linux/*.c
        cd /out/obj
        library libwirelesscom.so $threads -l:libz.so.1 -l:libm.so.6 -l:libdl.so.2 api_action.o log_parse_cmd.o log_core.o log_backend_hub.o log_queue_block.o \
          log_worker.o sync_notify.o queue.o ring_buff.o mutex.o sem.o thread.o ;;
      libwifimg)
        l=src/os/linux
        objects "$size -fPIC -pthread -DOS_NET_LINUX_OS -DSUPPORT_STA_MODE -DSUPPORT_AP_MODE -DSUPPORT_LINKD -DDEFAULT_DEBUG_LV_INFO -I include -I include/os -I include/os/linux \
          -I api_action -I os -I os/linux" src/wifimg.c src/wmg_common.c src/log/wifi_log.c src/wmg_sta.c $l/udhcpc.c $l/event.c $l/linux_sta.c $l/linux_common.c \
          $l/scan.c $l/utils.c $l/linux_get_config.c src/linkd.c src/wmg_ap.c $l/linux_ap.c $l/linkd/linkd_softap/linkd_softap.c
        cd /out/obj
        # The two files that speak to wpa_supplicant and hostapd come from the finished library that the chip maker publishes beside the sources.
        "$ar" x /out/src/versions/PLATFORM/src/os/linux/lib/libwpa_client.a wpa_ctrl.o os_unix.o
        library libwifimg-v2.0.so $threads -l:libdl.so.2 wifimg.o wmg_common.o wifi_log.o wmg_sta.o udhcpc.o event.o \
          linux_sta.o linux_common.o scan.o utils.o linux_get_config.o linkd.o wmg_ap.o linux_ap.o linkd_softap.o \
          wpa_ctrl.o os_unix.o -l:libnl-tiny.so -l:libwirelesscom.so divide.a -l:libc.so.6 -l:ld-linux-armhf.so.3 ;;
    esac' sh "$part"
ls -- "$OUT"/*.so "$OUT"/ota-burn* "$OUT"/tinyplayer 2>/dev/null || true
