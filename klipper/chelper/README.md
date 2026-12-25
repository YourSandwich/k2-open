# C library

Klipper's `c_helper.so` with the three objects that Creality ships without source. They are written in Rust with the same C
interface. Everything else in the library is Creality's open C code, compiled by its own `Makefile`.

| Source | Creality's object | What it does |
|---|---|---|
| [`src/serial_485_queue.rs`](src/serial_485_queue.rs) | `serial_485_queue.o` | writes to and reads from the [RS485 bus](../../docs/rs485.md) |
| [`src/msgblock_485.rs`](src/msgblock_485.rs) | `msgblock_485.o` | checks a frame |
| [`src/filament_change.rs`](src/filament_change.rs) | `filament_change.o` | [flush volume](../../docs/flush_volume.md) between two colours |

Their code is the same in `1.1.7.0` and `1.1.8.0`, although the files are not.

**Licence:** GPL-3.0, but `src/filament_change.rs` is under AGPL-3.0 (`LICENSE.AGPL-3.0`), because it follows Bambu Studio's
`FlushVolCalc.cpp`, as Creality's object does. The finished library is under both. See [origins](../../docs/origins.md).

## Build

```bash
klipper/chelper/build.sh OUT [serial_485_queue=rust|stock] [msgblock_485=rust|stock] [filament_change=rust|stock]
```

`rust` is the default for each. `stock` takes a copy of Creality's object instead: GCC 8.3 links it again from the
intermediate code that the object carries (`klipper/toolchain/chelper/Containerfile.lto`), and the result is Creality's code
word for word. Any mix works. The copies stay in `OUT` and never belong in a commit.

**Run [`./build.sh`](../../docs/building.md) once before:** it makes the container for this. `stock` needs a second one, and the
first lines of `Containerfile.lto` name the command that makes it.

`tests/klipper/chelper_dropin.sh`, with the same switches, checks the result: it exports the same names as Creality's, needs
nothing newer than `GLIBC_2.28`, and Klipper's `chelper.get_ffi()` loads it on the printer's root file system and finds every
function.

## If you change the build

- The open objects are compiled by Debian's gcc-8 8.3.0-6 and not by Creality's 8.3, so their machine code differs. That is
  why the check above looks at names and behaviour and not at bytes.
- `CFLAGS` is replaced only to add the processor's options (`-mcpu=cortex-a7 -mfpu=neon -marm -march=armv7ve+neon`, read from
  Creality's objects). The rest is the `Makefile`'s own value.
- Creality's linker exported the names of the section boundaries (`_edata`, `_end`, `__bss_start` and others), binutils 2.31
  does not by itself. The link line asks for them with `-u`.
- The library imports `raise`, which Creality's does not. It comes with the 64-bit division of the open objects and is found
  in libc.
- It needs only `libc.so.6`, like Creality's. The names from libm and `pthread_create`, `pthread_join` have no version and
  are found in the process that loads it.
