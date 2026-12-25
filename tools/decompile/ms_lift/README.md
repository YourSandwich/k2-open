# ms_lift: first drafts of a stock program's files from its machine code

You need this page when you want to write a source file of `master-server` or `display-server` for another firmware version.
The whole way is on [Decompile the next file](../../../docs/decompiling.md).

Creality's `master-server` is built with `gcc -O0`: every variable lives in its stack slot and every statement stands where
it was written. `ms_lift` walks over that code and writes the C back: loops, switches, early returns, structs, calls with
their arguments. A draft is close enough that most functions compile to Creality's own words; `check.sh` says which.

It works on the files stock built with `-O0`. `SystemCmd.c` and `FileManager.c` (`-Os`) and the C++ parts are out of reach.

`K2_LIFT_PROGRAM=display-server` in front of each command takes the program on the screen instead: its sources and headers in `programs/display_server/`,
its tables in `tests/display_server/parity/`. The names of LVGL come from `tests/display_server/lvgl_1.1.8.0.tsv`, those of pictures and texts from
`programs/display_server/stock_data.tsv`, the words for LVGL's constants from its headers (`tests/display_server/headers.sh` first).

## From an address range to a compared file

```sh
tools/decompile/ms_lift/prepare.sh                                           # once, and after a header changed
python3 tools/decompile/ms_lift/first_notes.py NOTES 0x53bc8 0x5f0b0         # names and types from the code's own use
python3 tools/decompile/ms_lift/draft.py NOTES 0x53bc8 0x5f0b0 programs/master_server/Control/PrintfManager.c
tools/decompile/ms_lift/check.sh NOTES programs/master_server/Control/PrintfManager.c 0x53bc8 0x5f0b0
```

`shapes.py SOURCE.c [FUNCTION...]` then takes the functions that differ only in their jumps: it tries what C has for the same
thing (if or switch, break or return, an else, a default) and writes the form that is stock's code into the source. Seconds
for a function; it knows no `goto`.

`check.sh` with function names behind it shows where these differ. `draft.py NOTES 0x53f34` prints one function. It needs
what `tests/master_server/build.sh` needs, `clang-format`, `python-pyelftools` and `arm-none-eabi-objdump`. A file's address
range is in `tests/master_server/files_1.1.8.0.tsv`. `protobuf.py -f` lists every message with its fields.

## Names

The names of functions come from the tables in `tests/master_server/parity/`, then from the headers (`/* 0x... */` behind a
prototype); types come from the headers as the compiler lays them out. The rest is in `NOTES`, a folder of your own outside
the repository. An empty folder is enough to begin.

`first_notes.py` writes what the code itself tells: a function handed to `lv_obj_add_event_cb` gets that callback's prototype
and the name of its button, a variable the type of the calls it goes to, a label the name of the text it shows. A function
named `Fn...` or a variable named `data...` said too little: read it, name it in the notes, and draft again. `ui_event_...`
and `panel3` are first names, too; change them where the page shows more.

- `head.c`: the comment, the includes and the static variables. `@STRUCTS@` on a line of its own becomes the structs of the
  notes. Without it the draft writes its own: the purpose from the file's header, the includes its text needs, the variables
  of the header and of the notes with Creality's initial values.
- `*.txt`, one note per line:
  - `fn 0x53f34 void ReturnHome(MsgFrame *msg)`: a function of the file; one a header declares needs no prototype. Under it
    `v 6c char gcode[100]`: its variable at `fp-0x6c`; `h 6c char gcode[100]`: the same for a variable of an inner block,
    whose slot others may share; `j 54a10 goto`: the jump at that address is a `goto` (the stack shows that what follows is
    no `else`)
  - `p 0x26b48 struct json_object **ConfigAnlGetLoadMaterialGcode(void)`: a function of another file
  - `g 0x4551fc char appFuncBusy`: a global
  - `s LaserXy 0 float x; 4 float y`: a struct, offsets in hex
- `over/c24d0.c`: a function of your own; it replaces the draft of 0xc24d0.

## What still needs a hand

[SHAPES.md](SHAPES.md) says how to read the source's shape from the code.

- Names of variables, repeated blocks that were a macro, line breaks, format warnings: `build.sh` stops at any warning.
  `table.py` finds the callees that `MSG_SEND`, `MSG_REPLY`, `MSG_FRAME_PACK` and `PANEL_MESSAGE` hide; a new macro with a
  call in it needs its name there.
- `/* WARN ... */` and `ASM` in the text mark what the lifter did not understand.
- A slot that differs in the comparison means another block structure: gcc orders the variables of inner blocks on its own.
- No test of its own: the comparison with stock judges every draft.
