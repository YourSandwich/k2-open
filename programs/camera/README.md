# Camera programs

Source for the programs of firmware `1.1.8.0` that read the two cameras and pass the pictures on. How they work together, and
how to ask for a picture from your own program, is on [Cameras](../../docs/cameras.md), Creality's bugs are in [the
list](../../notes/issues/camera.md).

| Folder | Becomes | What it does |
|---|---|---|
| `cam_app/` | `cam_app` | reads the chamber camera, passes on every picture, keeps the film of the time lapse |
| `cam_sub_app/` | `cam_sub_app` | reads the nozzle camera and stores single pictures |
| `capture/` | `capture` | asks `cam_app` for a picture of the time lapse |
| `ai_capture/` | `ai_capture`, `libai_capture.so` | asks for a picture for the AI checks, and decodes the one of the chamber |
| `webrtc/` | `webrtc`, `webrtc_local` | the live picture, for the phone app and in your network. Built on the open project libpeer |
| `libdelivery/` | `libdelivery.so` | passes the pictures from one program to several others |
| `libshm/` | `libshm.so` | one byte of shared memory for each kind of request |
| `cam_util/` | `cam_util` | reads the version of a camera's own firmware, and can overwrite it. The page above says when |
| `common/`, `include/` | - | what several of them share: the list of known cameras, the local sockets |

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
programs/camera/headers.sh                 # once, for webrtc
programs/camera/build.sh cam_app OUT       # one of them, by the name in the second column without .so
tests/camera/parity.sh OUT                 # all of them, compared with Creality's
```

In `cam_app` the build puts Creality's reader of a picture's header, [out of your
image](../../docs/testing.md#two-parts-out-of-your-image), in the place of `h264_sps.cpp`. `K2_OWN_PARTS=yes` before the
command takes the one written here.

`cam_app`, `cam_sub_app`, `capture` and `webrtc_local` also build with the compiler and the libraries of another 32-bit ARM
Linux, each without a library of Creality's: `make -C programs/camera WEBRTC=... OUT=...`, the head of the `Makefile` says
what it wants. `linux/Containerfile` does it for Debian 12.

`flags.sh` has the compiler's switches for each file. Creality used different ones, and a file built with the wrong ones does
the same but is not equal.
