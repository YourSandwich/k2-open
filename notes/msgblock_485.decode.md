# msgblock_485: behaviour

You need this page when you check or change how a frame on the RS485 bus is checked. In plain words that is on [RS485
bus](../docs/rs485.md).

Stock `1.1.7.0`, `chelper/msgblock_485.o` and `c_helper.so`. Evidence: the fat code disassembly with relocations
(`arm-none-eabi-objdump -dr`), the early DWARF (`msgblock_485.surface.md`), the GIMPLE recovered from the bytecode (below), and
the differential test, which runs stock `c_helper.so` and ours on the same inputs. Claims marked *inference* are not established.

## `msgblock_485_crc8(data, len)`

CRC-8, polynomial `0x07`, initial value 0, no reflection, no final XOR. Bitwise:
for each byte, `crc ^= byte`, then 8 times `crc = crc & 0x80 ? (crc << 1) ^ 0x07
: crc << 1`, truncated to 8 bits. `len == 0` returns 0. DWARF locals: `crc`
(`uint8_t`), loop counters `i` and `j` (`uint32_t`). `crc8("123456789") = 0xf4`,
the published CRC-8/SMBUS check value; identical in all three builds.

## `msgblock_485_check(need_sync, buf, buf_len)`

Returns the frame length, 0 to wait for more data, or `-n` to discard `n` bytes.
Frame: `0xF7`, addr, len, then `len` bytes ending in the CRC. The CRC covers
`buf[2] .. buf[len + 1]` (the len byte through the byte before the CRC), so
neither head nor addr is covered.

Paths in evaluation order. "dump" is `errorf("buf[%d] = 0x%x", i, buf[i])` for
every `i < buf_len`.

| # | Condition | `errorf` lines | Return | `need_sync` after |
|---|-----------|----------------|--------|-------------------|
| 1 | `buf_len < 6` (also negative) | `buf_len = 0x%x` (buf_len), dump | 0 | unchanged |
| 2 | `*need_sync != 0` | - | error path, search from `buf` | see E |
| 3 | `buf[0] != 0xF7` | `msghead = 0x%x, buf_len = 0x%x`, dump | error path, search from `buf` | see E |
| 4 | `buf[2] < 3` | `msglen = 0x%x, buf_len = 0x%x`, dump | error path, search from `buf + 1` | see E |
| 5 | `buf[2] + 3 > buf_len` | `buf_len = 0x%x, msglen = 0x%x`, dump | 0 | unchanged |
| 6 | CRC equals `buf[buf[2] + 2]` | - | `buf[2] + 3` | unchanged |
| 7 | CRC differs | `crc = 0x%x, msgcrc8 = 0x%x, buf_len = 0x%x` | error path, search from `buf + 1` | see E |
| E | error path | `memchr` for `0xF7` over the searched range, then `Discard bytes until next HEAD found`, dump; then if found: `need_sync = 0`, `-(next_head - buf) = %d`; else `-buf_len = %d`, `need_sync = 1` | `-(next_head - buf)` or `-buf_len` | 0 if found, else 1 |

- The search range is `buf, buf_len` on paths 2 and 3 and `buf + 1,
  buf_len - 1` on paths 4 and 7. Path 3 knows `buf[0] != 0xF7`, so both give the
  same result there; path 2 with `buf[0] == 0xF7` returns 0 and clears
  `need_sync`, after logging the discard line and a dump.
- The returned offset is always relative to `buf`, never to the search start.
- Any non-zero `need_sync` takes path 2 (tested with 2).
- Paths 1 and 5 return 0 without touching `need_sync`, so with `need_sync` set
  and fewer than 6 bytes nothing is discarded.
- `MESSAGE_485_MAX` (255) is never compared: `msglen` is a `uint8_t`.
- The `errorf` formats, word for word from `.rodata.str1.4` split on NUL:
  `buf_len = 0x%x`, `buf[%d] = 0x%x`, `msghead = 0x%x, buf_len = 0x%x`,
  `msglen = 0x%x, buf_len = 0x%x`, `buf_len = 0x%x, msglen = 0x%x`,
  `crc = 0x%x, msgcrc8 = 0x%x, buf_len = 0x%x`,
  `Discard bytes until next HEAD found`, `-(next_head - buf) = %d`,
  `-buf_len = %d`.

Source structure: see "GIMPLE from stock's bytecode" below, which gives the
statement order with source lines and supersedes the earlier DWARF-only reading.

## Differential test

`tests/klipper/msgblock_485_diff.sh` builds our `c_helper.so` (`klipper/chelper/build.sh`; first
with `msgblock_485=rust` and the other two objects as stock stand-ins, now with
all three in Rust, both passing) and runs
`tests/klipper/msgblock_485_diff.py` on the stock interpreter in the stock rootfs twice:
against stock `c_helper.so`, and with ours mounted over it. The driver loads the
library through klippy's own `chelper.get_ffi()`, so `errorf` goes through stock's
`chelper.logging_callback`; it prints the bytes passed to `logging.error` and
checks that every record originates there.

Cases: CRC lengths 0, 1 (all 256 bytes), 9, 255 and 256; check lengths -1 and
0..5; valid frames at minimum, typical and maximum `msglen` (255), with trailing
bytes and one byte short; `need_sync` 1 with head at 0, mid-buffer and absent,
and 2 on a valid frame; bad head with and without a later head; `msglen` 0..2
with a later head, head at `buf[1]` and none; every length from 6 up to a full
14-byte frame; bad CRC with and without a later head; 400 deterministic random
buffers.

Result (2026-10-01): 706 cases, 58136 output lines, identical between stock
`c_helper.so` and ours. Every row of the table above is hit (path 1: 22 cases,
3: 89, 4: 14, 5: 29, 7: 24, error path: 257, of which 7 end with `need_sync =
1`). The Python driver was validated first: on stock `c_helper.so` its output is
byte-identical to the earlier C driver's. Four mutants of
`klipper/chelper/src/msgblock_485.rs` were each detected: resync always from `buf` (76
lines differ), `msglen <= 3` (714), completeness `>` (8), polynomial `0x31`
(22085).

`tests/klipper/chelper_api.sh` checks the Rust exports and consts against the stock
header and cdef: 28 of 28 items, 14 of them this object's (2 header prototypes,
1 cdef prototype, 11 macros), each kind shown to fail on a broken copy (changed
value, changed parameter type, renamed export). `tests/klipper/chelper_dropin.sh` with the same mix
passes (export set identical, `GLIBC_2.28`, 70 of 70 cdef functions resolved).

History: before the Rust port, a C driver compared stock `c_helper.so`, stock's
fat code and a C reference on the same 706 cases (Debian bookworm gcc 12, then
the buster image); the C reference and driver were removed once the Rust port
passed.

Rust codegen: A32 only (`$a` mapping symbols, no `$t`), `cortex-a7` (tagged
VFPv4; Rust does not contract to FMA). LLVM compiles the bitwise CRC loop into a
256-byte table lookup; the source keeps stock's loop. No shipped-form fallback
was needed in this module: the source form is used throughout.

## GIMPLE from stock's bytecode

Reader: `klipper/toolchain/chelper/Containerfile.lto`, upstream gcc-8.3.0 and
binutils-2.31.1 (GNU signatures checked) as a cross to `arm-linux-gnueabihf`,
configured with `--enable-languages=c`. Debian's gcc-8 (configured for
`c,ada,c++,go,d,fortran,objc,obj-c++`) stops with `internal compiler error: in
lto_tag_to_tree_code, at lto-streamer.h:992` after the stream version check
(7.1) passes, while round-tripping its own bytecode fine. GCC 8.3.0 numbers
the stream's gimple tags after `MAX_TREE_CODES` (`lto-streamer.h:151`, `:946`),
and `MAX_TREE_CODES` ends the tree-code enum built from every configured front
end (`tree-core.h:134-136`), so a reader needs Creality's language set.

Command, on a copy of stock `msgblock_485.o`:
`arm-linux-gnueabihf-gcc -flto -fno-use-linker-plugin -flto-partition=none -O2
-fPIC -r -nostdlib -fdump-tree-all-lineno -o m.r.o msgblock_485.o`. The
relocatable link is needed because without the linker plugin collect2 first
links the fat code, which is non-PIC and fails in a shared link. The first dump
holding the bodies, `088t.fixup_cfg4`, carries every statement with its source
line. Raw dumps stay in `~/.cache/k2-open/work/gimple`.

Calibration:

1. The C-only reader reads the stream without error.
2. Its relink of stock's bytecode is the shipped code: `msgblock_485_crc8` 21 of
   21 words identical to `c_helper.so`, `msgblock_485_check` 168 of 195; the 27
   others are exactly its 14 `R_ARM_CALL` and 13 `R_ARM_REL32` relocation sites,
   filled in only by the final link. The differential driver on this relinked
   code matches stock `c_helper.so` on all 58136 lines.
3. Every DWARF local appears with its DWARF line (`crc` 10, `i` 11, `j` 13;
   `head` 29, `check_len` 30, `msghead` 42, `msglen` 50, `datacrc` 68, `crclen`
   69, `msgcrc8` 70, label `error` 83, `next_head` 85).

So the stream decodes with a C-only upstream GCC 8.3.0, and an LTO relink with
`-fPIC` reproduces `c_helper.so`'s code word for word. *Inference*: Creality's
compiler was configured for C only (another language set with the same tree
code count cannot be excluded).

Recovered `msgblock_485_check` (source lines from the dump; constants appear
folded, so macro names are not recoverable):

| Line | Statement |
|------|-----------|
| 29-30 | `head = buf`, `check_len = buf_len` |
| 31-37 | `buf_len <= 5`: `errorf` + dump loop (33-34), `return 0` |
| 39 | `*need_sync != 0`: `goto error` |
| 42-46 | `msghead = *buf`; `!= 247`: `errorf` + dump loop, `goto error` |
| 50-56 | `msglen = buf[2]`; `<= 2`: `head = buf + 1` (52), `check_len = buf_len - 1` (53), `errorf` (54) + dump loop, `goto error` |
| 60-66 | `msglen + 2 >= buf_len`: `errorf` + dump loop, `return 0` |
| 68-71 | `datacrc = buf + 2`, `crclen = msglen`, `msgcrc8 = datacrc[crclen]`, `crc` = inlined `msgblock_485_crc8(datacrc, crclen)` |
| 72-75 | `crc != msgcrc8`: `head = buf + 1` (73), `check_len = buf_len - 1` (74), `errorf` (75), `goto error` |
| 81 | `return msglen + 3` |
| 83-89 | `error:`, `next_head = memchr(head, 247, check_len)` (85), discard `errorf` (87), dump loop (88-89) |
| 91-94 | `next_head != 0`: `*need_sync = 0` (92), `errorf` (93), `return buf - next_head` |
| 97-99 | `errorf("-buf_len = %d")` (97), `*need_sync = 1` (98), `return -buf_len` |

This corrects the earlier reading: `head`/`check_len` move to `buf + 1` inside
the bad-len and bad-CRC branches before their `errorf`, not once after the head
check, and the CRC test is `crc != msgcrc8` with the frame return after it.
The C reference was restructured to match: built the way stock was (gcc 8.3.0
with the producer flags, `-flto`, then a `-fPIC` LTO relink), it gave code
identical to `c_helper.so` outside the 27 relocation sites, which the earlier
structure did not (`msgblock_485_check` 0x2e8 instead of 0x30c bytes).
`klipper/chelper/src/msgblock_485.rs` follows the same statement structure.
