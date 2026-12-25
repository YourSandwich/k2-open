# msgblock_485: surface

You need this page when you replace the object that checks a frame, or want to know how Creality built the three closed
objects of the C library. The frame itself is on [RS485 bus](../docs/rs485.md).

Stock `1.1.7.0`: closed `chelper/msgblock_485.o` and its copy inside `chelper/c_helper.so`. Claims marked *inference* are not established.
The build section applies to all three closed objects; `serial_485_queue.surface.md` and `filament_change.surface.md` refer to it.

## How the closed objects are built (all three)

- Each `.o` is a GCC **fat LTO object**: ARM machine code, GCC GIMPLE bytecode
  (`.gnu.lto_*`, one section per function, static ones included) and GCC early
  debug info (`.gnu.debuglto_.debug_{info,abbrev,line,str}`) (`readelf -S`).
  The early DWARF carries types, struct layouts, prototypes, parameter and local
  names with source line numbers, but no code addresses.
- DWARF `DW_AT_producer`: `GNU C17 8.3.0 -mcpu=cortex-a7 -mfloat-abi=hard
  -mfpu=neon -mtls-dialect=gnu -marm -march=armv7ve+neon -g -g -O2 -flto
  -fwhole-program -fno-use-linker-plugin`. `.gnu.lto_.opts` adds `-fno-pie`;
  there is no `-fPIC`. ARM attributes: `Tag_CPU_name "7VE"`, `Tag_CPU_arch v7`,
  `Tag_FP_arch VFPv3`, `Tag_ABI_VFP_args` VFP registers (hard-float).
  `c_helper.so` `.comment`: `GCC: (OpenWrt/CodeSourcery GCC 8.3.0 2021.08) 8.3.0`.
  `DW_AT_comp_dir` is an OpenWrt build tree for target `t113_i`, board
  `CR0CN240110C10`, package `klipper-c427947`, with headers from
  `toolchain-sunxi-glibc-gcc-830`.
- The shipped `chelper/Makefile` compiles each `.c` with `-Wall -g -O2 -flto
  -fwhole-program -fno-use-linker-plugin -c` (matches the recorded options),
  adds the three objects only if their `.c` exists, and links `c_helper.so` with
  `$(CC) -shared -fPIC -o $@ $(OBJECTS)`.
- The fat code is non-PIC (`R_ARM_MOVW_ABS_NC` / `R_ARM_MOVT_ABS`) and every
  function symbol in the ELF symtab is `LOCAL`. `nm` shows them as `T` at
  address 0 because binutils reads the LTO symbol table instead.
- `c_helper.so` holds a separate PIC code generation of the same functions: same
  block layout and branch offsets as the fat code, different register allocation
  and sizes (`msgblock_485_check` 780 vs 728 bytes), no `DT_TEXTREL`. An LTO
  relink of the shipped bytecode with `-fPIC` by upstream gcc-8.3.0 reproduces
  `c_helper.so`'s `msgblock_485` code word for word outside relocation sites
  (`msgblock_485.decode.md`, GIMPLE section); checked for this object only.
- The bytecode decodes with an upstream gcc-8.3.0 configured for
  `--enable-languages=c`; Debian's multi-language gcc-8 cannot read it. The LTO
  tag numbering depends on the configured front ends, so this is evidence about
  Creality's compiler (*inference*: configured for C only).
- `c_helper.so` exports every non-static function, also non-`__visible` ones
  (`errorf`, `report_errno`, `msgblock_crc16_ccitt`) and `filament_change`'s
  `main` (`0x2460`): its link step did no whole-program localisation, which is
  why `main` survives.
- `c_helper.so` NEEDs only `libc.so.6`. Its libm references (`atan2 ceil fmax
  fmin fmod pow sincos sqrt sqrtf`) and `pthread_create` / `pthread_join` are
  unversioned and resolve from the host process (python3.9). Highest version
  needed: `GLIBC_2.28` (`fcntl`). Stock rootfs: glibc 2.29.
- Runtime ground truth for all three is `c_helper.so`; the fat `.o` code is a
  second reference generated from the same bytecode.

## API

| Symbol | `msgblock_485.h` | cdef | `c_helper.so` | DWARF prototype |
|--------|------------------|------|---------------|-----------------|
| `msgblock_485_crc8` | yes | yes | `T 0x37e4` | `uint8_t (const uint8_t *data, uint32_t len)`, line 8 |
| `msgblock_485_check` | yes | no | `T 0x5928` | `int (uint8_t *need_sync, uint8_t *buf, int buf_len)`, line 27 |

- Imports of the fat code: `memchr` (libc), `errorf` (`pyhelper.c`). The LTO
  symbol table lists only `errorf`.
- Callers: `serial_485_queue.o` `command_event` (`crc8`) and `input_event`
  (`check`) (relocations); `motor_control_wrapper`
  `Motor_Control.data_pack_extruder` calls `crc8` through cffi
  (`serial_485_wrapper.surface.md`). A sweep of the whole stock rootfs
  (`command grep -ral`, binaries included) finds no other file naming either
  function besides `c_helper.so`, the header, the cdef and the `.o` itself.
- Header macros the code depends on: `MESSAGE_BUF_MIN` 6, `MESSAGE_485_MIN` 3,
  `MESSAGE_485_HEAD` `0xF7`, `MESSAGE_485_POS_HEAD` 0, `MESSAGE_485_POS_LEN` 2,
  `MESSAGE_485_SIZE_OUTSIDE_DATA` 3. The compiled comparisons match these values
  (`msgblock_485.decode.md`).
- No initialised data: `.data` and `.bss` are empty and the CRC is bitwise (no
  table). `.rodata.str1.4` holds the nine `errorf` formats quoted in
  `msgblock_485.decode.md`.
