# Touch screen

For a screen program of your own, or a new Linux with a screen. Creality's program is
[`display-server`](../programs/display_server). Its source builds, and it starts on a PC and on a printer.

What is marked *OpenK2OS* comes from that [open project](https://github.com/sjkelly/OpenK2OS), which runs Linux 6.18 on real
K2 printers.

## What you have

| Part | What it is | What you use | Watch out |
|---|---|---|---|
| processor | two Cortex-A7 cores with NEON, 32 bit, up to 1.2 GHz, on some printers 1.1 | `armv7`, hard float | Klipper runs on the second core. Keep the screen off it |
| memory | 512 MB, Linux gets 494,856 kB (OpenK2OS) | | no swap, and Creality's servers run beside Klipper |
| graphics | **no graphics chip**, only a 2D copier, `/dev/g2d` | draw with the processor | no OpenGL, no Vulkan |
| picture | 480 x 800 upright, mounted on its side, 32 bits per pixel | `/dev/fb0` with `mmap` | you turn the picture yourself: the user sees 800 x 480 |
| touch | capacitive | `/dev/input/event0` (evdev) | the coordinates are those of the upright panel |
| backlight | PWM 5 at 10 kHz, and a pin that switches it | `brightness.sh`, 0 to 255 | on a current kernel a normal `/sys/class/backlight` (OpenK2OS) |
| sound | **a buzzer, no speaker** | `beep.sh` | tones only |
| Wi-Fi | Broadcom AP6256, 2.4 and 5 GHz | `wpa_supplicant`, nl80211 | the firmware file is Broadcom's and comes from the printer |

There is no Zigbee, NFC or microphone on this board. The tags of the spools are read by boards on the [RS485 bus](rs485.md),
not by Linux. Pins and drivers are on [Hardware](hardware.md).

## Picture

- **Take over the running picture.** U-Boot asks the panel for its number and sets it up before Linux starts. It knows five,
  four with an ST7701 and one with a GC9503CV, and both kinds were seen on printers. So do not begin with a panel driver.
- With Creality's kernel `/dev/fb0` works with the usual calls (`FBIOGET_VSCREENINFO`, `FBIOGET_FSCREENINFO`, `mmap`). The
  line length comes from the driver.
- With a current kernel, a `simple-framebuffer` over the memory that U-Boot left gives the same `/dev/fb0` (OpenK2OS). It has
  no second buffer and no signal for the vertical gap, so a picture that changes much can tear.
- **Draw only what changed.** One whole picture is 1.5 MB. Thirty of them a second are 46 MB, on the one core that Klipper
  leaves you. Creality uses LVGL 8.3.3, turned in software.
- Nothing else may draw at the same time. `boot-play` shows the start animation until the file `/tmp/load_done` appears.

## Touch

- Two controllers exist: a Goodix GT9xx (a GT911 in OpenK2OS) at I2C address `0x14`, and a Chipsemi `tlsc6x` at `0x2e`.
  Creality loads both drivers, and the one whose chip is there makes the input device.
- Linux has a driver for the Goodix chip (`CONFIG_TOUCHSCREEN_GOODIX`). The Chipsemi one sends its touches in the form of
  FocalTech's chips, so Linux's driver for those should take it (`CONFIG_TOUCHSCREEN_EDT_FT5X06`, with [a small
  patch](../linux/kernel/tlsc6x.patch)). That was read in the source of Creality's module, which is in
  [`programs/touch-drivers/`](../programs/touch-drivers/README.md). A made-up chip works with it; no printer with the real
  one has tried it.
- Events: `ABS_MT_POSITION_X` and `_Y`, `ABS_MT_TRACKING_ID` (0 down, -1 up), `BTN_TOUCH`. Turn the coordinates like the
  picture. Creality's program follows one finger.
- It also opens a USB keyboard at `/dev/input/by-id/usb_keyboard`.

## Sound

`beep.sh SECONDS` runs the buzzer at 4 kHz. Other pitches are a matter of the PWM's period, so simple melodies are possible,
speech and music are not. The five `.wav` files in Creality's image cannot be played on this model.

For real sound, a USB sound stick is the way without soldering. Creality's kernel is not built for one
(`CONFIG_SND_USB_AUDIO` is not set).

## Wi-Fi

Creality's screen asks `wifi-server` over a queue, and that uses a closed library of Allwinner's around `wpa_supplicant` and
`udhcpc` ([messages](services.md#what-they-talk-to)). **Your program can leave all of that out** and talk to `wpa_supplicant`
over its control socket: scan, list, join, forget. Any DHCP client gets the address.

On a current kernel the driver is `brcmfmac`. At 5 GHz the chip has to stay at 40 MHz, or it does not join a network of 80
MHz (OpenK2OS has a small patch).

Test your scan where only hidden networks are in range: Creality's crashes there ([bugs](../notes/issues/services.md)).

## Beside Klipper

- Klipper has to answer the boards in time. Keep the screen on the first core, at a lower priority.
- To print you need nothing of Creality's: Moonraker offers state, files, prints and G-code over a socket.
- With Creality's own system, the message formats of `master-server` are in the
  [notes](../notes/protocol/master_server/contracts/sockets.md). Which commands Creality's screen sends, and what it shows
  for each error, is in [`notes/protocol/display_server/`](../notes/protocol/display_server/contracts/commands.md).
- **To try a program without a printer,** use a file of 1,536,000 bytes as frame buffer, with 1,920 bytes a line.

## Not known

- whether every printer has one of these five panels
- what is connected to the board's sound pins
- how much processor time Creality's screen needs during a print
