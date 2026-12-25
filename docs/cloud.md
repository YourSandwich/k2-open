# The cloud and the phone app

What your printer sends to Creality, when, and what the phone app can do with it. **No print from the screen or from your
network needs any of this.**

## What leaves the printer

**The switch is the privacy agreement on the screen.** A new printer starts with "no".

- **Until you accept it** the printer does not register and keeps no connection open, except during a [factory
  reset](#a-factory-reset-does-not-ask). Three things go out all the same: the first table below.
- **You find the page again** in the settings. If you take your consent back there, the printer deletes your account file and
  closes the connection.
- The same yes or no also sets the switch for sharing usage records.

**To send nothing at all,** do not accept the agreement, and block the printer's way to the internet in your router, because
of the search for updates and the factory reset. Fluidd and [your own programs](lan.md) do not need it.

**Without your agreement**

| When | What is sent |
|---|---|
| once in 24 hours, and when the screen or a program in your network asks for an update | model, serial name, versions of the system and the CFS. When there is an account, also its number and its key |
| the screen asks for Creality's list of filaments | only what every web request carries, see below |
| during a [factory reset](#a-factory-reset-does-not-ask) | the MAC address of the network card, factory serial number, model, and then the open connection of the next table until the printer restarts |

**With your agreement, also without an account**

| When | What is sent |
|---|---|
| after the start | the MAC address of the network card, factory serial number, model |
| all the time, over a connection that stays open | measured and wanted temperatures, fans, position, progress, time left, layer, error numbers, name of the printed file, what was put into the CFS, name of the printer and **its address in your network** |
| from time to time, when the printer has little to do | usage records: every print with its file name, filament, temperatures and errors, **photos of the chamber**, the name of your Wi-Fi, your address in the network and on the internet, the MAC address, whether root is unlocked. After an error also the last 200 lines of the logs of Klipper, the main program, the screen and the system |

**With your agreement**

| When | What is sent |
|---|---|
| the cloud asks | list of your print files and time lapses, hours printed, free space, content of each CFS slot, objects of the running print |
| you open the [live picture](cameras.md#live-picture) in the app | serial number, model and firmware version to Creality's signalling server, then the video to the phone or a relay server |

**With an account**

| When | What is sent |
|---|---|
| you start a print on the screen or from your network | file name, model, checksum of the preview picture. The picture itself when the cloud asks for it |
| your own filament profiles are fetched | nothing about them |

**When you send it, or the app orders it**

| What | What is in it |
|---|---|
| a log, on the screen's service page | the logs of Creality's programs and of Klipper, the system log, the folder with the printer's settings, `printer.cfg`, the history of your prints |
| a time lapse, there too | the video, its name and size. It is never sent by itself after a print |

Every web request also carries the printer's serial name, its versions, the language and the time zone.

**Where it goes:** Creality's web interface, Creality's message server, Alibaba Cloud's file storage and Alibaba Cloud's
video service. There is one set of them for China and one for the rest of the world. Their names are not in this repository:
the build reads them from the image.

**Who sends it:** `app-server` with the library `libcrealitycloud.so`. Usage records, and with them pictures of the [AI
checks](ai_checks.md#what-leaves-the-printer), are sent by another program. The live picture is sent by `webrtc`, and [only
when the app asks for it](cameras.md#live-picture).

### A factory reset does not ask

`master-server` first tells `app-server` to forget the account. That deletes the account's files and then opens the
connection again at once, without a look at the agreement. So a printer whose owner never accepted it registers with
Creality. The connection ends when the printer restarts at the end of the reset, and after that it waits for the agreement
again.

**If you do not want that,** unplug the network cable and turn off Wi-Fi, and start the reset on the screen.

## What the app can do from outside

The printer carries out what comes over the connection. **It does not check for an account itself.** Whether the server lets
an order through without one is not known.

| | |
|---|---|
| **print** | load a file from an address and print it, start a file on the printer, continue after a power cut, pause, stop, leave out an object |
| **move and heat** | homing, position, bed mesh, vibration test, nozzle, bed, chamber, fans, **any line of G-code** |
| filament | load and unload, set the slots of the CFS, dry in the CFS Pro |
| **delete** | print files, time lapses, all logs, the history. Never the file that is being printed |
| **update** | start an update while the printer is idle, or switch on updates at night: between 2 and 4 o'clock, only when idle |
| settings | speed, flow, light, name of the printer, AI checks, time lapse |
| errors | try again, give up, close the message |

While a forced update is waiting, the printer refuses every order but the update.

## For a server or an app of your own

The protocol is JSON, over HTTPS for single requests and over MQTT for the open connection. The MQTT part is the device
interface of the open project [ThingsBoard](https://thingsboard.io/):

| Direction | Topic | Content |
|---|---|---|
| from the printer | `v1/devices/me/telemetry/<number>` | values that change often. The next packet waits until the server has sent this one back, or 30 s |
| from the printer | `v1/devices/me/attributes` | the other values |
| to the printer | `v1/devices/me/rpc/request/<number>` | an order or a question: `{"method": "set", "params": {"nozzleTemp2": 200}}` |
| from the printer | `v1/devices/me/rpc/response/<number>` | the answer: `code` 0 or -1 with `msg`, or the values |

After connecting, the printer sends every value once and then what changed. Each value has a number that says how often: 0 is
at once, 2 and 6 or more are seconds, 1 and 3 mean that it is looked at every 6 or 3 s, 65535 is only when asked.

```
 stopped --> registering --> connecting --> sends all values once --> running
              ^      |           ^                                       |
              +-30 s-+           +----------- connection lost -----------+
```

The registration is signed with a key from Creality's image, which is not in this repository. The requests are in
`programs/cloud/src/cloudTools/httpServer.cpp`, one function each, the orders in `programs/app_server/Method/setmethod.cpp`.

| File on the printer | What it holds |
|---|---|
| `user_info.json`, `user_avatar.png` | your account and its picture, the first encrypted |
| `tb_info.json` | the printer's key for the message server, encrypted |

Both are deleted when another set of servers is chosen, and by a factory reset.

## Bugs in Creality's version

[What goes wrong with the app and the cloud](../notes/issues/app_server.md), the worst first, with what you can do about it.

**The connection is weakly protected:** the web requests do not check the server's certificate, the message connection is not
encrypted, and the account's key can appear in the log.

## Try it on a PC

```bash
tests/master_server/headers.sh             # once, and tools/stock_image.sh
programs/cloud/build.sh OUT                # OUT/libcrealitycloud.so
programs/services/build.sh app-server OUT
python3 -I tests/master_server/static_parity.py tests/cloud/parity/httpServer.tsv
python3 -I tests/master_server/whole_parity.py OUT/libcrealitycloud.so usr/lib/libcrealitycloud.so
tests/services/start_diff.sh app-server OUT/app-server OUT/start
```

The last three lines compare with Creality's: one source file function by function, the whole library, and how `app-server`
behaves. Both programs are the same bytes in everything that is loaded.

`start_diff.sh` starts Creality's `app-server` and the one from here, each in a container without a network and with a
made-up cloud. Both get the messages of `master-server`, the orders and questions of the phone app, downloads, a log to send,
updates, a broken connection and a factory reset. Messages, log, commands and files were the same. They were the same, too,
with the cloud library from here behind the `app-server` from here (`K2_CLOUD=OUT/libcrealitycloud.so`). A video that is sent
to the end is not in it.

The sources are [`programs/cloud/`](../programs/cloud) and [`programs/app_server/`](../programs/app_server/README.md).
