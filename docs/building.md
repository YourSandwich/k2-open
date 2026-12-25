# Building

The build makes the files for the printer on your PC. It touches no printer: that is what [install/](../install/README.md) is
for. Nothing here makes an image of the whole system.

If you start with an empty folder, fetch this repository first. All commands on this page run inside it:

```bash
git clone https://github.com/YourSandwich/k2-open && cd k2-open
```

| You want to | Read |
|---|---|
| build everything for the first time | [What you need](#what-you-need), then [Everything for the printer](#everything-for-the-printer) |
| build only the Klipper modules, or one of them | [Only the Klipper part](#only-the-klipper-part) |
| change something and put it on your printer | [Change something](#change-something) |
| build one program alone, without the rest | [One program beside Klipper](#one-program-beside-klipper) |
| build the firmware of a motor, a belt, the tag reader or a CFS | [The other boards](#the-other-boards) |
| try a Linux without Creality's programs on your PC | [Debian in place of Creality's system](#debian-in-place-of-crealitys-system) |
| know why a build stopped | [When it fails](#when-it-fails) |

## What you need

A PC with x86-64 Linux. On Debian 13 this installs what `./build.sh --all` needs. Nothing after it needs root:

```bash
sudo apt install podman qemu-user-static curl git cpio squashfs-tools patch bzip2 xz-utils binutils python3 rustup
rustup default 1.99.1
rustup target add armv7-unknown-linux-gnueabihf
```

**Then log out and in once,** or `podman` does not start.

On another system, or for another part of this page, you need these:

| For | Packages |
|---|---|
| `./build.sh` | rootless `podman`, `qemu-user-static` (registered for ARM programs), `curl`, `git`, `cpio`, `squashfs-tools` 4.5 or later, `patch`, `bzip2`, `xz`, and Rust with the target `armv7-unknown-linux-gnueabihf` |
| `./build.sh --all` | these and `binutils`, Python 3.9 or later |
| the tag reader at the spool holder and the CFS | `clang`, `lld` and `llvm` |
| Debian, and the emulated boards | [Renode](https://renode.io) 1.17.0, for `linux/test_disk.sh` also `qemu-system-arm` |

### Creality's firmware image

The build needs it too and fetches it by itself: `tools/stock_image.sh` downloads version `1.1.8.0` from Creality's own
server, checks its sum and unpacks it to `~/k2-firmware/1.1.8.0/rootfs`. You can also run this script alone.

**If Creality's address is gone one day,** the script names the file it needs and its SHA-256, and stops. The file is
`CR0CN240110C10_R_202611020923_ota_img_V1.1.8.01.img`, 146 MB. When you have it from somewhere else, run
`tools/stock_image.sh FILE`: it checks the sum in the same way and unpacks it. Another version does not fit. [Creality's
download page](https://www.creality.com/pages/download-k2-plus) is no help there: it has older versions only.

To keep these files in other places, set two variables: `K2_ROOTFS` is the folder with the unpacked image, `K2_CACHE` is the
folder for everything the scripts build (default `~/.cache/k2-open`).

## Everything for the printer

```bash
./build.sh --all
```

This builds the Klipper part, the firmware of the main and nozzle board, and 30 of Creality's programs and libraries: the
touch screen, the app, the interface for your network, the cloud library, the cameras, the AI checks and the services. It
fetches the headers and makes the containers itself. Each of the 30 is compared with Creality's file, and the build stops
when one does not load the same bytes.

| What it takes | The first time |
|---|---|
| Time | about 20 minutes on four cores of a current PC, and the download of the image (146 MB) on top |
| Memory | 4 GB |
| Disk | 3.3 GB: 1.4 for the containers, 1.5 in `~/.cache/k2-open`, 0.4 for the unpacked image. Rust takes about 1.7 GB more, if you have none |

A second call takes seconds when nothing has changed, else it builds what has changed. The Klipper modules, the C library and
the two boards count as one part: a change in one of them takes five minutes to half an hour, by how busy the PC is.

**When it went through,** the build says `== built in` with the folder and the number of files. [Put it on the
printer](../install/README.md) is the next step. `build/` is laid out like the printer, for example
`build/usr/bin/master-server`. `build/list.tsv` has a line for each file and is written last, so without it the build did not
go through:

| Column | What it says |
|---|---|
| 1 | the path on the printer |
| 2, 3 | the SHA-256 of Creality's file and of yours. They differ in parts that no program loads, like the compiler's name |
| 4 | the size of yours |
| 5 | `same`: loads the same bytes as Creality's. `built`: not compared here (the Klipper modules and the C library, also when you changed them). `changed`: [your own version](#change-something) of a program or a board |
| 6 | `install`: `install/install.sh` puts it on a printer. `keep`: it does not. That is the firmware of the boards, `boot-play`, `wipe_data`, the two that nothing starts, `burn-server` and `device_query`, and with `--vendor` the chip maker's nine files |

**Do not publish `build/`.** Creality's server names, keys and passwords are not in this repository. The builds take them
from the image you downloaded, so they are in the finished programs.

**Nine small files of the chip maker are left out.** Their sources lie on other people's servers, and most of them have no
open licence. Your printer does not need them from you, and `install/` never exchanges them. To build and compare them too:

```bash
./build.sh --all --vendor
```

When one of these sources is gone, the build names the file, leaves it out and goes on with the rest. A later call tries it
again. [What the nine files do](../programs/vendor-tools/README.md).

## Only the Klipper part

```bash
./build.sh
```

This takes about 10 minutes on four cores the first time, most of it in an emulated compiler that prints nothing for a while.
The files lie in the same `build/`, with the same list:

| In `build/usr/share/klipper/` | What it is |
|---|---|
| `klippy/extras/*.so` | the five modules |
| `klippy/mymodule/mymovie*.so` | the move planner |
| `klippy/chelper/c_helper.so` | the C library |
| `fw/F008/*.bin` | the firmware of the main and nozzle board, compared with Creality's byte for byte |

After that, each part can be built alone. `OUT` is a new folder for the result, another one each time:

| Command | Builds |
|---|---|
| `klipper/toolchain/cython_build.sh klipper/modules/box_wrapper.py` | one module, into `~/.cache/k2-open/cython/` |
| `klipper/toolchain/cython_build.sh klipper/modules/mymodule/move.pyx mymovie` | the move planner |
| `klipper/chelper/build.sh OUT` | the C library |
| `firmware/main_and_nozzle/build.sh --ours noz0_130 OUT` | the nozzle board. `mcu0_140` is the main board |

The modules are built with Creality's versions of Cython (0.29.21) and GCC (8.3.0) and with its options. With the version of
Rust named under [What you need](#what-you-need) you get the same bytes on every PC. A newer one works too.

## Change something

An example that moves nothing: another name on the screen's page "About this printer", the last row of the settings' first
page. Before step 2 read [what to do before you put anything](../install/README.md#before-you-put-anything) and [how to get
root](../install/README.md#root-on-the-printer). `PRINTER` is the printer's address.

1. Edit and build:

   ```bash
   sed -i 's/labelModel, "K2 Plus"/labelModel, "My K2 Plus"/' programs/display_server/k1_horizontal_ui/ui_Screen_AboutDevice.c
   ./build.sh --all --changed display-server
   ```

2. Look. This changes nothing on the printer:

   ```bash
   install/install.sh PRINTER look display-server
   ```

3. Put it on the printer:

   ```bash
   install/install.sh PRINTER put display-server
   ```

4. Switch the printer off, wait ten seconds, switch it on, and run `install/install.sh PRINTER check`.
5. Take it off again with `install/install.sh PRINTER back`, switch the printer off, wait ten seconds, switch it on. Then undo
   the change with `git checkout programs/display_server/k1_horizontal_ui/ui_Screen_AboutDevice.c` and run `./build.sh --all`
   again: until then `build/` keeps your version, and the next `put` sends it.

`--changed` says that this program is meant to differ from Creality's, and may stand there several times. Without it the
build stops and says where the two differ. A further call with the same names builds only what you edited since, and `look`
and `check` name the program as your own version.

For a change of your own:

- **Which file?** The page of each part in [docs/](README.md) names it, and each folder below `programs/` has a page.
- **A Klipper module** is one file in `klipper/modules/`. `./build.sh` is enough for it, without `--changed`, and `put
  box_wrapper` puts in this one alone. These modules move motors, heat and cut: try the change on the [emulated
  printer](../tests/emulator/README.md) first.
- **Try it on the PC first.** [The whole printer](../tests/emulator_runs/README.md#the-whole-printer) runs your program with
  all the others and with emulated boards. For a page of the screen, `tests/display_server/pages_diff.sh` makes pictures of
  it beside Creality's.
- **What several programs read must stay the same in all of them:** the messages between them, and the shared state in
  [`ShareState.h`](../programs/master_server/include/ShareState.h). Change it in one and the others read nonsense.
- **Firmware of the main and nozzle board:** most of its source is Klipper as Creality published it, which the build
  downloads. Change that with a patch, as in [Put the heater safeguard
  back](../firmware/main_and_nozzle/README.md#put-the-heater-safeguard-back). The files in `firmware/main_and_nozzle/src/` go
  into both boards. Build one board alone first, that takes a minute: `firmware/main_and_nozzle/build.sh --ours mcu0_140 OUT`,
  and `noz0_130` the same way. When your change is in it, the last line says that the two files differ. Then
  `./build.sh --changed mcu0_140 --changed noz0_130`: a board named like this is meant to differ from Creality's. Without it
  the build stops at its end and names the boards. To undo, `git checkout` the file and run `./build.sh` again.
  `install.sh` does not write the boards, [Flash the boards](flashing.md#main-and-nozzle-board) says how.
- **If the changed program does not run,** `check` names it, and `install/install.sh PRINTER back` [brings
  Creality's](../install/README.md#take-it-off-again).
- **Pass on your source, not the finished file.** The file has Creality's keys in it, and the GPL asks for the source anyway.

## The other boards

**Write one of these to a board only the way [Flash the boards](flashing.md) says.**

What the words in the commands stand for:

| In the command | What it is |
|---|---|
| `$F` | the folder of Creality's firmware files: first give `F=~/k2-firmware/1.1.8.0/rootfs/usr/share/klipper/fw` |
| `MRS` | WCH's compiler package `MRS_Toolchain_Linux_X64_V240.tar.xz`, which you download from [MounRiver](https://www.mounriver.com/download). The scripts check its sum and run it without a network |
| `GCC` | Arm's compiler package `gcc-arm-none-eabi-9-2019-q4-major-x86_64-linux.tar.bz2`, which you download from [Arm](https://developer.arm.com/downloads/-/gnu-rm) |
| `OUT` | a new folder for the result, another one each time |

| Board | Command | Result |
|---|---|---|
| belt | `firmware/belt/build.sh MRS $F/F008/belt/bet0_023_C03-bet0_000_001.bin` | Creality's image, byte for byte |
| motors x, y, z, z1 | `firmware/motor/build.sh MRS $F/F008/motor/mot0_023_C30-mot2_002_081.bin` | the same functions, 1,852 bytes longer |
| extruder motor | `firmware/motor/build.sh MRS $F/F008/mot0_022_C30-mot2_002_081.bin` | the same functions, 1,876 bytes longer |
| tag reader at the spool holder | `firmware/rfid/build.sh OUT $F/F008/rfid/rfd0_010_G21-rfd0_000_010.bin`, then `firmware/rfid/link.sh OUT` | the same functions, from another compiler |
| CFS | `firmware/cfs/image/build.sh $F/cfs/cfs0_050_G32-cfs0_000_153.bin OUT` | the box's own program function for function, 36,572 bytes shorter |
| CFS Pro | `firmware/cfs_pro/build.sh GCC $F/cfs/cfs6_100_G31-cfs6_236_000.bin OUT` | Creality's image, byte for byte. Digits, pictures and keys in it are taken from the image you name |

More about each: [firmware/](../firmware/README.md).

## One program beside Klipper

`./build.sh --all` builds most of these. To build one alone you need two containers and the headers of the libraries, once:

```bash
podman build --arch arm -t localhost/k2-chelper-buster klipper/toolchain/chelper
podman build --arch amd64 -t localhost/k2-protoc-c tests/protobuf
tests/master_server/headers.sh ~/.cache/k2-open/ms_headers calc_psd
```

After an update of this repository a build may stop and name a header script. Run that script again. The build then compiles
everything anew that used the old headers.

| Command | Builds |
|---|---|
| `programs/master_server/build.sh OUT` | `master-server` |
| `programs/services/build.sh NAME OUT` | `app-server`, or one small service: `Monitor`, `audio-server`, `wifi-server`, `upgrade-server`, `burn-server`, `device_manager`, `device_query`, `ubus_call`, `mdns`, `wipe_data`, `calc_psd`, `boot-play` or `libCrLog` |
| `programs/web_server/build.sh OUT` | `web-server`, the interface for programs in your network |
| `programs/fmtlog/build.sh OUT` | the logger |
| `programs/mcu_util/build.sh OUT`, `programs/mcu_util_485/build.sh OUT` | the flashing tools |
| `programs/keybox/build.sh OUT` | the tool for serial number and address |
| `programs/vendor-tools/build.sh PART OUT` | the [chip maker's small tools](../programs/vendor-tools/README.md): `libwifimg`, `libwirelesscom`, `libuapi`, `tinymp3`, `libsetlbf` or `ota-burnboot`. It downloads their sources |
| `programs/display_server/build.sh OUT` | `display-server`, the touch screen. It needs LVGL too: `tests/display_server/headers.sh` once |
| `programs/camera/build.sh NAME OUT` | one program or library of the cameras: `cam_app`, `cam_sub_app`, `capture`, `ai_capture`, `libai_capture`, `libshm`, `libdelivery`, `webrtc`, `webrtc_local` or `cam_util`. The two `webrtc` need `programs/camera/headers.sh` once |
| `programs/cloud/build.sh OUT` | the cloud library |
| `programs/ai/build.sh NAME OUT` | the [AI checks](ai_checks.md#try-it-on-a-pc): `ai_engine`, `libncnn_yolov5`, `detection`, `yolo_attention` or `EMdetection`. They need more headers, once |

`tests/master_server/build.sh OUT FILE.cpp` compiles single files.

## Debian in place of Creality's system

```bash
linux/run.sh --web ~/.cache/k2-open/system
```

This builds Debian 12 with Klipper, Moonraker and Fluidd, starts it against emulated boards, and shows Fluidd on
<http://127.0.0.1:4408>. See [linux/](../linux/README.md).

## When it fails

- **"build.sh needs ...":** this is missing on your PC, and nothing was built. [What you need](#what-you-need) has the
  packages.
- **"... was not built, see ...":** the file named there has the reason. After you have put it right, give the same command
  again: what is built already is kept.
- **"The download failed." or "What came from Creality's address is not the image ...":** look at your own connection and try
  once more. If Creality's address is gone, you need the file from somewhere else: [Creality's firmware
  image](#crealitys-firmware-image).
- **Exit code 125:** `podman` could not start. Read its last line and run the command again.
- **`curl: (22) The requested URL returned error: 429`:** a download server is busy. The build waits and asks again, up to
  five times. If it stops all the same, start it again later: what is there already is kept.
- **"left out, a source is missing":** one of the chip maker's files was not built. The line ends with the address that did
  not answer, or that gives another file now. Everything else is there.
- **"GCC compiler not found. Skipping compilation."** is a good sign: Klipper uses the `c_helper.so` it came with.
- **A module that needs a newer glibc** does not load on the printer, which has 2.29. The scripts stop when a file asks for
  more.
