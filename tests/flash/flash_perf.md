# Flashing tools - performance against stock

You need this page when you want to know how fast the Python forms of the flashing tools are beside Creality's. The tools are
on [Flashing tools](../../programs/flash_tools.md).

The performance gate of `docs/decompiling.md` for `programs/mcu_util/mcu_util.py` and `programs/mcu_util_485/mcu_util_485.py`. Measured with
`tests/flash/perf.py` inside the flash harness: stock tools, then ours (`K2_FLASH_OURS=1`), one run after the other on a host shared with other jobs
(load average about 7.5). Everything runs under qemu-user on x86, so the ratios are the evidence. Absolute times on the printer's T113 were not measured.

## Commands

```bash
P=<new dir>; BUS=<repr of the all-current bus from tests/flash/capture.py>; T=<a 'base' tree built by capture.py>
for o in "" 1; do
  K2_FLASH_OURS=$o tests/flash/run.sh $P/first$o tests/flash/specs/silent.py sh -c \
    'python3 /harness/perf.py first 20 mcu_util -i {port} -c; python3 /harness/perf.py first 20 mcu_util_485 -i {port} -d /usr/share/klipper/fw/F008 -b 230400 -c'
  K2_FLASH_OURS=$o K2_FLASH_TMP=tests/flash/inputs/img tests/flash/run.sh $P/util$o tests/flash/specs/uart_boot.py \
    python3 /harness/perf.py full 5 mcu_util -i /dev/ttyS2 -u -f /tmp/fw.bin
  K2_FLASH_OURS=$o K2_FLASH_PEER="$BUS" K2_FLASH_TMP=$T tests/flash/run.sh $P/bus$o tests/flash/specs/rs485_bus.py \
    python3 /harness/perf.py full 3 mcu_util_485 -i /dev/ttyS5 -d /tmp/F008 -b 230400
done
```

## Results (2026-10-01, medians)

| Measure | Stock | Ours | Difference |
|---------|-------|------|------------|
| `mcu_util -c`: spawn to first byte | 13.6 ms | 256.6 ms | +243 ms |
| `mcu_util_485 -c`: spawn to first byte | 22.0 ms | 315.0 ms | +293 ms |
| `mcu_util -u`, 5000-byte image, 2 KiB blocks: wall | 716.6 ms | 993.3 ms | +277 ms |
| same, CPU | 21.2 ms | 303.6 ms | x14.3 |
| `mcu_util_485`, 11 boards, nothing to flash, first run: wall | 8590 ms | 9016 ms | +426 ms |
| same, CPU | 57.2 ms | 701.7 ms | x12.3 |
| `mcu_util_485`, same bus with every board left in app mode: wall | 63227 ms | 63590 ms | +0.6 % |
| same, CPU | 141.1 ms | 2561.0 ms | x18.2 |

The bus rows: `perf.py full 3` runs the tool three times on one bus model.
The first run starts every board's app, so runs 2 and 3 find them in app
mode and spend 63 s in `F0` timeouts. Stock and ours behave alike, so the
pairs are comparable, but runs 2-3 are not comparable with run 1. The
first-run rows are therefore that one run (perf.py's min), the app-mode rows
the median of the three.

## Against the budgets

- **Protocol deadlines.** Both tools wait on windows of 100 ms or more:
  `mcu_util` has a 100 ms send cadence and 1 s reads, `mcu_util_485` has
  500/1000/1500 ms windows polled every 1 ms
  (`notes/mcu_util{,_485}.decode.md`). Ours meets them with the
  same wire bytes and outputs, all gates green. The 1 ms poll costs our tool
  about 4 % of one emulated core during long waits (2.56 s CPU in 63 s).
- **Startup.** Each invocation starts about 0.24-0.29 s later than stock.
  `mcu_update` runs `mcu_util` up to 10 times and `mcu_util_485` twice per
  boot, so a boot's update takes a few seconds longer. The stock flow only runs
  once Linux has booted, seconds after the boards are powered, and never
  resets a board before its handshake (`/etc/init.d/mcu_update:34-218`), so
  any bootloader it can reach must already wait longer than this.
- **Verdict.** The Python versions meet the flashing deadlines. The C versions, written later, are not measured here.

## Needs live confirmation

- Absolute spawn-to-first-byte and CPU time on the T113 (Cortex-A7), during
  boot at `S13` with other services starting.
- Each bootloader's real pre-handshake window.
