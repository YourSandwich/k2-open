# Flashing tools and `keybox`

**Risk: do not run them on a printer to try them.** `mcu_util` and `mcu_util_485` can leave a board without firmware, and
`keybox` can overwrite the identity of your printer.

**Way back:** the main and nozzle board can be written again, the motor, belt and tag reader boards
[cannot](../docs/updates.md#after-a-failed-one) once they report no valid version. For the identity there is none here.

Three of Creality's small programs, written again in C, the first two also in Python.

| Folder | Original | What it does |
|---|---|---|
| [`mcu_util/`](mcu_util) | `/usr/bin/mcu_util` | writes the firmware of the main and the nozzle board over a serial port |
| [`mcu_util_485/`](mcu_util_485) | `/usr/bin/mcu_util_485` | finds the boards on the RS485 bus and writes their firmware |
| [`keybox/`](keybox) | `/usr/bin/keybox` | reads and writes the storage with serial number, model and MAC address |

How Creality uses them is on [Updates](../docs/updates.md), every frame in the [protocol
notes](../notes/protocol/flashing.md).

The first two gave the same output, exit codes and bytes on the wire as Creality's against simulated boards. In `keybox`
every function but `main` has the same machine code, and it gave the same results on made-up storage images.

**Do not run them on a printer to try them:** a board can be left without firmware, and `keybox` can overwrite the printer's
serial number.

## Build and compare

You need `podman`, `qemu-user-static` and the [firmware image](../docs/building.md#what-you-need). The first line makes the
container for all three; `./build.sh` makes it too.

```bash
podman build --arch arm -t localhost/k2-chelper-buster klipper/toolchain/chelper
programs/mcu_util/build.sh ~/.cache/k2-open/flash
programs/mcu_util_485/build.sh ~/.cache/k2-open/flash
programs/keybox/build.sh ~/.cache/k2-open/keybox
K2_FLASH_OURS=~/.cache/k2-open/flash python3 tests/flash/flash_diff.py ~/.cache/k2-open/flash_diff
tests/keybox/keybox_diff.sh ~/.cache/k2-open/keybox_diff
```

The last two take about 20 and 3 minutes and want a new folder. [`tests/flash/`](../tests/flash/README.md) says how the
simulated boards work.

## Differences

1. **A number that is not there.** `mcu_util_485` prints `set slave address [%02x] failed, retry remain:%d` without a value
   for the second number, so Creality's prints whatever is on the stack. This one prints a fixed number.
2. **Addresses in a log line.** `next_head = %p, head = %p, buf = %p` shows where each program's own buffer is.
3. **The program's name in messages of glibc.** The Python versions show the whole path, `/usr/bin/mcu_util`. They also start
   about 0.3 s later.
4. **Reading and writing beside a buffer.** `mcu_util` of Creality does that in four places: the checksum byte after a full
   block, the walk after a read error of the image, an answer that arrives in two pieces, and the state it looks at when a
   wait runs out. The C source says at each place what the original does and what this one does.

The comparison leaves out these values, and one line that `qemu` prints when a program crashes, because not every version of
it does. A crash still counts: its exit code and the shell's message are compared.
