# Logger

The logger of nine of the printer's own programs, `master-server` and `web-server` among them, as source:
`libfmtlog-wrapper.so` and the two libraries it comes with. A program calls it like `printf`, with a level and the place in
the source; a thread writes the lines, and another one rolls and packs the file.

| Library | What it is | Source |
|---|---|---|
| `libfmt.so.11.1.3` | [fmt](https://github.com/fmtlib/fmt) 11.1.3, unchanged | fetched |
| `libfmtlog.so` | [fmtlog](https://github.com/MengRao/fmtlog) at commit `308b2317`, with Creality's changes | fetched, then `creality.patch` |
| `libfmtlog-wrapper.so` | the same once more, and the interface for C | `logc.cpp`, `LogRoller.cpp` |

**What Creality changed in fmtlog** (`creality.patch`): a log file that somebody deleted is made again; the polling thread
can be woken, reports an exception and ends, and a full queue wakes it; what an emergency flush writes goes to the disk at
once.

**What the interface adds:** `logcSetFileName(folder, name)` opens `<folder>/<name>.log` and starts the thread that rolls it,
by default when it has 20 MB, looked at once a minute. The full file is packed as `<name>.log.0.gz`, the older ones move up
by one, and of all files of the folder with that name in theirs the ten newest stay. A line longer than 4,095 bytes is cut.
`logc.h` lists the calls.

## Build

You need `podman` and the [firmware image](../../docs/building.md#what-you-need), whose C library it links.

```bash
programs/fmtlog/build.sh ~/.cache/k2-open/fmtlog-out
```

**The compiler runs on a 64-bit PC, as Creality's did.** The same GCC 8.3 on an ARM machine, or emulated as one, makes other
choices in a few places, for example the order of two operands or of the variables on the stack. The program does the same,
but a comparison word for word shows it.

## Compare with Creality's

```bash
tests/fmtlog/parity.sh ~/.cache/k2-open/fmtlog-out
```

It compares the linked libraries, the imported and exported names and every loaded byte with Creality's three files.

| Library | Result |
|---|---|
| `libfmt.so.11.1.3` | the same bytes |
| `libfmtlog.so` | the same bytes |
| `libfmtlog-wrapper.so` | 1 of 10,584 words of the code differs |

**The one word** is at `0xe800`, in the C++ library's own `std::string::find`: Creality's adds two numbers in the other
order, the sum is the same. Because of it the script ends with 1. The file as a whole can never be the same, because the
compiler writes its own name into it.

**What decides the bytes**, if you change something here: `-Wall` (without it, two functions of fmt change places), the start
code of Creality's compiler (`crtbeginS.S`, ARM code where Debian has Thumb), the seven names that Creality's older linker
exports, and the two system libraries before the objects on the linker's command line. A small variable that nothing uses
(`leftOver`) and an unused header in `LogRoller.cpp` are there for the same reason; what they were for in Creality's source
is not known.
