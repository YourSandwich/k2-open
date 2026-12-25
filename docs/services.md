# Creality's small services

Twelve programs and a library that run beside [`master-server`](master_server.md): what each of them does, what it talks to,
and what does the same on your own Linux. You need this page when you replace the system or one of these programs. What goes
wrong in them is in [their list of issues](../notes/issues/services.md).

| Program | What it does | On your own Linux |
|---|---|---|
| [`Monitor`](#the-four-servers) | starts Creality's servers again when one ends | any service manager does it |
| [`audio-server`](#the-four-servers) | beeps | without it the printer is silent |
| [`wifi-server`](#the-four-servers) | scans and joins Wi-Fi networks for the screen | any network manager |
| [`upgrade-server`](#the-four-servers) | runs Creality's update scripts | not needed |
| [`burn-server`](#burn-server) | meant for a laser head, engraves nothing | not needed |
| [`device_manager`, `ubus_call`](#device_manager-and-ubus_call) | tells the others about USB sticks, cameras, network cable and keyboard | a udev rule |
| [`device_query`](#device_query) | prints what `device_manager` knows | `ubus` does it |
| [`mdns`](#mdns) | announces the printer in the network | `avahi-daemon` |
| [`wipe_data`](#wipe_data) | factory reset. **Deletes files as root** | nothing to replace |
| [`calc_psd`](#calc_psd) | spectrum of the vibration test | Klipper does it in Python |
| [`boot-play`](#boot-play) | animation and sound at power-on | Plymouth |
| [`libCrLog.so`](#libcrlogso) | the older logger | not needed |
| [`gt9xxnew_ts.ko`, `tlsc6x.ko`](../programs/touch-drivers/README.md) | kernel drivers of the touch panel | `goodix` for the first |

## The four servers

| Program | What it does | A replacement has to |
|---|---|---|
| `Monitor` | asks `ps` for each of Creality's services every ten seconds or so and starts one that is gone | start again what has ended; any service manager does it |
| `audio-server` | plays beeps and sound files one after the other | read its queue; without it the printer is silent |
| `wifi-server` | scans, joins and leaves Wi-Fi networks for the screen, and tests whether Creality's cloud answers | answer its queue, or the screen shows no networks; the connection itself can come from any network manager |
| `upgrade-server` | runs Creality's scripts for a downloaded update: the CFS, the main board, the system | nothing: the update tools work without it |

### How they start and end

`/etc/init.d/app` starts all of them at the end of the boot, and `killall -9` ends them. A signal makes the three servers
write its name into the log and end; SIGHUP, SIGPIPE, SIGUSR1 and SIGUSR2 are only logged.

The file `/tmp/creality/monitor_execute_run` makes `Monitor` look at once instead of after its ten seconds. It then starts,
besides the four here and `master-server`: `app-server`, `display-server`, `web-server`, the two camera programs, and
`log_main` when the user has agreed to send usage records.

### What they talk to

Each server has two System V message queues with `master-server`. The frames are those of [the socket
page](../notes/protocol/master_server/contracts/sockets.md): origin, number, length, message.

| Program | Origin | Takes | Sends |
|---|---|---|---|
| `wifi-server` | 51 | 102 scan, 104 connect, 106 connect to a saved network, 108 tell the state, 110 disconnect, 112 forget a network | 103, 105, 109, 111, 113: the answers; 105 and 109 also by itself |
| `audio-server` | 52 | 802: the lengths of beeps and pauses in turn, or the path of a sound file | nothing |
| `upgrade-server` | 55 | 1602: a list of files, each with its kind (0 system, 1 main board, 4 to 7 CFS); 1605: the state in shared memory has changed | 1603: the same list with a state for each (11 waiting, 8 running, 7 done, 9 failed); 1604 once at its start: asks for 1605 |

Each also answers a greeting, with its own name, and logs message 5000.

### What they need from Linux

- all: System V message queues, `/bin/sh`, Creality's logger `libfmtlog-wrapper.so`
- `Monitor`: `ps`, `grep`, `wc`, the start scripts of `webrtc` and `report.sh`
- `audio-server`: `aplay`, `beep.sh` (the buzzer is PWM 6)
- `wifi-server`: Allwinner's closed `libwifimg-v2.0.so` over `wpa_supplicant`, `ping`
- `upgrade-server`: `mcu_reset.sh`, `/etc/init.d/mcu_update`, `/etc/ota_bin/local_ota_update.sh`, the shared memory of
  `master-server`

## burn-server

**It engraves nothing.** The name and the queue it shares with `master-server` belong to a laser head, but the program knows
two messages: 1500, a greeting, which it answers with "I am burn server!" (origin 54, number 1501), and 5000, which it writes
into its log. Every other number is logged as unknown. There is no G-code, no serial port and no laser in it. Creality never
starts it, and `master-server` sends it nothing.

**It was never run here with a laser head.**

## device_manager and ubus_call

`device_manager` keeps the state of five things that can be plugged in, and tells everybody who listens when one changes. It
offers one ubus object for each, with the two methods `status` and `set_state`; after every `set_state` it sends the
notification `ping` with the new state. `master-server` listens to it.

| Object | State | Who sets it |
|---|---|---|
| `udisk` | `mount` 0 or 1 and `path`, for two sticks | the hotplug script, through `ubus_call` |
| `ethernet` | `plugged` | the hotplug script |
| `usb_keyboard` | `usb_keyboard_plugged` | the hotplug script |
| `laser` | `laser_plugged` | `refresh_device_status` at the start; no other caller was found |
| `camera` | `online`, for the main camera (`type` 0) and the second one | the camera programs, `refresh_device_status` at the start |

**Do not plug in a stick you do not know.** On each new one it looks for some files of the maker's that start factory tests
or the reset.

`ubus_call` is OpenWrt's `ubus` command cut down to one call: `ubus_call udisk set_state 1 /mnt/exUDISK`.

**On your own Linux** neither is needed: klippy does not use them, and a udev rule runs what you want when a stick, a camera
or a keyboard comes or goes.

## device_query

A test tool: it prints the state of the five objects above as JSON, one line each, then a line for every change until it is
ended. `ubus call udisk status` and `ubus subscribe udisk` do the same. Nothing in the firmware calls it.

## mdns

It announces the printer on the local network as `_Creality-<serial number>._udp.local`, port 5353, so that other programs
find it, and answers questions about that name. It is the example program of the [mdns](https://github.com/mjansson/mdns)
library, version 1.4.2, by Mattias Jansson. Creality added the wait for an address of `eth0` or `wlan0`, the port, two texts
and some output. With `--discovery`, `--query` and `--dump` it still does what the example does.

**On your own Linux** `avahi-daemon` does the same with one file in `/etc/avahi/services/`, follows the address when it
changes, and says goodbye when it ends.

## wipe_data

The factory reset. It waits on a local socket for the word of `master-server`, deletes the settings and, for the full reset,
the user's files, and starts the printer again. **It deletes files as root: never start it on a machine you need.**

**On your own Linux** there is nothing to replace: you set your system up again the way you did the first time.

## calc_psd

Computes the spectrum of a vibration test for the input shaper. Klippy's `shaper_calibrate.py` starts it, and both talk
through shared memory:

- **In:** `psm_samples`, a 4-byte count of all bytes used, then rows of four doubles: time, x, y, z. It is removed after
  reading.
- **Out:** `psm_freq`, `psm_px`, `psm_py` and `psm_pz`, arrays of doubles. Klippy removes them.
- **Exit code:** 0, or 1 without readable samples.

It is `_psd` and `calc_freq_response` of Klipper's own `shaper_calibrate.py` in C++: windows of half a second or a little
more that overlap by half, a Kaiser window with beta 6, and the mean of all windows. It uses NumCpp 2.8.0 and the image's
kissfft.

**On your own Linux** you do not need it: Klipper computes the same in Python with NumPy.

## boot-play

Shows the animation at power-on and plays the start sound. `/etc/init.d/play` starts it at S01 as `boot-play boot`; it runs
two processes:

- **Animation:** reads `/usr/res/boot-play/desc.txt`: width, height and frames per second, then a line per part with its
  type, count, pause and folder. It decodes the JPEG files with Allwinner's decoder, shows them on the video layer and ends
  when `/tmp/load_done` appears, which the screen program creates.
- **Sound:** runs `/sbin/music-play /usr/res/boot-play/boot.mp3`.

It ends when both have ended, or after 150 seconds. It is `boot-play` of Allwinner's SDK, which Creality also published in
[sonic_pad_os](https://github.com/CrealityTech/sonic_pad_os). The drawing on `/dev/fb0` comes from the image viewer fbv.

**On your own Linux** it only looks nice; Plymouth does the same.

## libCrLog.so

The older of Creality's two loggers (the newer one is `libfmtlog-wrapper.so`). Besides `device_manager`, the camera programs,
`mcu_util_485` and the cloud's video program link it. A program opens it with a folder and a name, and gets `<name>.log` in
there. At 1 MB the file is packed as `<name>.log.1.gz`, the older one moves up to 2, and more are not kept. A file
`log_config.json` in the same folder sets the lowest level and whether lines go to the file or to the terminal; it is made at
the first start.

**On your own Linux** only Creality's programs need it. Yours have the system log.
