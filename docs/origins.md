# Origins

Where every part of this repository comes from, how it was written, and under which licence it stands.

The repository as a whole is under the GNU General Public License, version 3 (`LICENSE`). A few files have another licence:

- `klipper/chelper/src/filament_change.rs` and `programs/display_server/k1_horizontal_ui/flush_volume.c`: the GNU Affero
  General Public License, version 3
- `tests/emulator/faketime_waits.patch`: GPL version 2 only
- `programs/master_server/utils/rbtree.c` and `programs/master_server/include/rbtree.h`: GPL version 2 or later
- `programs/master_server/start/crt1.S` and `programs/master_server/start/nonshared.S`: LGPL version 2.1 or later, with
  glibc's linking exception
- `programs/services/boot-play/{bootanimation,fb_display,png}.c` and `programs/services/boot-play/fbviewer.h`: GPL version 2
  or later
- `programs/touch-drivers/drivers/input/touchscreen/gt9xxnew/`: GPL version 2 or later
- `programs/touch-drivers/drivers/input/touchscreen/tlsc6x/`: GPL version 2 only
- `programs/services/audio-server/qlist/` and `programs/services/audio-server/include/qlist.h`: BSD-2-Clause
- the five files of `programs/web_server/Server/` that follow libhv, where they do: BSD-3-Clause
- the function `WifiLevelToBars` in `programs/display_server/k1_horizontal_ui/ui_Screen_Settings.c`: Apache-2.0
- `linux/kernel/tlsc6x.patch`, `linux/kernel/emulated_tlsc6x.c`, `linux/kernel/rtc_days.patch` and
  `linux/kernel/openk2os/*.patch`: GPL version 2 only
- `linux/kernel/k2plus.dts`: GPL version 2 or later; `linux/kernel/openk2os/sun8i-t113i-creality-k2plus.dts`: the same, or
  MIT
- the parts of `programs/ai/ncnn_yolov5/yolov5.cpp` and `programs/ai/yolo_attention/yolo_attention.cpp` that follow ncnn, and
  one function of `programs/ai/ncnn_yolov5/image_utils.cpp` that follows OpenCV: BSD-3-Clause
- `programs/ai/EMdetection/dbscan.cpp` and `programs/ai/EMdetection/dbscan.h`: MIT
- no licence can be given: ten files of `programs/camera/ai_capture/`, see [Without an open
  licence](#without-an-open-licence)
- `programs/texts/`: Creality's words, word for word
- `programs/cloud/src/cloudTools/Crc64.cpp`: the zlib licence and Apache-2.0
- `programs/master_server/utils/base64.c`, `programs/cloud/src/cloudTools/Base64.cpp` and the parts of `cloudMqttServer.cpp`
  beside it that its head names: EDL-1.0 (BSD-3-Clause)
- `programs/fmtlog/creality.patch`, `tests/master_server/mini_creality.patch`, `tests/display_server/lvgl_creality.patch` and
  `tests/camera/libpeer_creality.patch`: MIT
- `programs/camera/cam_util/dfu_util.patch`: GPL version 2 or later
- `programs/camera/webrtc/`, where it follows libpeer: MIT
- `firmware/cfs_pro/src/rfid/des.c`: Apache-2.0 or GPL version 2 or later
- the patches to the operating systems of the CFS and the CFS Pro, `firmware/cfs_pro/src/hal/ring.c`, and a few of Arm's
  functions in the RFID reader's `core.h`: Apache-2.0

The licence texts lie beside the parts they belong to, as `LICENSE.NAME`; [a table](#the-licence-texts) names each. Many
files here name no licence in their first lines: then the one of this page holds, or that of the whole repository.

Copyright for the work done here: YourSandwich, 2026. Klipper is the work of Kevin O'Connor and its contributors. Creality,
K2 Plus and CFS are names of their owners. This project is not connected with Creality.

[Testing](testing.md) says how each part was compared with Creality's file.

## Three ways a part was written

- **from Klipper source**: a patch to, or a build of, source that Creality or the Klipper project published under the GPL.
- **from a closed object**: Creality ships some Klipper parts only as compiled files. They were run with chosen inputs, their
  output was recorded, their machine code was read, and new source was written that behaves the same. The names of classes,
  methods, commands, settings and messages are Creality's own, because other parts of the printer use them.
- **own work**: written for this project.

## The parts

| Part | Origin | Written | Licence here |
|---|---|---|---|
| `klipper/modules/*.py` | Creality's `extras/{box,filament_rack,motor_control,prtouch_v3,serial_485}_wrapper.cpython-39.so`, loaded into Klipper's host process; `serial_485_wrapper` follows Klipper's `serialhdl.py`, copyright Kevin O'Connor | from a closed object | GPL-3.0 |
| `klipper/modules/mymodule/move.pyx` | Creality's `mymodule/mymovie.cpython-39.so`, whose logic follows Klipper's `toolhead.py`, `bed_mesh.py`, `extruder.py`, `corexy.py` and `clocksync.py`, copyright Kevin O'Connor; function names stock does not export are taken from Klipper's | from a closed object | GPL-3.0 |
| `klipper/chelper/` | Creality's `chelper/{serial_485_queue,msgblock_485,filament_change}.o`, linked into Klipper's C helper library; the first two follow its `serialqueue.c` and `msgblock.c`, copyright Kevin O'Connor; the objects carry the compiler's own intermediate code, which was read as well | from a closed object | GPL-3.0 |
| `klipper/chelper/src/filament_change.rs` | Creality's `chelper/filament_change.o`. The object is `FlushVolCalc.cpp` and the function `RGB2HSV` of [Bambu Studio](https://github.com/bambulab/BambuStudio) (compared with tag `v01.10.02.76`), put into C: the same functions, order and numbers. Bambu Studio is Bambu Lab's, based on PrusaSlicer by Prusa Research and Slic3r by Alessandro Ranellucci, and under AGPL-3.0; the two files name no holder themselves | from a closed object | AGPL-3.0 |
| `klipper/chelper/LICENSE.AGPL-3.0` | the Free Software Foundation's text of that licence | copied | may be copied, not changed |
| `firmware/main_and_nozzle/` | [CrealityOfficial/K2_Series_Klipper](https://github.com/CrealityOfficial/K2_Series_Klipper) at commit `2a6fb6d0`, under GPL-3.0. The folder holds small patches and a build script, which downloads the source and the compiler and checks both by sha256 | from Klipper source | GPL-3.0 |
| `firmware/main_and_nozzle/src/` | `src/prtouch_v3.o` and `src/z_align.o` in the same repository, linked into the firmware of the main and the nozzle board | from a closed object | GPL-3.0 |
| `build.sh`, `install/`, `klipper/toolchain/`, `linux/`, `tests/`, `tools/` | this project | own work | GPL-3.0 |
| `linux/*.patch` | small changes to Creality's public Klipper tree at `2a6fb6d0`, under GPL-3.0; the build downloads the tree | from Klipper source | GPL-3.0 |
| `linux/kernel/openk2os/sun8i-t113i-creality-k2plus.dts` | the device tree of the K2 Plus for a current kernel, out of [OpenK2OS](https://github.com/sjkelly/OpenK2OS) at commit `0a1832b9` | copied, unchanged | GPL-2.0-or-later or MIT |
| `linux/kernel/openk2os/*.patch` | its three changes to Linux: the processor's clock, a driver for the chip's PWM, Wi-Fi at 5 GHz | copied, unchanged | GPL-2.0-only |
| `linux/kernel/openk2os/` | its options for the kernel and the script that packs the boot image | copied, unchanged | GPL-3.0 |
| `linux/kernel/rtc_days.patch` | `0003-rtc-k2-plus-stock-day-counter.patch` of [K2 Unlocked's platform](https://github.com/carmanspb/k2-unlocked-platform) at commit `b4c80bc`, copyright carmanspb | copied, with this board's name and a new head | GPL-2.0-only |
| `linux/kernel/tlsc6x.patch` | this project, on Linux's `drivers/input/touchscreen/edt-ft5x06.c`; what the chip sends was read in Chipsemi's driver (`programs/touch-drivers/`) | own work | GPL-2.0-only |
| `linux/kernel/emulated_tlsc6x.c` | this project: a touch chip for the emulated machine, a module for Linux | own work | GPL-2.0-only |
| `linux/kernel/k2plus.dts` | this project; it includes the device tree of OpenK2OS | own work | GPL-2.0-or-later |
| the Linux kernel, not in this repository | `linux/kernel/build.sh` downloads [Linux](https://www.kernel.org) 6.18.64 (GPL-2.0-only) | the patches above | GPL-2.0-only |
| the web page of the Debian, not in this repository | `linux/build.sh` downloads each part from its own project and checks its sha256: [Moonraker](https://github.com/Arksine/moonraker) 0.10.0 (GPL-3.0), [Fluidd](https://github.com/fluidd-core/fluidd) 1.36.2 (GPL-3.0), [streaming-form-data](https://github.com/siddhantgoel/streaming-form-data) 1.19.1 (MIT), [inotify_simple](https://github.com/chrisjbillington/inotify_simple) 2.0.1 (BSD-2-Clause). `linux/web/` holds this project's two settings files for them | unchanged releases, but for one import taken out of streaming-form-data | their own licences |
| what Creality's camera programs need on that Debian, not in this repository | `linux/build.sh --services` downloads, besides libpeer and its two neighbours (`tests/camera/libpeer_creality.patch` below), [libnice](https://github.com/libnice/libnice) 0.1.18 (MPL-1.1 or LGPL-2.1) and [libsrtp](https://github.com/cisco/libsrtp) 2.2.0 (BSD-3-Clause) and checks their sha256; GLib, libwebsockets and cJSON are Debian's packages | unchanged | their own licences |
| what makes the time-lapse videos on that Debian, not in this repository | `linux/build.sh --services` downloads [FFmpeg](https://ffmpeg.org) 5.1.9 and checks its sha256; its programs and libraries are configured without the parts under the GPL | unchanged | LGPL-2.1-or-later |
| `programs/master_server/` | Creality's `/usr/bin/master-server`, version 1.1.8.0, a program of its own; the names of files and functions are the ones its own log lines and symbols show, the others were chosen here. Libraries it links are downloaded by the scripts, none is included | from a closed object | GPL-3.0 |
| `programs/master_server/Base/Proto/`, `programs/master_server/SystemProto/` | the message descriptions that protobuf-c compiled into the same program | from a closed object | GPL-3.0 |
| `programs/master_server/utils/rbtree.c`, `programs/master_server/include/rbtree.h` | the red-black tree of [Linux](https://www.kernel.org) 2.6.29 (`lib/rbtree.c`, `include/linux/rbtree.h`), copyright Andrea Arcangeli and David Woodhouse, which Creality carries unchanged | from a closed object, after the open source | GPL-2.0-or-later |
| `programs/master_server/start/` | the start code that every program gets linked: `crt1.S` and `nonshared.S` from [glibc](https://www.gnu.org/software/libc/) 2.29 (`sysdeps/arm/start.S`, `csu/abi-note.S`, `csu/init.c`, `csu/elf-init.c`, `io/stat.c`, `io/fstat.c`, `io/lstat.c`), `crtbegin.S` from [GCC](https://gcc.gnu.org) 8.3.0 (`libgcc/crtstuff.c`), copyright Free Software Foundation, Inc. | from a closed object, after the open source: as assembler, in the ARM code Creality's program has | LGPL-2.1-or-later with glibc's exception for linking (`csu/init.c`, one number, without it); `crtbegin.S` GPL-3.0-or-later with the GCC Runtime Library Exception 3.1 |
| `tests/master_server/mini_creality.patch` | Creality's changes to [mINI](https://github.com/metayeti/mINI) 0.9.14, copyright Danijel Durakovic, under the MIT licence; the build script downloads mINI | from a closed object, on mINI's source | MIT |
| `programs/display_server/` | Creality's `/usr/bin/display-server`, version 1.1.8.0, a program of its own; the names of most files are the ones its own log lines show, the names of functions were chosen here. Its pictures are taken from your own firmware image, and so are its three fonts, for which no open licence is known; none is included | from a closed object | GPL-3.0 |
| `programs/texts/` | the texts that Creality's `display-server` and `app-server` 1.1.8.0 show, in 11 languages, word for word; the names of the texts and the page about them are own work. The build takes three long ones from your firmware image: the privacy policy, the terms of the user experience programme and the warning before root | copied out of the programs | Creality's words |
| `programs/display_server/k1_horizontal_ui/flush_volume.c` | the same part of [Bambu Studio](https://github.com/bambulab/BambuStudio) as `klipper/chelper/src/filament_change.rs` above (`FlushVolCalc.cpp` and `RGB2HSV`), which Creality's screen program carries a second time and never uses; `FlushSpeed` is not from there | from a closed object, after the open source | AGPL-3.0 |
| `WifiLevelToBars` in `programs/display_server/k1_horizontal_ui/ui_Screen_Settings.c` | the formula of `WifiManager.calculateSignalLevel` in [Android](https://android.googlesource.com/platform/frameworks/base/) 9 (tag `android-9.0.0_r1`, `wifi/java/android/net/wifi/WifiManager.java`), copyright The Android Open Source Project, which Creality has in C with four levels | from a closed object, after the open source | Apache-2.0 |
| `programs/web_server/` | Creality's `/usr/bin/web-server` 1.1.8.0; the names of files are the ones its log lines show, most names of functions were chosen here. The build downloads the headers of the open libraries inside it: [libhv](https://github.com/ithewei/libhv) 1.3.3 (BSD-3-Clause) with [json](https://github.com/nlohmann/json) 3.9.1 (MIT), [jwt-cpp](https://github.com/Thalhammer/jwt-cpp) 0.7.0-rc.0 (MIT) with [picojson](https://github.com/kazuho/picojson) (BSD-2-Clause; `headers.sh` takes out one `break;`) | from a closed object | GPL-3.0 |
| `programs/web_server/Server/{Httpd.cpp,HttpdHandler.h,HttpdHandler.cpp,Router.h,Router.cpp}` | `examples/httpd` of [libhv](https://github.com/ithewei/libhv) 1.3.3 (`httpd.cpp`, `handler.h`, `handler.cpp`, `router.h`, `router.cpp`), copyright ithewei, on which Creality built its server | from a closed object, after the open source | GPL-3.0, the open part BSD-3-Clause |
| `programs/app_server/` | Creality's `/usr/bin/app-server` 1.1.8.0; the names of files are the ones its log lines show, most names of functions were chosen here. What it shares with `master-server` is used from `programs/master_server/` | from a closed object | GPL-3.0 |
| `programs/app_server/Function/CxyQrCode.cpp`, the function `WritePng` | `writePNG` of the command line tool of [libqrencode](https://github.com/fukuchi/libqrencode) 4.1.1 (`qrenc.c`), copyright Kentaro Fukuchi, which Creality carries with small changes; it is under LGPL-2.1-or-later, whose section 3 allows the GPL in its place. The build downloads the library's header | from a closed object, after the open source | GPL-3.0 |
| `programs/services/` | Creality's `/usr/bin/{Monitor,audio-server,wifi-server,upgrade-server,burn-server,device_manager,device_query,ubus_call,mdns,wipe_data,calc_psd}`, `/sbin/boot-play` and `/usr/lib/libCrLog.so`, version 1.1.8.0, programs of their own; the names of files are the ones their log lines show, most names of functions were chosen here. What they share with `master-server` is used from `programs/master_server/` | from a closed object | GPL-3.0 |
| `programs/cloud/` | Creality's `/usr/lib/libcrealitycloud.so`, version 1.1.8.0, the library through which the printer talks to Creality's cloud; the names of files are the ones its log lines show, of classes and functions the ones it exports, those of members were chosen here. Server names, keys and file links are read from the firmware image you downloaded, none is included. The build downloads the headers of [curl](https://github.com/curl/curl) 7.82.0 (curl licence), [Paho MQTT C](https://github.com/eclipse-paho/paho.mqtt.c) 1.3.1 (EPL-1.0 or EDL-1.0), json-c 0.15 (MIT) and OpenSSL 1.1.1 | from a closed object | GPL-3.0 |
| `programs/cloud/src/cloudTools/Crc64.cpp`, `programs/cloud/include/internal/Crc64.h` | Mark Adler's CRC-64 1.4 (`LICENSE.crc64` beside it) as it is in Alibaba Cloud's [OSS C++ SDK](https://github.com/aliyun/aliyun-oss-cpp-sdk) 1.9.0 (`sdk/src/utils/Crc64.cc`, Apache-2.0); `GetFileCRC64` is Creality's | from a closed object, after the open source | zlib and Apache-2.0 |
| `programs/master_server/utils/base64.c`, `programs/master_server/include/base64.h`, `programs/cloud/src/cloudTools/Base64.cpp`, `programs/cloud/include/internal/Base64.h` | the Base64 of [Paho MQTT C](https://github.com/eclipse-paho/paho.mqtt.c) 1.3.1 (`src/Base64.c`), copyright Wind River Systems, Inc., which Creality carries unchanged | from a closed object, after the open source | EDL-1.0 |
| the options, `logProperties` and `msg_rcv_process` in `programs/cloud/src/cloudTools/cloudMqttServer.cpp` | the samples of the same library (`paho_c_sub.c`, `pubsub_opts.h`), copyright IBM Corp. and Ian Craggs | from a closed object, after the open source | EDL-1.0 |
| `programs/master_server/utils/LICENSE.paho`, `programs/cloud/src/cloudTools/LICENSE.crc64`, `programs/cloud/src/cloudTools/LICENSE.paho` | the texts of those two licences | copied | may be copied, not changed |
| `programs/cloud/include/internal/ossApi.h`, `programs/cloud/include/internal/vodApi.hpp` | the calls and structures that Creality uses of Alibaba Cloud's [OSS C SDK](https://github.com/aliyun/aliyun-oss-c-sdk) 3.10.0 and [APR](https://apr.apache.org) 1.7.0 (both Apache-2.0), and of Alibaba's video upload kit `aliyun-vod-sdk-1.0.0`, whose source was not found: declared again here, no code of theirs. Alibaba's own headers need an APR configured for the printer; the functions that use these are equal to Creality's | own work, after the open source | GPL-3.0 |
| `programs/services/audio-server/qlist/qlist.c`, `programs/services/audio-server/include/qlist.h` | the list of [qLibc](https://github.com/wolkykim/qlibc) of 2015 (`qlist.c`, `qlist.h`, `qinternal.h`), copyright Seungyoung Kim, which Creality carries cut down and with small changes | from a closed object, after the open source | BSD-2-Clause |
| `programs/services/audio-server/qlist/LICENSE.qLibc` | qLibc's text of that licence | copied | may be copied, not changed |
| `programs/services/device_query/device_query.c` | `examples/client.c` of OpenWrt's [ubus](https://github.com/openwrt/ubus) of 2021 (commit `4fc532c8`), copyright Felix Fietkau, which Creality extended; it is under LGPL-2.1, whose section 3 allows the GPL in its place | from a closed object, after the open source | GPL-3.0 |
| `programs/services/ubus_call/ubus_call.c` | the command line tool of OpenWrt's [ubus](https://github.com/openwrt/ubus) of 2021 (commit `4fc532c8`, `cli.c`), copyright Felix Fietkau, which Creality cut down to one call; it is under LGPL-2.1, whose section 3 allows the GPL in its place | from a closed object, after the open source | GPL-3.0 |
| `programs/services/mdns/mdns.c` | the example program of the [mdns](https://github.com/mjansson/mdns) library 1.4.2 (`mdns.c`) by Mattias Jansson, with Creality's changes. The build downloads the library's one file, `mdns.h` | from a closed object, on mdns's source | GPL-3.0; mdns is in the public domain |
| `programs/services/calc_psd/calc_psd.cpp` | Creality's port to C++ of `_psd` and `calc_freq_response` in Klipper's `shaper_calibrate.py`, copyright Dmitry Butyugin, GPL-3.0. The build downloads [NumCpp](https://github.com/dpilger26/NumCpp) 2.8.0, copyright David Pilger (MIT), headers of [kissfft](https://github.com/mborgerding/kissfft) at commit `8f47a67f`, copyright Mark Borgerding (BSD-3-Clause), and headers of [Boost](https://www.boost.org) 1.75.0 (BSL-1.0) | from a closed object, after the open source | GPL-3.0 |
| `programs/services/boot-play/{bootanimation,fb_display,png}.c`, `programs/services/boot-play/fbviewer.h` | `boot-play` of Allwinner's Tina SDK as Creality published it in [sonic_pad_os](https://github.com/CrealityTech/sonic_pad_os) at commit `7f37a7fb`, changed to Creality's version; it holds parts of the image viewer [fbv](https://github.com/smokku/fbv) (commit `dade1f20`), copyright Tomasz Sterna and Mateusz Golicz | from a closed object, after the open source | GPL-2.0-or-later |
| `programs/services/boot-play/boot-play.c` | the same SDK, there under LGPL-2.1, whose section 3 allows the GPL in its place | from a closed object, after the open source | GPL-3.0 |
| `programs/vendor-tools/{build.sh,fetch.sh,audio_gain.c,README.md,sources.tsv}` | the scripts, the page and the list of the sources are own work; `audio_gain.c` is the volume in Creality's `/lib/libtinymp3.so`, whose source is published nowhere | own work; from a closed object | GPL-3.0 |
| the sources that `programs/vendor-tools/fetch.sh` downloads, only with `./build.sh --all --vendor`, not in this repository | the boot writers and the player: [sonic_pad_os](https://github.com/CrealityTech/sonic_pad_os) at commit `7f37a7fb`, published by Creality itself. Their files say Apache-2.0 (`BurnNandBoot`, `BurnSdBoot`, `BurnSpinor`, `Utils`), GPL (`BootHead.h`, `private_boot0.h`, `private_toc.h`, `spare_head.h`, `mp3player`) or nothing (`OTA_BurnBoot`, `ota-burnboot0.c`, `ota-burnuboot.c`, `tinyplayer.c` and the rest). `libsetlbf`: OpenWrt's [procd](https://github.com/openwrt/procd) at `2cfc26f8`, whose package says GPL-2.0; the file has no head. `libuapi` and `libwirelesscom`: the chip maker's kit for this processor, [t113-x-tina-platform](https://github.com/bazzonrobocon/t113-x-tina-platform) at `68a671b7`, and one header of its [kernel](https://github.com/bazzonrobocon/t113-x-tina-linux-5.4) (GPL-2.0). The kit has no licence file; its files have no head, but for `videoOutPort.h` and `ring_buff`, which say "ALL rights reserved" | unchanged | their own, or none given |
| the same for the Wi-Fi manager 2.0.7 | that version is published nowhere. It is put together from the versions beside it: the same kit (2.0.8), [r128_sdk](https://github.com/aloncpp/r128_sdk) at `1c28d754`, [lindenis-v853-package](https://github.com/lindenis-org/lindenis-v853-package) at `cfc888e4` (2.0.1), and the headers of 2.0.7 in [aa-wireless-fw](https://github.com/iglooom/aa-wireless-fw) at `10926ea4`. None of the four has a licence file. `wifimg.c`, `wmg_common.c` and most headers say "Copyright (c) 2019-2025 Allwinner Technology Co., Ltd. ALL rights reserved", three headers Apache-2.0, the other files nothing. `wpa_ctrl.h` and the finished `libwpa_client.a` are [hostap](https://w1.fi)'s, copyright Jouni Malinen (BSD-3-Clause) | unchanged, in pieces | their own, or none given |
| `programs/vendor-tools/{ota-burnboot,libuapi,libwirelesscom,libwifimg}.parts` | lists that make Creality's version of those files. They name the published lines by their numbers and hold only lines that no published version has | from a closed object | GPL-3.0 |
| `programs/camera/` | Creality's `/usr/bin/{capture,cam_app,cam_sub_app,ai_capture,cam_util}`, `/usr/lib/{libshm,libai_capture,libdelivery}.so`, version 1.1.8.0, programs of their own; the names of files and most functions are the ones their log lines and symbols show | from a closed object | GPL-3.0 |
| `programs/camera/ai_capture/{raw_stream_parser,decode_h264}.c`, `programs/camera/ai_capture/raw_stream_parser.h`, `programs/camera/ai_capture/include/{vdecoder,sc_interface}.h` | after `rawStreamParser.c`, `rawStreamParser.h`, `vdecoderDemo.c` and the headers of Allwinner's libcedarc (read in [tina-v821-v1.3-platform](https://github.com/sam-yangjj/tina-v821-v1.3-platform) at commit `1064340e`, `libcedarc_mpp/sun300iw1/demo/vdecoderDemo/`), copyright Allwinner Technology Co. Ltd., published without an open licence ("All rights reserved"); written here from Creality's machine code, structure and names follow those files | from a closed object, after the published source | none, see [below](#without-an-open-licence) |
| `programs/camera/ai_capture/{g2d_interface,mem_interface}.c`, `programs/camera/ai_capture/{g2d_interface,mem_interface}.h`, `programs/camera/ai_capture/include/g2d_driver_enh.h` | after the files of the same names in Allwinner's Tina SDK (the same repository, `multimedia_demo/tinycedar/src/tiny_player/port/`), copyright Allwinner Technology Co., Ltd., published without an open licence ("ALL rights reserved"); written here from Creality's machine code, structure and names follow those files | from a closed object, after the published source | none, see [below](#without-an-open-licence) |
| `programs/camera/cam_app/h264_sps.{cpp,h}` | the reader of a picture's header, written from the standard, ITU-T H.264 (7.3.1, 7.3.2.1.1, 9.1, E.1.1), to do what the one in Creality's `cam_app` does. Creality's follows a reader that blogs pass on without author or licence; no line of it is here | own work | GPL-3.0 |
| `programs/ai/` | Creality's `/usr/bin/{ai_engine,EMdetection,yolo_attention,detection}` and `/usr/lib/libncnn_yolov5.so`, version 1.1.8.0; the names the library exports are Creality's, the others were chosen here. The trained networks are not included, they stay in your own firmware image. The build downloads [ncnn](https://github.com/Tencent/ncnn) at commit `adee6a0a` (BSD-3-Clause), the headers of [OpenCV](https://github.com/opencv/opencv) 4.1.2 with its extra modules (BSD-3-Clause), [json](https://github.com/nlohmann/json) 3.11.3 and, for `ai_engine`, its commit `e9f88c2f` (MIT), and the headers of [minizip-ng](https://github.com/zlib-ng/minizip-ng) 4.0.10 (zlib) | from a closed object | GPL-3.0 |
| `programs/ai/ncnn_yolov5/yolov5.cpp`, `programs/ai/yolo_attention/yolo_attention.cpp` | the part that runs a network and sorts what it found is that of ncnn's `examples/yolov5.cpp` and `yolov5_pnnx.cpp`, copyright Tencent, with Creality's changes | from a closed object, after the open source | BSD-3-Clause for ncnn's part, GPL-3.0 for the rest |
| `programs/ai/ncnn_yolov5/image_utils.cpp` | the class `SpecularHighlightRemoval` is that of [RealTimeSpecularHighlightRemoval](https://github.com/MarcioCerqueira/RealTimeSpecularHighlightRemoval) at commit `0dd65213`, by Marcio Macedo and others, in the public domain by its README; `MeanSSIM` is the function `getMSSIM` of OpenCV's tutorial on comparing videos | from a closed object, after the open source | the class public domain, `MeanSSIM` BSD-3-Clause, the rest GPL-3.0 |
| `programs/ai/EMdetection/dbscan.cpp`, `programs/ai/EMdetection/dbscan.h` | [DBSCAN](https://github.com/james-yoo/DBSCAN) at commit `24dee89a`, copyright james.yookh, which Creality changed to points in the plane | from a closed object, after the open source | MIT |
| a class that fits lines in `EMdetection`, not in this repository | it follows a published version without author or licence, and nothing in the program calls it. `tools/image_part.py` takes its machine code from the firmware image you downloaded, when `EMdetection` is built | - | not here |
| `programs/ai/ai_engine/util/base64.cpp`, `programs/ai/ai_engine/util/base64.h` | [base64](https://github.com/zhicheng/base64) by WEI Zhicheng (compared with commit `81060e33`), in the public domain, whose encoder with three states and table of 128 values Creality has in C++ | from a closed object, after the open source | GPL-3.0 |
| `programs/ai/ai_engine/util/md5.cpp`, `programs/ai/ai_engine/util/md5.h` | the MD5 of [RFC 1321](https://www.rfc-editor.org/rfc/rfc1321), laid out like the short C versions of the RFC's own example, which is RSA Data Security's and free to use when it is named. Which of them Creality took was not looked for. Nothing in the program calls it | from a closed object | GPL-3.0 |
| `programs/ai/ai_engine/cflags/` | command line options with the names of gflags, in C. It looks like an open project; two searches found none | from a closed object | GPL-3.0 |
| `programs/ai/ncnn_yolov5/LICENSE.ncnn`, `programs/ai/ncnn_yolov5/LICENSE.OpenCV`, `programs/ai/EMdetection/LICENSE.DBSCAN` | the three projects' texts of their licences | copied | may be copied, not changed |
| `programs/camera/webrtc/` | Creality's `/usr/bin/webrtc` and `/usr/bin/webrtc_local` 1.1.8.0. The main files and `h264_packetizer.c` follow `examples/video_on_demand` of [libpeer](https://github.com/sepfy/libpeer) at commit `7fe2806` of 2022-05-07, copyright sepfy, under the MIT licence (`LICENSE.libpeer`), the two signalling services its `signaling_http.c` | from a closed object, on libpeer's source | MIT; GPL-3.0 for what is written here |
| `programs/camera/cam_util/{cam_util,hid_ota,t31_camera}.c`, `programs/camera/cam_util/{hid_ota,t31_camera}.h` | Creality's `/usr/bin/cam_util`, version 1.1.8.0: its main program, the update over USB and the commands for the cameras with an Ingenic T31. The program is stripped, so the names of these files and most names in them were chosen here. The build downloads the header `libusb.h` of [libusb](https://github.com/libusb/libusb) 1.0.24 (LGPL-2.1-or-later) and the 64-bit division of [GCC](https://gcc.gnu.org) 8.3.0 (`libgcc`) | from a closed object | GPL-3.0 |
| `programs/camera/cam_util/{SonixCamera,sonix_device}.c`, `programs/camera/cam_util/{SonixCamera,sonix_device}.h` | the camera library of SONiX that is linked into the same program, written here from its machine code. The names of its functions, types and members come from the header `include/openni2/SonixCamera.h` (with `util.h` beside it) that Orbbec publishes in [ros_astra_camera](https://github.com/orbbec/ros_astra_camera) at commit `be006e17` under Apache-2.0; the header names no holder. All names in `sonix_device.c` and those that `SonixCamera.h` lists as its own were chosen here. A copy of the library's source is published without a licence; it was not opened | from a closed object, names after the published header | GPL-3.0 |
| `programs/camera/cam_util/error.c` | messages with the text of `errno` in the same program, which nothing there calls. They have the form of the error functions in the books of W. Richard Stevens (`err_ret`, `err_sys`, `err_dump`, `err_msg`, `err_quit`), and carry their names here; written from the machine code | from a closed object | GPL-3.0 |
| `programs/camera/cam_util/dfu_util.patch` | the function that Creality added to [dfu-util](https://dfu-util.sourceforge.net) 0.10, a cut version of dfu-util's own `main`, copyright OpenMoko, Inc., Stefan Schmidt, Hans Petter Selasky and Tormod Volden, under GPL-2.0-or-later. The rest of dfu-util is in Creality's program unchanged; `fetch.sh` downloads its release archive from the project's page and checks its sha256, it is not in this repository | from a closed object, on dfu-util's source | GPL-2.0-or-later |
| the 64-bit division in `boot-play` and C++'s file system library in `ai_engine`, not in this repository | the build downloads them from [GCC](https://gcc.gnu.org) 8.3.0 (`libgcc`, `libstdc++-v3/src/filesystem`), copyright Free Software Foundation, Inc. | unchanged | GPL-3.0-or-later with the GCC Runtime Library Exception 3.1 |
| `programs/touch-drivers/drivers/input/touchscreen/gt9xxnew/` | Goodix's driver V2.2 for its GT9xx chips, copyright Goodix Technology, out of [Allwinner's kernel 5.4.61](https://github.com/bazzonrobocon/t113-x-tina-linux-5.4) at commit `dfb63723`, with the settings of Creality's `gt9xxnew_ts.ko` | open source, changed to equal the closed module | GPL-2.0-or-later |
| `programs/touch-drivers/drivers/input/touchscreen/tlsc6x/` | Chipsemi's driver as Creality published it in [sonic_pad_os](https://github.com/CrealityTech/sonic_pad_os) at commit `7f37a7fb`, changed to equal Creality's `tlsc6x.ko`. The programs for the touch chip are not in this repository: the build takes them from the firmware image you downloaded | open source, changed to equal the closed module | GPL-2.0-only |
| the kernel and the compiler of `programs/touch-drivers/`, not in this repository | the build downloads that kernel (GPL-2.0-only) and [Linaro's GCC 5.3-2016.05](https://github.com/YuzukiHD/sunxi-bsp-toolchains) (GPL-3.0-or-later) | unchanged | as named |
| `tests/display_server/lvgl_creality.patch` | Creality's changes to [LVGL](https://github.com/lvgl/lvgl) 8.3.3, copyright LVGL Kft, under the MIT licence; the build script downloads LVGL and its drivers | from a closed object, on LVGL's source | MIT |
| `tests/camera/libpeer_creality.patch` | Creality's changes to [libpeer](https://github.com/sepfy/libpeer) `7fe2806`, copyright sepfy, under the MIT licence; `programs/camera/headers.sh` downloads libpeer, and beside it [httpserver.h](https://github.com/jeremycw/httpserver.h) `0b952cc`, unchanged, and the RTP library of [media-server](https://github.com/ireader/media-server) `19d7d98` with Creality's packet size, both MIT | from a closed object, on libpeer's source | MIT |
| `programs/fmtlog/` | Creality's `usr/lib/libfmtlog-wrapper.so` and `usr/lib/libfmtlog.so`: [fmtlog](https://github.com/MengRao/fmtlog) at commit `308b2317`, copyright Meng Rao, and [fmt](https://github.com/fmtlib/fmt) 11.1.3, copyright Victor Zverovich and contributors, both MIT, with Creality's changes and interface. The build downloads the two projects at Creality's versions; neither is in this repository. `crtbeginS.S`, the start code of a shared library, is from [GCC](https://gcc.gnu.org) 8.3.0 (`libgcc/crtstuff.c`), copyright Free Software Foundation, Inc. | from a closed object; `creality.patch` changes fmtlog's text and keeps its licence | GPL-3.0, `creality.patch` MIT, `crtbeginS.S` GPL-3.0-or-later with the GCC Runtime Library Exception 3.1 |
| `tests/check_klipper/` | Klipper as Creality published it in the same repository at `2a6fb6d0`, under GPL-3.0; copyright Kevin O'Connor, `bed_mesh.py` also Eric Callahan. `configfile.py`, `msgproto.py` and `pins.py` are whole and unchanged. The others are cut to the functions the check calls; lines added here are marked. `standins.py` is this project's | Klipper source | GPL-3.0 |
| `tests/check_board.cfg`, `tests/check_materials.json` | the values the check needs, written down from the settings and the material list of Creality's `1.1.8.0` | own work | GPL-3.0 |
| `tests/emulator/renode/` | models and platform files for [Renode](https://github.com/renode/renode) 1.17.0 (MIT), written from the chip makers' manuals; Renode itself is not included | own work | GPL-3.0 |
| `tests/emulator/renode/HeaterThermal.cs`, `tests/klipper/mymovie_drive.py` | they follow Klipper's `thermistor.py` and `toolhead.py`, copyright Kevin O'Connor | from Klipper source | GPL-3.0 |
| `tests/emulator/faketime_waits.patch` | a change to [libfaketime](https://github.com/wolfcw/libfaketime) 0.9.13, which is GPL version 2 only. The patch is a separate work and carries that licence; the build script downloads libfaketime | own work on libfaketime's source | GPL-2.0-only |
| `tests/emulator/LICENSE.GPL-2.0` | the Free Software Foundation's text of that licence | copied | may be copied, not changed |
| `docs/`, `README.md`, `CONTRIBUTING.md`, `klipper/*.md`, `programs/README.md`, `.gitignore` | this project; the board protocols were read from Creality's programs and firmware images | own work | GPL-3.0 |
| `notes/` | notes on what Creality's files do, method by method, with the address or line each statement rests on | own work, from closed objects | GPL-3.0 |
| `tests/recorded/*.txt`, `tests/klipper/*_replay.json` | recordings: what Creality's files answered to the inputs of the tests here, on Creality's own interpreter or in the emulated printer. None of these comes from a real printer | output of stock, recorded | the inputs and the format GPL-3.0 |
| `tests/master_server/parity/PastaDetectV2/replay.tsv` | what Creality's `master-server` 1.1.7.0 wrote into the log of one printer during three prints, as far as this check needs it. It holds no time of day | output of stock, recorded | GPL-3.0 |
| `LICENSE` | the Free Software Foundation's text of the licence | copied | may be copied, not changed |

## Firmware

Written from Creality's images: the machine code was read, C was written for each function but RT-Thread's and most of Arm's
C library in the CFS, and the result was compared with Creality's code for the same function. Where a function comes from a
published library, the C follows that library. No code of an image, no whole file of a chip maker and no key is in these
folders. A few tables of numbers that a function reads are as in the image, such as the segments of the CFS's display. The
builds download the libraries themselves and check their sums.

| Part | Origin | Licence of the original, as far as there is evidence | Licence here |
|---|---|---|---|
| `firmware/motor/`, `firmware/belt/`, `firmware/rfid/`, `firmware/cfs/`, `firmware/cfs_pro/` | Creality's images | Creality published images for the motor, belt, RFID and CFS boards inside its GPL-3.0 repository [K2_Series_Klipper](https://github.com/CrealityOfficial/K2_Series_Klipper), without source and without another licence. The belt image there is the one used here; the others are older versions (`mot2_002_027` and `_040`, `rfd0_000_009`, `cfs0_000_113`). The CFS Pro image is only in the printer's own `/usr/share/klipper`, beside a copy of the GPL. They are programs of their own on chips of their own, and no Klipper code was found in them. No licence statement of their own was found | GPL-3.0 |
| the CFS's operating system | [RT-Thread](https://github.com/RT-Thread/rt-thread) 5.0.2, whose functions are named here and not rewritten; the image's build downloads it | Apache-2.0 | not here |
| `firmware/cfs/image/rtthread/cfs0_bsp.patch` | a change to RT-Thread's drivers for GD32 chips, with lines of theirs | Apache-2.0 | Apache-2.0, `firmware/LICENSE.Apache-2.0` |
| 64-bit division and double arithmetic in the CFS image | LLVM's run-time library; the image's build downloads the files | Apache-2.0 with LLVM exceptions | not here |
| `firmware/cfs/src/spl/`, `firmware/rfid/src/{fwdgt,gpio,misc,rcu,system,timer,usart}.c`, `firmware/rfid/src/startup.s`, `firmware/cfs/include/cfs0.h`, `firmware/rfid/include/rfd0.h` | GigaDevice's firmware libraries for the GD32F30x and GD32E23x, copyright GigaDevice Semiconductor Inc. and, for the start-up, Arm Limited, which the linker put into the images. The source here follows the published library, names and local variables included, and keeps what the image's code does. Which version Creality used is not known: of the 276 functions in `spl/`, 269 have the names of the copy in RT-Thread 5.0.2, and 138 are nearly the same text | BSD-3-Clause | GPL-3.0, with the notice in `firmware/LICENSE.gigadevice` |
| `firmware/cfs/src/segger_rtt/`, `firmware/cfs/include/segger_rtt.h` | [SEGGER RTT](https://github.com/SEGGERMicro/RTT), copyright SEGGER Microcontroller GmbH (compared with 7.94a: 32 of the 50 functions have its names), the same order, with a write mode Creality added | BSD, one condition | GPL-3.0, with the notice in `firmware/LICENSE.segger` |
| `firmware/cfs/src/des_fm15/des.c` | `library/des.c` of [mbed TLS](https://github.com/Mbed-TLS/mbedtls) 2, copyright the Mbed TLS contributors, the same functions in the same order. This file did not change between 2.7 and 2.28 in what is used here | Apache-2.0 or GPL-2.0-or-later | GPL-3.0 |
| `firmware/cfs_pro/src/rfid/des.c` | `library/des.c` of [mbed TLS](https://github.com/Mbed-TLS/mbedtls) 2.16.12, copyright the Mbed TLS contributors, cut to what the image uses, and two functions of Creality's | Apache-2.0 or GPL-2.0-or-later | the same |
| `firmware/cfs_pro/segger_rtt_printf.patch` | Creality's change to the `printf` of [SEGGER RTT](https://github.com/adfernandes/segger-rtt) 7.94a, which the build downloads | BSD, one condition | the same, `firmware/LICENSE.segger` |
| `firmware/cfs_pro/kservice.patch` | one changed loop in the `printf` of [RT-Thread nano](https://github.com/RT-Thread/rtthread-nano) 4.1.1, the board's operating system, which the build downloads | Apache-2.0 | the same, `firmware/LICENSE.Apache-2.0` |
| `firmware/cfs_pro/src/hal/ring.c` | the ring buffer of [RT-Thread](https://github.com/RT-Thread/rt-thread) 4.1.1 (`components/drivers/ipc/ringbuffer.c`) with 32-bit indices | Apache-2.0 | the same, `firmware/LICENSE.Apache-2.0` |
| the chip library of the CFS Pro, not in this repository | the build downloads GigaDevice's library for the GD32F30x 3.0.1, its start-up file 3.0.3, and Arm's CMSIS core headers from RT-Thread's tree | BSD, as their heads say | not here |
| `command_address_find` in `firmware/cfs_pro/src/app/comm.c` | the five lines that mix its waiting time are `lowbias32` of [hash-prospector](https://github.com/skeeto/hash-prospector) (commit `ddb158c3`) | Unlicense | GPL-3.0 |
| `firmware/rfid/include/core.h` | the functions for interrupts, reset and SysTick are those of Arm's CMSIS header `core_cm23.h`, copyright Arm Limited, with its macros written out; which version Creality used is not known | Apache-2.0 | GPL-3.0, these functions Apache-2.0, `firmware/LICENSE.Apache-2.0` |
| `firmware/rfid/src/reader.c` | written from the image. `ReaderA_Select`, `SetReg` and `GetReg` are in the image as text. They are names of Shanghai Fudan's library for its FM175xx readers, so Creality's program most likely holds that library. `ReaderA_Wakeup`, `ReaderA_AntiColl` and `ReaderA_CardActivate` are names of it too, given here to the functions that do the same | not found | GPL-3.0 |
| the set-up of ADC, UART, SPI and interrupts in `firmware/motor/src/fn_0489a.c`, `fn_04a46.c`, `fn_04e3e.c`, `fn_04f84.c` and `firmware/belt/usart.c` | written from the images. The calls and the fields they fill are the interface of WCH's library ([ch32v307](https://github.com/openwch/ch32v307) at `73b89715`, [ch32v003](https://github.com/openwch/ch32v003) at `cd4b2a14`), so they read like WCH's examples, with up to 11 equal lines in a row | WCH's library is for use with its own microcontrollers, which these are. It is not here; the builds download it | GPL-3.0 |
| Arm's C library in the CFS and RFID images (`firmware/cfs/src/clib/`, `firmware/rfid/src/microlib_*.c`) | written anew from the machine code | not published | GPL-3.0 |
| `firmware/LICENSE.gigadevice`, `firmware/LICENSE.segger` | the notices of these two libraries | copied | BSD |
| `firmware/LICENSE.Apache-2.0` | the text of that licence, for the patch and the two files that follow Apache-2.0 sources | copied | may be copied |
| `firmware/README.md`, `firmware/app_header.py`, `firmware/app_header_selftest.py`, the rest of `firmware/cfs/image/`, `firmware/cfs/image/README.md`, `tests/emulator/renode/box_host.*`, `tests/firmware/fn_diff/`, `tests/firmware/rfd0_*`, `tests/firmware/cfs0_*` | this project | - | GPL-3.0 |

## Flashing tools and `keybox`

Creality's programs were run with chosen inputs, their output was recorded, their machine code was read, and new source was
written that behaves the same.

| Part | Origin | Licence of the original, as far as there is evidence | Licence here |
|---|---|---|---|
| `programs/mcu_util/`, `programs/mcu_util/mcu_util.py` | `usr/bin/mcu_util` | Creality's own program | GPL-3.0 |
| `programs/mcu_util_485/`, `programs/mcu_util_485/mcu_util_485.py` | `usr/bin/mcu_util_485`. It contains Klipper's poll reactor (`pollreactor.c`) and the queue and frame check of its C library (`serialqueue.c`, `msgblock.c`), changed for this bus. What is written here follows those files, copyright Kevin O'Connor | those files are under GPL-3.0 | GPL-3.0 |
| `programs/keybox/` | `usr/bin/keybox`, which holds a library for the secure storage of Allwinner's chips. Five of its function names are in the program, such as `sunxi_secure_storage_read`; the library is Allwinner's, and its published source could not be found to compare | Creality's own program | GPL-3.0 |
| `programs/keybox/crc32.c` | [U-Boot](https://github.com/u-boot/u-boot)'s `lib/crc32.c` (compared with 2018.05), which is derived from zlib's, copyright Mark Adler | zlib licence | GPL-3.0, with the notice in `programs/keybox/LICENSE.zlib` |
| `programs/keybox/LICENSE.zlib` | the notice of zlib | copied | zlib licence |
| `programs/flash_tools.md`, `tests/flash/`, `tests/flash/flash_*`, `tests/keybox/keybox_*` | this project | - | GPL-3.0 |

## Without an open licence

These files follow published ones whose maker gives no open licence. They were written here from Creality's machine code, but
their structure and their names are the published ones. So no licence can be given for them. They are needed to build
`ai_capture` and `libai_capture.so`, which take single pictures from the cameras.

| Part | Follows | What the published file says |
|---|---|---|
| `programs/camera/ai_capture/{raw_stream_parser,decode_h264}.c`, `programs/camera/ai_capture/raw_stream_parser.h`, `programs/camera/ai_capture/include/{vdecoder,sc_interface}.h` | Allwinner's libcedarc: its demo for the video decoder, and its headers | "All rights reserved" |
| `programs/camera/ai_capture/{g2d_interface,mem_interface}.c`, `programs/camera/ai_capture/{g2d_interface,mem_interface}.h`, `programs/camera/ai_capture/include/g2d_driver_enh.h` | the files of the same names in Allwinner's Tina SDK | "ALL rights reserved" |

Two other things have no open licence and are not in this repository:

- the sources of the [chip maker's small tools](../programs/vendor-tools/README.md). A build downloads them only when you ask
  for it, with `--vendor`.
- a class for fitting lines in `EMdetection`. Its machine code comes from the firmware image you downloaded.

**Not clear:** for four parts no licence of what they follow was found. The tables above say for each what is known: the tag
reader's `reader.c` (Fudan's library), the reader of options `cflags/` in `ai_engine`, `error.c` in `cam_util` (the form of
W. R. Stevens' error functions; nothing calls them), and `keybox` (Allwinner's secure storage).

## The licence texts

| Text | Holds for |
|---|---|
| `LICENSE`, GPL version 3 | everything here, but for what this page names otherwise |
| `klipper/chelper/LICENSE.AGPL-3.0` | `klipper/chelper/src/filament_change.rs`, `programs/display_server/k1_horizontal_ui/flush_volume.c` |
| `linux/kernel/LICENSE.GPL-2.0` | the patches to Linux in `linux/kernel/`, and `emulated_tlsc6x.c` there |
| `programs/touch-drivers/LICENSE.GPL-2.0` | the two touch drivers |
| `tests/emulator/LICENSE.GPL-2.0` | `tests/emulator/faketime_waits.patch` |
| `programs/master_server/start/LICENSE.LGPL-2.1`, `programs/master_server/start/LICENSE.glibc-exception` | `crt1.S` and `nonshared.S` beside them |
| `programs/master_server/start/LICENSE.GCC-exception-3.1` | `crtbegin.S` beside it and `programs/fmtlog/crtbeginS.S`, together with GPL version 3 |
| `firmware/LICENSE.Apache-2.0` | the patches to RT-Thread, `firmware/cfs_pro/src/hal/ring.c`, `firmware/cfs_pro/src/rfid/des.c`, Arm's functions in `firmware/rfid/include/core.h` |
| `firmware/LICENSE.gigadevice` | what follows GigaDevice's libraries, see [Firmware](#firmware) |
| `firmware/LICENSE.segger` | `firmware/cfs/src/segger_rtt/`, `firmware/cfs/include/segger_rtt.h`, `firmware/cfs_pro/segger_rtt_printf.patch` |
| `programs/cloud/src/cloudTools/LICENSE.crc64`, `programs/cloud/src/cloudTools/LICENSE.Apache-2.0` | `Crc64.cpp` beside them |
| `programs/cloud/src/cloudTools/LICENSE.paho`, `programs/master_server/utils/LICENSE.paho` | the Base64 files, and what follows Paho's samples in `cloudMqttServer.cpp` |
| `programs/display_server/k1_horizontal_ui/LICENSE.Apache-2.0` | the function `WifiLevelToBars` |
| `programs/web_server/Server/LICENSE.libhv` | what follows libhv in the five files beside it |
| `programs/camera/webrtc/LICENSE.libpeer` | what follows libpeer there, and `tests/camera/libpeer_creality.patch` |
| `programs/fmtlog/LICENSE.fmtlog` | `programs/fmtlog/creality.patch` |
| `programs/ai/ncnn_yolov5/LICENSE.ncnn`, `programs/ai/ncnn_yolov5/LICENSE.OpenCV` | what follows ncnn and OpenCV in `programs/ai/ncnn_yolov5/` and `programs/ai/yolo_attention/` |
| `programs/ai/EMdetection/LICENSE.DBSCAN` | `dbscan.cpp` and `dbscan.h` beside it |
| `programs/keybox/LICENSE.zlib` | `programs/keybox/crc32.c` |
| `programs/services/audio-server/qlist/LICENSE.qLibc` | `qlist.c` beside it and `programs/services/audio-server/include/qlist.h` |
| `tests/display_server/LICENSE.LVGL` | `tests/display_server/lvgl_creality.patch` |
| `tests/master_server/LICENSE.mINI` | `tests/master_server/mini_creality.patch` |

## Two licences in one program

`klipper/chelper/src/filament_change.rs` is AGPL-3.0, the rest of the library GPL-3.0. Section 13 of both licences allows
linking them into one program. The same holds for the screen's program with `flush_volume.c`. Whoever lets others use that
program over a network owes them its source.

## What follows Klipper's own text

Creality wrote some of its closed parts from Klipper's code, so what is written here from those parts can follow Klipper too.
Each such file names, in its first lines, the Klipper file it follows and that file's copyright:
`klipper/modules/serial_485_wrapper.py`, `klipper/modules/mymodule/move.pyx`, `klipper/chelper/src/serial_485_queue.rs`,
`klipper/chelper/src/msgblock_485.rs`, `tests/klipper/mymovie_drive.py`, `tests/emulator/renode/HeaterThermal.cs` and
`programs/mcu_util_485/`.

To find them, every source file here was compared with the 486 source files in `klippy/`, `src/` and `scripts/`
of Creality's public tree at commit `2a6fb6d0` and with the 166 in the printer's own `klippy/`, comments and blank lines left
out: runs of four or more equal lines, the same with all names masked, and functions of the same name. Two things were found
and need no such line. Three places of four lines are what many Klipper modules begin with or have for their state, such as
`self.printer = config.get_printer()` or `self.is_shutdown = True`. And the command declarations in
`firmware/main_and_nozzle/src/` are the ones Creality's public `src/prtouch_v3_compile.c` and `src/z_align_compile.c` show,
because the closed objects have them.

The firmware of the boards was compared the same way with the published libraries of their chip makers and with RT-Thread,
SEGGER RTT, mbed TLS and others. The table [above](#firmware) says what follows which.

## What is not here

- Any file out of the printer's firmware, but for three open files of Klipper's own (`tests/check_klipper/`): no image, no
  library, no whole configuration file. Sections of its configuration are here as an example
  (`notes/protocol/motor_control_wrapper.md`) and as input of the quick check (`tests/check_board.cfg`). The tools need a
  firmware image that you download from the vendor yourself.
- What cannot be written again: the eight trained networks of the camera checks, the screen's pictures and fonts, its three
  long legal texts, the sounds, and the certificate files. A build takes them from the firmware image you downloaded.
- Any key. Where a program needs one, its build takes it from the firmware image you downloaded. Some documents say that a
  key exists and what it is for, never its value.

## How this is checked

Before a release, a program compares every file here with Creality's firmware 1.1.7.0 and 1.1.8.0. It refuses 32 bytes or
more of program code or binary data in a row that also stand there, in whatever form they are written, and any piece of the
known keys.

It lets text through. The names, messages, commands and help texts of Creality's programs stand here word for word, because
Klipper, the screen and the slicer rely on them and the comparisons check them; the longest piece is the help text of
`mcu_util`, 753 bytes. What the screen says stands in `programs/texts/`. It also lets through tables that only count up, and
these parts of the firmware, which are builds of open projects or plain data:

- Python, pip and site-packages
- Fluidd
- klipper's documents and tests, sample prints
- OpenCV, FFmpeg
- system data
- screens and pictures

If you find something here that should not be, please open an issue.
