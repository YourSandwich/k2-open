# Creality's own servers on Debian

For anybody who wants the touch screen, the buzzer, the cameras or the screen's Wi-Fi page on [this Debian](README.md). **A
print needs none of them:** Moonraker and Fluidd start and watch it alone.

In the emulated printer Klipper, `master-server`, `audio-server` and the touch screen run together,
and the screen's pages are the same pictures as Creality's ([how to test it](checks.md)).

## Start them

They are off by default. `--services` puts them in:

```bash
linux/build.sh --services ~/.cache/k2-open/system-services
linux/run.sh ~/.cache/k2-open/system-services
```

The folder of a run has their logs in `servers` (in slow motion they stay empty), and `screen.png` is what the screen showed.

**Do not pass that image on.** It holds things from your own firmware 1.1.8.0: a key with which `master-server` encrypts one
of its files, three passwords, the pictures of Creality's screen, and Creality's material tables and test prints. Without the
switch the build takes none of that.

## Which of them run

`master-server` is what Creality's programs for the screen, the phone app and the local network talk to. The screen's is in
this image, the other two are not.

| Creality's program | On Debian | Why |
|---|---|---|
| `master-server` | started, after Klipper | keeps the settings, the CFS slots and the print history, and prepares prints for the screen, the app and the page |
| `audio-server` | started, after `master-server` | the buzzer; this printer has no other sound |
| `display-server` | started, after `master-server` | [the touch screen](../programs/display_server/README.md): Creality's 71 pages in 11 languages |
| `wifi-server` | started, after `master-server` | the screen's Wi-Fi page. Creality's program needs a closed library of the chip's maker, `libwifimg-v2.0.so`. Here `wifimg/wifimg.c` takes its place and talks to Debian's `wpa_supplicant` |
| `cam_app`, `cam_sub_app` | started by udev when a camera is plugged in (`disk/etc/udev/rules.d/70-k2-cameras.rules`), so on the disk alone | the chamber and the nozzle camera: live picture, time lapse, single pictures. They ask for no camera's name here, so any will do that sends H.264 or JPEG |
| `webrtc_local` | started with the chamber camera | the live picture. Fluidd shows it: `start/live-picture` passes the browser's call on, because the two speak different dialects of WebRTC. It listens to this machine alone here: who may see the picture is then Fluidd's matter |
| `Monitor` | left out | it starts a program again that has ended. systemd does that (`Restart=always`), with `k2-printer` nobody does |
| `upgrade-server` | left out | it runs Creality's update scripts, and Debian updates itself. **Without it an update must not be started from a screen:** `master-server` would call itself busy until its next start |
| `ai_capture`, `cam_util`, `webrtc` | left out | pictures for the AI checks, which this system does not have; the cameras' own firmware; the live picture in the phone app |
| `ubusd`, `device_manager` | left out | they tell `master-server` about USB sticks, cameras and the laser. With `ubusd` and no camera it looks for one five times and says nothing; without `ubusd` it does not look for one |

## It cannot flash a board here, and that has to stay so

When Klipper reports that the main or the nozzle board does not answer in time, `master-server` stops Klipper, switches the
boards off and on and writes the board's firmware, **without asking.** It does that by calling `/etc/init.d/klipper`,
`/usr/bin/mcu_reset.sh` and `/etc/init.d/mcu_update`.

None of the three is in this system, so all that comes of it is a few lines on its console. **Do not add them,** not even as
links to the services of this folder.

## Good to know

- **A new printer refuses every print from a screen** until its first self-test is done. `master-server` keeps that in
  `/mnt/UDISK/creality/userdata/config/system_config.json`. A copy of your printer's own folder brings the answer with it
  ([step 4](ON_THE_PRINTER.md#step-4-go-in-and-load-every-part-once) of part A). Prints from Fluidd do not ask.
- **A factory reset from the screen** deletes Klipper's and Moonraker's configuration too, as on Creality's system. The start
  scripts put the one of the image back, not yours. Then restart the printer yourself. Your print files stay: Creality's
  `wipe_data`, which would delete them and restart the printer, is left out.
- **On the disk for the printer:** `linux/disk.sh` puts the servers there too when its folder was built with `--services`.
  Like Klipper they are not enabled there. After Klipper has met the boards, this is yours:

  ```bash
  systemctl enable k2-master-server k2-audio-server k2-display-server k2-wifi-server
  ```

<details><summary>What <code>--services</code> brings besides, and from where</summary>

| Need | From |
|---|---|
| json-c, protobuf-c, JsonCpp, OpenSSL 3, libjpeg, libpng, inotify-tools, FreeType | Debian. Creality has older versions of most, OpenSSL 1.1 for one. The newer FreeType draws the edges of the letters a little otherwise |
| the screen's font, 10 MB, and its icons | your firmware image. The font lies in `/mnt/UDISK/font`, because a slot of the printer has no room for it. Without the font `display-server` does not start and says so |
| `ffmpeg` and libavformat, for time-lapse videos | built from FFmpeg 5.1.9 with nothing but H.264 into `.mp4`. Debian's would bring 80 more packages, 116 MiB |
| libubox and libubus, OpenWrt's | built from source at Creality's versions; Debian 12 has no package of them. `master-server` links them also when `ubusd` is missing |
| `ps`, `killall`, `ping`, `ifconfig` as BusyBox has them, and `7z` | Debian's `busybox` and `p7zip-full`, 5 MB. The four lie in `/usr/lib/k2/busybox`, where only these servers find them. `7z` unpacks `.3mf` files and packs the logs that the screen writes to a USB stick |
| the logger, `libfmtlog-wrapper.so` | `programs/fmtlog/`: two public libraries and Creality's changes to them |
| `get_sn_mac.sh` | the stand-in of `tests/emulator/bin`: the right model, and a **made-up serial number and network address**. The real ones are in the processor's key store |
| `beep.sh`, `brightness.sh`, `screen.sh` | written new ([`services/`](services)). Klipper's spool holder calls the first one too |
| `nozzle_cam_power.sh` | written new. The nozzle camera has no power until a check or a print asks for it |
| GLib, libnice, libsrtp2, libwebsockets, cJSON | for the live picture. GLib, libwebsockets and cJSON are Debian's. libnice, without the part that opens ports in a router, and libsrtp2 are built from their sources |
| the script for the time zone | nothing. `master-server` writes a line into its log and continues |

</details>
