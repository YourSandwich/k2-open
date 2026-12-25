# Cameras

The live picture, the time lapse and the pictures for the AI checks. Two USB cameras can be connected, one for the chamber
and one at the nozzle. **No print needs them.** Without them there is no picture, no time lapse and no check for failed
prints.

Everything here was read from the programs, and the source was compared with Creality's on a PC. [What was seen on a
printer](testing.md#on-a-printer).

## When something is missing

| What you see | Why |
|---|---|
| No picture at all, and no message | a chamber camera that is missing or broken [brings none](../notes/issues/master_server.md#annoying-but-the-print-goes-on). Check its plug, then switch the printer off and on |
| No time lapse after a print with few layers | **It needs about 45 layers.** A print that you stop early can need more, for example 225 when 900 were planned. The film shows 15 pictures per second, and one shorter than 3 s is not made. These are the settings a printer starts with |
| The time lapse stops before the end | the raw film may have 300 MB, after that nothing is added. Only a very high print whose file does not say its height can get there |
| The last time lapse is gone | the raw film `/mnt/UDISK/timelapse/main_output.h264` is deleted when the next print starts. The finished one is in `/mnt/UDISK/creality/userdata/delay_image/video/` |
| No picture from a camera you put in yourself | the programs know 20 cameras by a name in their firmware, and end when it is another one |
| The live picture stands still or breaks up | a piece got lost on the way. It goes on with the next full picture |
| A sixth viewer sees nothing | `cam_app` serves five at a time |

## How it works

Each camera has a program of its own: `cam_app` for the chamber, `cam_sub_app` for the nozzle.

```
 USB camera --> hotplug --> auto_uvc.sh --> cam_app --> every picture --> libdelivery --> webrtc, webrtc_local --> live picture
                                              |
                                              +-- on request --> /mnt/UDISK/timelapse/main_output.h264
                                              +-- on request --> /mnt/UDISK/ai_image/main_capture.h264
```

| Program | What it does |
|---|---|
| `auto_uvc.sh` | starts and stops the camera programs when a camera comes or goes. Chamber: 1920 x 1080, 15 pictures per second. Nozzle: 1600 x 1200, 5 per second |
| `cam_app` | reads the chamber camera, which sends H.264 itself. Passes every picture on, and stores some when asked |
| `cam_sub_app` | reads the nozzle camera, which sends JPEG, and stores single pictures |
| `capture 0` | asks `cam_app` for one picture of the time lapse, `capture 0 1` for one second of them |
| `ai_capture 0`, `ai_capture 1` | asks for a picture for the [AI checks](ai_checks.md): the chamber as `main_capture.bmp`, the nozzle as `flowdetect_img/FlowIrImage<n>.jpg`, both in `/mnt/UDISK/ai_image/` |
| `libshm.so`, `libdelivery.so` | pass requests and pictures between the programs |
| `webrtc_local`, `webrtc` | the [live picture](#live-picture) in your network and in the phone app |
| `cam_util` | reads the version of a camera's own firmware when it is plugged in. **It can also overwrite it.** Nothing in this firmware starts that |

**The time lapse** is made by `master-server`. At each start it works out from the number of layers how many lie between two
pictures, and it runs `capture 0` after so many. With the settings of a new printer that is every layer of a print with up to
104 and every third of 1,200, and no film gets more than 554 pictures. After the print `ffmpeg` puts the pictures into an MP4
without encoding them again.

Its settings are under `delay_image`:

| Setting | What it is | Can be set |
|---|---|---|
| `switch` | turns it on | [from the local network](lan.md) and in the phone app |
| `frame` | pictures per second | from the local network |
| `interval` | layers between two pictures | from the local network, but the next start writes it anew |
| `minTime` | the shortest film in seconds | |

## Live picture

Two programs send the pictures of `cam_app` as WebRTC video. Both are built on the open project
[libpeer](https://github.com/sepfy/libpeer).

**In your network** `webrtc_local` does it, without internet and without an account. A page sends its offer to
[`/call/webrtc_local`](lan.md) and gets the answer back.

**In the phone app** `webrtc` does it. **No video leaves the printer before the app asks for it.**

1. The order comes over the open connection to [the cloud](cloud.md), with a key for this call.
2. `webrtc` connects to Creality's signalling server and names the printer's serial number, model and firmware version. That
   server, or the cloud connection itself, carries the messages that bring both sides together.
3. The video goes from the printer to the phone directly, or through a relay server when there is no direct way.
4. When the app ends the last call, the printer forgets the key. The connection stays until the signalling server closes it.

## Ask for a picture from your own program

A request is one byte of POSIX shared memory with a semaphore of the same name:

| Name | Who answers | Write | What you get |
|---|---|---|---|
| `main_timelapse` | `cam_app` | 1 for one picture, 2 for one second | added to `/mnt/UDISK/timelapse/main_output.h264` |
| `main_ai_image` | `cam_app` | 2 | three pictures in `/mnt/UDISK/ai_image/main_capture.h264` |
| `sub_ai_image` | `cam_sub_app` | 1 | the next `/mnt/UDISK/ai_image/flowdetect_img/FlowIrImage<n>.jpg` |

Then wait until the byte changes: 0 is done, 253 from `cam_sub_app` means that it could not write the file. Creality's
programs give up after 3 s. **Only one can ask at a time:** a second request overwrites the first. `ai_capture` takes a lock
file for that, `capture` does not.

## Read the live picture

`cam_app` publishes every H.264 picture with `libdelivery.so`, as station 100 under topic 10000. Station `N` listens on the
socket `/tmp/delivery_socketN`. A message is 4 bytes length, 4 bytes topic and then the data, 1 MiB at most.

1. Connect and send topic `0x10000` with your own station number.
2. Send topic `0x10001` with your number and the topics you want. `0x10002` ends that.

`cam_app` serves five at a time. For a slow one 16 messages wait, later ones are dropped.

**From another computer** [go2rtc](https://github.com/AlexxIT/go2rtc/blob/master/internal/webrtc/README.md#creality) can do
it, a free program that home automation uses. Since version 1.9.10 it knows Creality's way of asking. This is its own
example:

```yaml
streams:
  creality_k2p: webrtc:http://ADDRESS-OF-THE-PRINTER:8000/call/webrtc_local#format=creality
```

## On your own Linux

You need none of this. Both cameras are ordinary V4L2 devices, `/dev/video0` for the chamber, so any streamer should show the
picture. The nozzle camera needs power on [PF2](hardware.md#usb-screen-camera-sound).

If you want Creality's way all the same, `programs/camera/Makefile` builds `cam_app`, `cam_sub_app`, `capture` and
`webrtc_local` with the libraries of any 32-bit ARM Linux. [The Debian here](../linux/servers.md) does it, and shows the live
picture in Fluidd.

## Bugs in Creality's version

[What goes wrong with the cameras](../notes/issues/camera.md), the worst first, with what you can do about it.

## Try it on a PC

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
programs/camera/headers.sh                 # once, for webrtc: libpeer and the headers of its libraries
programs/camera/build.sh cam_app OUT       # or cam_sub_app, capture, ai_capture, libai_capture, libshm, libdelivery,
                                           # webrtc, webrtc_local, cam_util
tests/camera/parity.sh OUT                 # builds all ten and compares them with Creality's
```

The source is in [`programs/camera/`](../programs/camera). The firmware inside the cameras is not here.
